# optu.pl: -O, the zero extensions of unsigned 32-bit values left out where
# the value has them already (lane S4, item 2), after optd.pl; run with
# T=macros/<target>.ff.txt for each target (then make refresh), then on
# ttpc.ff (in src/compiler: it reads macros/<target>.ff.txt).
#
#   An operator of unsigned int operands was cc_uw (V and L zero-extended
#   from 32 bits), the operator, then cc_ext_u32 (the value as unsigned
#   int); a u32 local's load extends it, its store keeps it so: in sha256's
#   x >> 7 ^ x << 25 every value was extended three times over (x86_64
#   movl %eax,%eax, riscv64 slli and srli 32, aarch64 movw w0,w0). With -O
#   what stage D emits (optdem) goes through optut first, which keeps
#   whether V and L are zero-extended from 32 bits (optu_v, optu_l) and so
#   is each slot pushed (optu_sb, a bit by optu_sd, the depth mod 64):
#     a load, ldr or ext of u8, u16, u32, a compare or cc_bool, cc_not, li
#       of 0..2^32-1, cc_and with one of V and L so, cc_or and cc_xor with
#       both, cc_andpi of 0..2^32-1 make V so; cc_shri, cc_sari, cc_andni,
#       stores and branches keep what V is; cc_orpi, cc_xorpi of
#       0..2^32-1 keep it; any other load, ldr, ext, li and operator makes V
#       not so; cc_setreg cc_l, cc_pop, li into L, cc_ldrl_X set what L is;
#     a primitive that writes L on x86_64, riscv64 or aarch64 (its macros:
#       L the last operand but for stores, compares and branches) makes L
#       not so; cc_push keeps what V is in the slot's bit, cc_pop gives L the
#       bit;
#     cc_ext_u32 where V is so is left out; cc_uw where V and L are so is
#       left out, where only V is it is cc_uwl (L alone), where only L is it
#       is cc_ext_u32;
#     any other primitive, and optflush outside prim0 (a label, emit_raw,
#       an asm statement's bytes), forgets both and every slot's bit.
#   On arm (cc_uw and cc_ext_u32 are nothing) nothing is kept.
#
# The decisions depend only on the primitives' names and arguments, the same
# in both passes. Not inside compile time. Without -O every byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# ---- the macro cc_uwl of each target: L zero-extended from 32 bits
my %uwl = (x86_64 => "movl r10d r10d", riscv64 => "slli 32 t0 t0\nsrli 32 t0 t0", aarch64 => "movw w9 w9", arm => '');
if ($tf =~ m{(?:^|/)(x86_64|riscv64|aarch64|arm)\.ff\.txt$}) {
    my $k = $1;
    my $m = fn('cc_uwl', $uwl{$k});
    $m = "  cc_uwl:\n" if $uwl{$k} eq '';
    my $line = "    cc_uwl (optu.pl): L zero-extended from 32 bits, cc_uw's second half" . ($k eq 'arm' ? ' (nothing, as cc_uw)' : '') . ".\n";
    $t =~ s/^(opt:\n  comment\n(?:    .*\n)+)/$1$line/m or die "optu: no opt: group in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$m/m or die "optu: no opt: group in $tf\n";
    save();
    exit;
}

# (optidx.pl's table optx_tab, the last room of layer 2: what a later patch adds is appended there, at its offset)
sub xtab_add {
    my ($asc) = @_;
    $t =~ /^  optx_tab:\n((?:    ascii\n      .*\n)+)/m or die "no optx_tab (optidx.pl first)\n";
    my ($end, $body) = ($+[1], $1);
    my $off = 0;
    # (a byte each escape of FF.pm's: \\ \n \xNN; \e is none)
    for my $l ($body =~ /^      (.*)$/mg) { next if $l eq '\e'; (my $b = $l) =~ s/\\(?:\\|n|x[0-9a-fA-F]{2})/X/g; $off += length $b }
    substr($t, $end, 0) = $asc;
    $off;
}
my $xadds = sub { my ($i, $o, $r) = @_; my $c = "${i}la optx_tab $r\n"; while ($o > 2000) { $c .= "${i}addi 2000 $r $r\n"; $o -= 2000 } "$c${i}addi $o $r $r" };

# ---- the macros of the four targets
my %mac;
for my $k (qw(riscv64 x86_64 aarch64 arm)) {
    open my $h, '<', "macros/$k.ff.txt" or die "optu: macros/$k.ff.txt: $!\n";
    my ($g, $m);
    while (<$h>) {
        chomp;
        if (/^(\S+):$/) { $g = $1; $m = undef; next }
        if (/^  (\S+):$/) { $m = ($g eq 'c' || $g eq 'opt') ? $1 : undef; $mac{$k}{$m} = [] if defined $m; next }
        next unless defined $m;
        if (/^    (\S+)$/) { push @{ $mac{$k}{$m} }, [$1] } elsif (/^      (\S+)$/ && @{ $mac{$k}{$m} }) { push @{ $mac{$k}{$m}[-1] }, $1 }
    }
}
die "optu: cc_uwl not in the macros (T=macros/<target>.ff.txt first)\n" unless grep { exists $mac{$_}{cc_uwl} } keys %mac;

# what writes a register on x86_64, riscv64, aarch64 (as optlcheck.pl reads them): the last operand, but for stores, compares, branches
my %V = (riscv64 => qr/^a0$/, x86_64 => qr/^(rax|eax|ax|al)$/, aarch64 => qr/^[xw]0$/);
my %L = (riscv64 => qr/^t0$/, x86_64 => qr/^r10[dwb]?$/, aarch64 => qr/^[xw]9$/);
sub writes {
    my ($k, $m, $re) = @_;
    for my $i (@{ $mac{$k}{$m} }) {
        my ($op, @a) = @$i;
        next unless @a && $a[-1] =~ $re;
        if ($k eq 'x86_64') { next if $op =~ /\.mr$|\.xr$|\.pr$|^(cmp|test|push)/; return 1 }
        next if $op =~ /^(s[bhwd]|str|stp|stur|cmp|cmn|tst|beq|bne|blt|bge|bltu|bgeu|cbz|cbnz)/;
        next if $op =~ /^(subs|adds)/ && $a[-1] eq 'xzr';
        return 1;
    }
    0;
}

# ---- the primitives it knows: name => kind (1 V so, 2 V not so, 3 V kept, 4 and, 5 or xor, 6 andpi, 7 orpi xorpi,
# 8 L not so, 9 setreg, 10 push, 11 pop, 12 uw, 13 ext_u32, 14 li, 15 L so); + 16 where it writes L on a target
my %kind;
my @w = qw(8 16 32 64);
for my $f (qw(cc_ldr cc_load cc_ldfp cc_ldfx cc_ldix cc_lddx)) { $kind{"${f}_$_"} = /^u(8|16|32)$/ ? 1 : 2 for qw(i8 i16 i32 i64 u8 u16 u32 u64) }
$kind{$_} = 1 for qw(cc_ext_u8 cc_ext_u16 cc_eq cc_ne cc_lt cc_ltu cc_gt cc_gtu cc_le cc_leu cc_ge cc_geu cc_bool cc_not);
$kind{$_} = 2 for qw(cc_ext_i8 cc_ext_i16 cc_ext_i32 cc_add cc_sub cc_mul cc_shl cc_shli cc_addpi cc_subpi cc_orni cc_xorni cc_neg cc_inv cc_global cc_addfp cc_leaix cc_addxd);
$kind{$_} = 3 for qw(cc_shri cc_sari cc_andni cc_jz cc_jnz cc_jmp), (map { ("cc_store_$_", "cc_str_$_", "cc_stfp_$_", "cc_stfx_$_") } @w),
    (map { ("cc_j$_", "cc_j${_}pi", "cc_j${_}ni") } qw(eq ne lt ltu gt gtu le leu ge geu));
$kind{cc_and} = 4; $kind{$_} = 5 for qw(cc_or cc_xor); $kind{cc_andpi} = 6; $kind{$_} = 7 for qw(cc_orpi cc_xorpi);
$kind{"cc_ldrl_$_"} = /^u(8|16|32)$/ ? 15 : 8 for qw(i8 i16 i32 i64 u8 u16 u32 u64);
$kind{cc_setreg} = 9; $kind{cc_push} = 10; $kind{cc_pop} = 11; $kind{cc_uw} = 12; $kind{cc_ext_u32} = 13;
$kind{$_} = 14 for qw(cc_li_pos cc_li_neg cc_li_big cc_li_pos32 cc_li_neg32);
for my $n (sort keys %kind) {
    my @has = grep { $mac{$_}{$n} } qw(riscv64 x86_64 aarch64);
    die "optu: $n is a macro of none of x86_64 riscv64 aarch64\n" unless @has;
    # (kind 3, stores and branches: V not written)
    for my $k (@has) { die "optu: $k $n writes V\n" if $kind{$n} == 3 && $n !~ /^cc_(shri|sari|andni)$/ && writes($k, $n, $V{$k}) }
    # (push, pop, setreg, uw, ext_u32, li, ldrl: what they do to L is their kind's)
    next if $kind{$n} =~ /^(8|9|10|11|12|13|14|15)$/;
    $kind{$n} += 16 if grep { writes($_, $n, $L{$_}) } @has;
}
for my $k (qw(riscv64 x86_64 aarch64)) {
    die "optu: $k cc_push writes L\n" if writes($k, 'cc_push', $L{$k}) || writes($k, 'cc_push', $V{$k});
    die "optu: $k cc_pop writes V\n" if writes($k, 'cc_pop', $V{$k});
    die "optu: $k cc_ldrl_u32 writes V\n" if writes($k, 'cc_ldrl_u32', $V{$k}) && $mac{$k}{cc_ldrl_u32};
}
print STDERR "optu: " . join(' ', map { "$_=$kind{$_}" } sort keys %kind) . "\n" if $ENV{OPTU_LIST};

# ---- the names' table (optsync's hash, h * 31 + c mod 512) and its names and kinds, in optx_tab
sub h { my $h = 0; $h = ($h * 31 + ord) & 0xffffffff for split //, $_[0]; $h & 511 }
my (@slot, $blob, $off) = ((0) x 512);
$blob = "\\x00"; $off = 1;
for my $n (sort keys %kind) {
    my $i = h($n);
    $i = ($i + 1) & 511 while $slot[$i];
    $slot[$i] = $off;
    $blob .= $n . "\\x00" . sprintf("\\x%02x", $kind{$n}); $off += length($n) + 2;
}
# (the slots 2 bytes each, 7 bits a byte (a node's text is UTF-8), low first, as ascii in optx_tab: the bss layers take no data)
my $tab = join '', map { my $d = $_; "    ascii\n      " . join('', map { my $v = $slot[64 * $d + $_]; sprintf "\\x%02x\\x%02x", $v & 127, $v >> 7 } 0 .. 63) . "\n" } 0 .. 7;
my @nm;
while (length $blob > 200) { $blob =~ s/^(.{180,200}?\\x[0-9a-f]{2})(?=[a-z\\])//s or die "optu: the names' blob\n"; push @nm, $1 }
push @nm, $blob if length $blob;
my $nmoff = xtab_add(join '', map { "    ascii\n      $_\n" } @nm);
my $htoff = xtab_add($tab);
# (a slot's offset is from the blob's first byte, \x00: nothing is at 0)
die "optu: the names are past 16 KiB\n" if $off > 16383;

# ---- the variables
once(\$t, "  optc_s:\n    reserve\n      8\n", "  optc_s:\n    reserve\n      8\n" . join('', map { "  $_:\n    reserve\n      8\n" } qw(optu_v optu_l optu_sb optu_sd))
, 'optc_s');

# ---- the names cc_uwl and cc_ext_u32 (optx_tab)
my $uwoff = xtab_add("    ascii\n      cc_uwl\\x00\n");
my $e32off = xtab_add("    ascii\n      cc_ext_u32\\x00\n");

# ---- optsync's list again, with cc_uwl (as optidx.pl makes it)
{
    my (%all, %kill, %body);
    for my $k (qw(riscv64 x86_64 aarch64 arm)) {
        open my $h, '<', "macros/$k.ff.txt" or die "optu: macros/$k.ff.txt: $!\n";
        my ($g, $m, $op, $last);
        my $done = sub {
            $kill{$m}++ if defined $op && $op =~ /^(jal|jalr)$/ && ($last // '') ne 'zero';
            $op = $last = undef;
        };
        while (<$h>) {
            if (/^(\S+):$/) { $done->() if defined $m; $g = $1; $m = undef; next }
            if (/^  (\S+):$/) { $done->() if defined $m; $m = "$k $1"; $all{$1}++ if $g eq 'c' || $g eq 'opt'; next }
            next unless defined $m;
            if (/^( +)(\S+)$/) {
                my ($i, $w) = (length $1, $2);
                if ($i == 4) { $done->(); $op = $w } elsif ($i == 6) { $last = $w }
                $kill{$m}++ if $w =~ /^(sp|rsp|esp|wsp)$/
                    || ($i == 4 && $w =~ /^(push\S*|pop\S*|call\S*|leave|enter|ret|retr|bl|blr|blx|svc|ecall|syscall|stm\S*|ldm\S*)$/);
                push @{ $body{$m} }, $w;
            }
        }
        $done->() if defined $m;
    }
    for (my $more = 1; $more;) {
        $more = 0;
        for my $m (keys %body) {
            next if $kill{$m};
            my ($k) = split ' ', $m;
            if (grep { $kill{"$k $_"} } @{ $body{$m} }) { $kill{$m}++; $more = 1 }
        }
    }
    my %dead = map { (split ' ')[1] => 1 } keys %kill;
    my @keep = sort grep { !$dead{$_} } keys %all;
    die "optu: cc_uwl not kept by optsync\n" unless grep { $_ eq 'cc_uwl' } @keep;
    # (512 slots hold 511 names; past them the rest is left out here: optspt.pl makes the list again, of 1024 slots)
    @keep = @keep[0 .. 510] if @keep > 511;
    my (@slot, $blob, $off) = ((0) x 512);
    $blob = "\\x00"; $off = 1;
    for my $n (@keep) {
        my $i = h($n);
        $i = ($i + 1) & 511 while $slot[$i];
        $slot[$i] = $off;
        $blob .= "$n\\x00"; $off += length($n) + 1;
    }
    die "optu: the names are past 32 KiB\n" if $off > 32767;
    my $tab = '';
    for my $d (0 .. 127) {
        my $v = join "", map { sprintf "%04x", $slot[4 * $d + 3 - $_] } 0 .. 3;
        $tab .= "    dword\n      0x$v\n";
    }
    my @nm;
    while (length $blob > 200) { $blob =~ s/^(.{180,200}?\\x00)//s or $blob =~ s/^(.{200})//s; push @nm, $1 }
    push @nm, $blob if length $blob;
    my $nm = join '', map { "    ascii\n      $_\n" } @nm;
    $t =~ s/^  opt_spnm:\n.*?^  opt_spht:\n(?:    dword\n      0x[0-9a-f]+\n){128}/  opt_spnm:\n$nm  align\n    8\n  opt_spht:\n$tab/ms or die "optu: optsync's table\n";
}

# ---- optdem: optut first (a0 0: left out)
edit(\$t, 'optdem', "        addi\n          -16\n          sp\n          sp\n        sd\n          0\n          ra\n          sp\n",
    "        addi\n          -16\n          sp\n          sp\n        sd\n          0\n          ra\n          sp\n" . asm(8, "
    call optut
    bnez UE a0
    ld 0 sp ra
    addi 16 sp sp
    ret
    UE:
"));

# ---- optflush outside prim0: forget them
edit(\$t, 'optflush', "    la\n      opt_spk\n      t0\n    sd\n      0\n      zero\n      t0\n",
    "    la\n      opt_spk\n      t0\n    sd\n      0\n      zero\n      t0\n" . asm(4, "
    la optu_v t0
    sd 0 zero t0
    la optu_l t0
    sd 0 zero t0
    la optu_sb t0
    sd 0 zero t0
"));

# ---- each pass and generic's compile: none
my $n = ($t =~ s/^( +)(la\n\1  optc_s\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n\1la\n\1  optd_s\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n)/$1 . $2 . join('', map { "$1la\n$1  $_\n$1  t0\n$1sd\n$1  0\n$1  zero\n$1  t0\n" } qw(optu_v optu_l optu_sb))/mge);
$n == 2 or die "optu: the resets: $n\n";

my $f = '';
# the kind of a0 (the table in optx_tab), 0 where it is none of them; t0..t6
$f .= fn('optuk', "
    li 0 t1
    mv a0 t2
    UK1:
    lbu 0 t2 t3
    beqz UK2 t3
    slli 5 t1 t4
    sub t1 t4 t1
    add t3 t1 t1
    addi 1 t2 t2
    j UK1
    UK2:
    andi 511 t1 t1
    UK3:
" . $xadds->('    ', $htoff, 't2') . "
    add t1 t2 t2
    add t1 t2 t2
    lbu 0 t2 t3
    lbu 1 t2 t4
    slli 7 t4 t4
    or t4 t3 t3
    beqz UK0 t3
" . $xadds->('    ', $nmoff, 't2') . "
    add t3 t2 t2
    mv a0 t4
    UK4:
    lbu 0 t2 t5
    lbu 0 t4 t6
    bne rel:UK5 t5 t6
    beqz UK6 t5
    addi 1 t2 t2
    addi 1 t4 t4
    j UK4
    UK5:
    addi 1 t1 t1
    andi 511 t1 t1
    j UK3
    UK6:
    lbu 1 t2 a0
    ret
    UK0:
    li 0 a0
    ret
", 6);
# what V and L are (zero-extended from 32 bits or not) after a0..a5, and a0 the primitive to emit for it (0: none)
$f .= fn('optut', "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    mv a4 s8
    mv a5 s9
    la targ_abi t0
    ld 0 t0 t0
    li 1 t1
    beq rel:UXK t1 t0
    call optuk
    andi 15 a0 s10
    andi 16 a0 s11
    li 1 t0
    beq rel:U1 t0 s10
    li 2 t0
    beq rel:U2 t0 s10
    li 3 t0
    beq rel:ULW t0 s10
    li 4 t0
    beq rel:U4 t0 s10
    li 5 t0
    beq rel:U5 t0 s10
    li 6 t0
    beq rel:U6 t0 s10
    li 7 t0
    beq rel:U7 t0 s10
    li 8 t0
    beq rel:U8 t0 s10
    li 9 t0
    beq rel:U9 t0 s10
    li 10 t0
    beq rel:U10 t0 s10
    li 11 t0
    beq rel:U11 t0 s10
    li 12 t0
    beq rel:U12 t0 s10
    li 13 t0
    beq rel:U13 t0 s10
    li 14 t0
    beq rel:U14 t0 s10
    li 15 t0
    beq rel:U15 t0 s10
    la optu_v t0
    sd 0 zero t0
    la optu_l t0
    sd 0 zero t0
    la optu_sb t0
    sd 0 zero t0
    j UXK
    U1:
    li 1 t1
    j UVS
    U2:
    li 0 t1
    j UVS
    U4:
    la optu_v t0
    ld 0 t0 t1
    la optu_l t2
    ld 0 t2 t2
    or t2 t1 t1
    j UVS
    U5:
    la optu_v t0
    ld 0 t0 t1
    la optu_l t2
    ld 0 t2 t2
    and t2 t1 t1
    j UVS
    U6:
    srli 32 s6 t2
    bnez ULW t2
    li 1 t1
    j UVS
    U7:
    srli 32 s6 t2
    beqz ULW t2
    li 0 t1
    UVS:
    la optu_v t0
    sd 0 t1 t0
    ULW:
    beqz UXK s11
    la optu_l t0
    sd 0 zero t0
    j UXK
    U8:
    la optu_l t0
    sd 0 zero t0
    j UXK
    U15:
    li 1 t1
    la optu_l t0
    sd 0 t1 t0
    j UXK
    U9:
    beqz UR s9
    mv s9 a0
    la opt_l a2
    call cstreq
    beqz UR a0
    la optu_v t0
    ld 0 t0 t1
    la optu_l t0
    sd 0 t1 t0
    j UXK
    UR:
    la optu_v t0
    sd 0 zero t0
    la optu_l t0
    sd 0 zero t0
    la optu_sb t0
    sd 0 zero t0
    j UXK
    U10:
    la optu_sd t0
    ld 0 t0 t1
    addi 1 t1 t1
    andi 63 t1 t1
    sd 0 t1 t0
    li 1 t2
    sll t1 t2 t2
    la optu_sb t0
    ld 0 t0 t3
    or t2 t3 t3
    xor t2 t3 t3
    la optu_v t4
    ld 0 t4 t4
    beqz U10A t4
    or t2 t3 t3
    U10A:
    sd 0 t3 t0
    j UXK
    U11:
    la optu_sd t0
    ld 0 t0 t1
    addi -1 t1 t4
    andi 63 t4 t4
    sd 0 t4 t0
    la optu_sb t0
    ld 0 t0 t3
    srl t1 t3 t5
    andi 1 t5 t5
    la optu_l t6
    sd 0 t5 t6
    li 1 t2
    sll t1 t2 t2
    or t2 t3 t3
    xor t2 t3 t3
    sd 0 t3 t0
    j UXK
    U12:
    la optu_v t0
    ld 0 t0 t1
    la optu_l t0
    ld 0 t0 t2
    li 1 t3
    la optu_v t0
    sd 0 t3 t0
    la optu_l t0
    sd 0 t3 t0
    beqz U12A t1
    beqz U12B t2
    li 0 s10
    j UXR
    U12B:
" . $xadds->('    ', $uwoff, 's10') . "
    j UXR
    U12A:
    beqz UXK t2
" . $xadds->('    ', $e32off, 's10') . "
    j UXR
    U13:
    la optu_v t0
    ld 0 t0 t1
    li 1 t2
    sd 0 t2 t0
    beqz UXK t1
    li 0 s10
    j UXR
    U14:
    beqz UXK s9
    mv s9 a0
    la opt_v a2
    call cstreq
    beqz U14A a0
    srli 32 s6 t2
    seqz t2 t2
    la optu_v t0
    sd 0 t2 t0
    j UXK
    U14A:
    mv s9 a0
    la opt_l a2
    call cstreq
    beqz UXK a0
    srli 32 s6 t2
    seqz t2 t2
    la optu_l t0
    sd 0 t2 t0
    UXK:
    mv s4 s10
    UXR:
    mv s10 a0
    mv s5 a1
    mv s6 a2
    mv s7 a3
    mv s8 a4
    mv s9 a5
    leave8
", 6);
my %cmt = (optuk => 'a0 the kind of primitive a0 for optut (its table in optx_tab, optu.pl), 0 where it has none; t0..t6',
    optut => 'with -O what stage D emits (optdem, a0..a5 kept): whether V and L, and each slot pushed, are zero-extended from 32 bits (optu_v, optu_l, optu_sb), after it; a0 the primitive to emit (cc_uw as cc_uwl or cc_ext_u32), 0 for none (optu.pl)');
$f =~ s/^(      (\w+):\n)/$1 . ($cmt{$2} ? "        comment\n          $cmt{$2}\n" : '')/mge;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

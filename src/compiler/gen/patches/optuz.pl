# optuz.pl: -O, more zero extensions of unsigned 32-bit values left out
# (lane S4), after optfa.pl; run with T=macros/<target>.ff.txt for each
# target, then on ttpc.ff (in src/compiler: it reads macros/<target>.ff.txt).
#
#   optu.pl's optut forgets what V, L and each slot are at a primitive it
#   does not know, and stage D's output has many it did not know then: the
#   sync cc_spfp (between a push and its pop in x + (y ^ z)), cc_addsl,
#   the register locals' cc_raddpi ..., the global loads cc_ldg_X: sha256's
#   rounds kept a cc_uw (riscv64 four instructions) before each add; aarch64's
#   cc_ldfm_X and cc_stfm_X, the register locals' jumps likewise. Their
#   kinds are now in a second list (optuz_k, at or_names' end), which optuk
#   reads where its table has none: cc_spfp, cc_spfpi, the stores and the
#   jumps keep V, L and the slots (cc_addfp_l V and the slots); the loads of u8, u16, u32 make V so; the other loads and the
#   arithmetic make V not so; + 16 where the macro writes L (as optu.pl).
#   On riscv64 optut also keeps which register locals are zero-extended
#   from 32 bits (optu_rb, a bit by register number): cc_str_8/16/32 r
#   make r so (the macros zero-extend), cc_str_64 r makes r what V is; any
#   primitive optuk does not know, a register's cc_setreg and a flush forget
#   them all (as V and L). There cc_ldr_u32 r of a register so is
#   cc_ldrz_u32 r (riscv64 mv a0, r; not slli, srli), and cc_str_32 r where
#   V is so is cc_str_64 r (mv r, a0). Nothing else writes a register
#   local: the C layer names no register by number but V, L, X, its locals',
#   the arguments' and the system call's, and what stage E makes of a
#   register's store (cc_rincpi) keeps what the store did.
#
# The decisions depend only on the primitives' names and arguments, the same
# in both passes. Not inside compile time. Without -O every byte is as
# before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# ---- the macro cc_ldrz_u32 r (riscv64): V = register r, known zero-extended from 32 bits
if ($tf =~ m{(?:^|/)(x86_64|riscv64|aarch64|arm)\.ff\.txt$}) {
    my $k = $1;
    exit unless $k eq 'riscv64';
    die "optuz: $tf has cc_ldrz_u32 already\n" if $t =~ /^  cc_ldrz_u32:$/m;
    my $line = "    cc_ldrz_u32 r (optuz.pl): V = register r where r is known zero-extended from 32 bits (a cc_str_32 r, or a cc_str_64 r of such a V, since the last flush): mv, not cc_ldr_u32's slli and srli.\n";
    $t =~ s/^(opt:\n  comment\n(?:    .*\n)+)/$1$line/m or die "optuz: no opt: group in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1 . fn('cc_ldrz_u32', "r\naddi 0 r a0")/me or die "optuz: no opt: group in $tf\n";
    save();
    exit;
}

# ---- the macros of the three targets optu knows
my %mac;
for my $k (qw(riscv64 x86_64 aarch64)) {
    open my $h, '<', "macros/$k.ff.txt" or die "optuz: macros/$k.ff.txt: $!\n";
    my ($g, $m);
    while (<$h>) {
        chomp;
        if (/^(\S+):$/) { $g = $1; $m = undef; next }
        if (/^  (\S+):$/) { $m = ($g eq 'c' || $g eq 'opt') ? $1 : undef; $mac{$k}{$m} = [] if defined $m; next }
        next unless defined $m;
        if (/^    (\S+)$/) { push @{ $mac{$k}{$m} }, [$1] } elsif (/^      (\S+)$/ && @{ $mac{$k}{$m} }) { push @{ $mac{$k}{$m}[-1] }, $1 }
    }
}
die "optuz: cc_ldrz_u32 not in macros/riscv64.ff.txt (T=macros/riscv64.ff.txt first)\n" unless $mac{riscv64}{cc_ldrz_u32};
my %V = (riscv64 => qr/^a0$/, x86_64 => qr/^(rax|eax|ax|al)$/, aarch64 => qr/^[xw]0$/);
my %L = (riscv64 => qr/^t0$/, x86_64 => qr/^r10[dwb]?$/, aarch64 => qr/^[xw]9$/);
# (a register local, by its parameter or by name: s1 .. s11; x19 .. x28; rbx, r12 .. r15)
my %R = (riscv64 => qr/^(r|r1|r2|s[0-9]|s1[01])$/, x86_64 => qr/^(r|r1|r2|[re]?bx|bl|r1[2-5][dwb]?)$/, aarch64 => qr/^(r|r1|r2|[xw](19|2[0-8]))$/);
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

# ---- the kinds (optu.pl's: 1 V so, 2 V not so, 3 V kept; + 16 where it writes L) of what optu's table has not
my %kind;
for my $f (qw(cc_ldg cc_ldrd cc_ldrm cc_ldfm)) { $kind{"${f}_$_"} = /^u(8|16|32)$/ ? 1 : 2 for qw(i8 i16 i32 i64 u8 u16 u32 u64) }
$kind{$_} = 3 for qw(cc_spfp cc_spfpi cc_addfp_l), (map { "cc_stfm_$_" } qw(8 16 32 64)),
    (map { ("cc_j${_}r", "cc_j${_}rr") } qw(eq ne lt ltu gt gtu le leu ge geu));
$kind{$_} = 2 for qw(cc_addsl cc_getreg cc_raddpi cc_raddxd cc_raddrr);
$kind{cc_ldrz_u32} = 1;
for my $n (sort keys %kind) {
    my @has = grep { $mac{$_}{$n} } qw(riscv64 x86_64 aarch64);
    unless (@has) { delete $kind{$n}; next }
    for my $k (@has) {
        die "optuz: $k $n writes V\n" if $kind{$n} == 3 && writes($k, $n, $V{$k});
        die "optuz: $k $n writes a register local\n" if writes($k, $n, $R{$k});
    }
    $kind{$n} += 16 if grep { writes($_, $n, $L{$_}) } @has;
}
print STDERR "optuz: " . join(' ', map { "$_=$kind{$_}" } sort keys %kind) . "\n" if $ENV{OPTU_LIST};

# (optreg.pl's or_names: appended at its end, at its offset)
sub names_add {
    my ($asc) = @_;
    $t =~ /^  or_names:\n((?:    ascii\n      .*\n)+)/m or die "optuz: no or_names\n";
    my ($end, $body) = ($+[1], $1);
    my $off = 0;
    for my $l ($body =~ /^      (.*)$/mg) { (my $b = $l) =~ s/\\(?:\\|n|x[0-9a-fA-F]{2})/X/g; $off += length $b }
    substr($t, $end, 0) = $asc;
    $off;
}
sub nodes { my ($s) = @_; my @n; while (length $s > 200) { $s =~ s/^(.{150,200}?\\x[0-9a-f]{2})//s or die "optuz: a list\n"; push @n, $1 } push @n, $s if length $s; join '', map { "    ascii\n      $_\n" } @n }
my @kn = sort keys %kind;
my $klist = names_add(nodes(join('', map { "$_\\x00" } @kn) . "\\x00"));
my $kbyte = names_add(nodes(join('', map { sprintf "\\x%02x", $kind{$_} } @kn)));
my @zn = qw(cc_str_8 cc_str_16 cc_str_32 cc_str_64 cc_ldr_u32);
my (%o, $p); $p = 0; for (@zn, 'cc_ldrz_u32') { $o{$_} = $p; $p += length($_) + 1 }
my $zlist = names_add("    ascii\n      " . join('', map { "$_\\x00" } @zn) . "\\x00cc_ldrz_u32\\x00\n");
$o{cc_ldrz_u32} += 1;
my $la = sub { my ($o, $r) = @_; "la or_names $r\nli32 $o t3\nadd t3 $r $r" };

# ---- the variables
once(\$t, "  optu_sd:\n    reserve\n      8\n", "  optu_sd:\n    reserve\n      8\n  optu_rb:\n    reserve\n      8\n  optu_rp:\n    reserve\n      8\n", 'optu_sd');
# (each place optu's slots are forgotten: the register locals too)
my $n = ($t =~ s/^( +)(la\n\1  optu_sb\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n)/$1 . $2 . join('', map { "$1la\n$1  $_\n$1  t0\n$1sd\n$1  0\n$1  zero\n$1  t0\n" } qw(optu_rb optu_rp))/mge);
$n == 5 or die "optuz: optu's resets: $n\n";

# ---- optuk: where its table has none, optuz_k's list
edit(\$t, 'optuk', asm(8, "
    UK0:
    li 0 a0
    ret
"), asm(8, "
    UK0:
    addi -16 sp sp
    sd 0 ra sp
    @{[ $la->($klist, 'a1') ]}
    li 0 a2
    li 0 a3
    call orin
    bltz UKN a0
    @{[ $la->($kbyte, 't1') ]}
    add a0 t1 t1
    lbu 0 t1 a0
    j UKR
    UKN:
    li 0 a0
    UKR:
    ld 0 sp ra
    addi 16 sp sp
    ret
"));
# ---- optut: optuz first (outside arm); at UXK its primitive in place of a0 where optuz set one
edit(\$t, 'optut', asm(8, "
    li 1 t1
    beq rel:UXK t1 t0
"), asm(8, "
    li 1 t1
    beq rel:UXK t1 t0
    call optuz
"), asm(8, "
    UXK:
    mv s4 s10
"), asm(8, "
    UXK:
    la optu_rp t0
    ld 0 t0 s10
    bnez UXR s10
    mv s4 s10
"));
{
    my ($fa, $ta) = find(\$t, 'optut');
    die "optuz: optut has UZ labels\n" if substr($t, $fa, $ta - $fa) =~ /^ +UZ\w*:$/m;
}

my $f = fn('optuz', "
    enter8
    mv a0 s4
    mv a2 s6
    la optu_rp t0
    sd 0 zero t0
    la targ_abi t0
    ld 0 t0 t0
    li 4 t1
    bne rel:UZ9 t1 t0
    li 1 t1
    bne rel:UZ9 t1 a1
    li 32 t1
    bgeu rel:UZ9 t1 s6
    @{[ $la->($zlist, 'a1') ]}
    li 0 a2
    li 0 a3
    call orin
    bltz UZ9 a0
    mv a0 s5
    li 1 t1
    sll s6 t1 s7
    la optu_rb t0
    ld 0 t0 t2
    la optu_v t3
    ld 0 t3 t3
    li 4 t1
    beq rel:UZL t1 s5
    li 3 t1
    beq rel:UZ6 t1 s5
    or s7 t2 t2
    sd 0 t2 t0
    li 2 t1
    bne rel:UZ9 t1 s5
    beqz UZ9 t3
    @{[ $la->($zlist + $o{cc_str_64}, 't4') ]}
    la optu_rp t0
    sd 0 t4 t0
    j UZ9
    UZ6:
    or s7 t2 t2
    bnez UZ7 t3
    xor s7 t2 t2
    UZ7:
    sd 0 t2 t0
    j UZ9
    UZL:
    and s7 t2 t2
    beqz UZ9 t2
    @{[ $la->($zlist + $o{cc_ldrz_u32}, 't4') ]}
    la optu_rp t0
    sd 0 t4 t0
    UZ9:
    leave8
", 6);
$f =~ s/^(      optuz:\n)/$1        comment\n          with -O on riscv64, for optut (a0..a5 a primitive): which register locals are zero-extended from 32 bits (optu_rb) after a cc_str_N r\n          and in optu_rp what to emit in its place: cc_str_64 r for cc_str_32 r where V is so, cc_ldrz_u32 r for cc_ldr_u32 r where r is so; 0 for itself (optuz.pl)\n/m or die;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
$t =~ s/^(          with -O what stage D emits \(optdem, a0\.\.a5 kept\): whether V and L, and each slot pushed, are zero-extended from 32 bits \(optu_v, optu_l, optu_sb\), after it; a0 the primitive to emit \(cc_uw as cc_uwl or cc_ext_u32\), 0 for none \(optu\.pl\))\n/$1\n          on riscv64 also which register locals are so (optu_rb), and cc_ldr_u32 r is cc_ldrz_u32 r, cc_str_32 r is cc_str_64 r where they are so (optuz.pl)\n/m or die "optuz: optut's comment\n";
$t =~ s/^(      optuk:\n        comment\n          .*?)\n/$1\n          where it has none, optuz.pl's list (optuz_k: the syncs, cc_addsl, the register locals' and the globals' loads)\n/m or die "optuz: optuk's comment\n";
save();

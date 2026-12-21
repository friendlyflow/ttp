# optidxn.pl: -O, optidx.pl's element and field and optldl.pl's p - q on
# riscv64 and aarch64 too (lane S4, item 3), after optspf.pl; run with
# T=macros/<target>.ff.txt for each target (then make refresh), then on
# ttpc.ff (in src/compiler: it reads macros/<target>.ff.txt).
#
#   a[i] was li k into X, mul, the base into L, add, the load: on riscv64
#   li, mul, add, load (5 to 6 with the pop), aarch64 mov, madd, add, ldr.
#   Stage C's states 40..46 (optidx.pl) now run on riscv64 and aarch64 as
#   on x86_64 (not on arm: targ_abi 2, 3, 4); what they make there is
#     V = L + V * k (cc_addsl n, k = 2^n: riscv64 slli and add, aarch64
#       add x0, x9, x0, lsl #n; cc_add where k is 1), where x86_64 has its
#       lea or its load at L + V * k + d;
#     then the load at V + d (cc_lddx_X d: riscv64 lb .. ld d(a0), aarch64
#       ldursb .. ldur [x0, #d]) where d fits (riscv64 -2048..2047, aarch64
#       -256..255), else V + d first (below) and cc_lddx_X 0;
#     V + d (cc_addxd d: riscv64 addi, aarch64 add #d) where d fits
#       (riscv64 -2048..2047, aarch64 0..4095), else li d into X and
#       cc_addx as before.
#   p - q of chars and of an element of 2^n bytes (state 40 and
#   cc_ptrdiff): cc_ptrd1 and cc_ptrdp on riscv64 (sub, and srai, andi,
#   add, srai), cc_ptrd1 on aarch64 (sub; the other as before). X is not
#   k after them, as on x86_64 (check-Ol's optxcheck.pl knows them).
#
# The decisions depend only on the primitives' names, li's values and the
# target, the same in both passes. Not inside compile time. Without -O
# every byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my @tx = qw(i8 i16 i32 i64 u8 u16 u32 u64);

# ---- the macros
if ($tf =~ m{(?:^|/)(x86_64|riscv64|aarch64|arm)\.ff\.txt$}) {
    my $k = $1;
    exit if $k eq 'x86_64' || $k eq 'arm';
    my (%ld, $m, $line);
    if ($k eq 'riscv64') {
        %ld = (i8 => 'lb', i16 => 'lh', i32 => 'lw', i64 => 'ld', u8 => 'lbu', u16 => 'lhu', u32 => 'lwu', u64 => 'ld');
        $m = fn('cc_addsl', "n\nslli n a0 a0\nadd a0 t0 a0");
        $m .= fn("cc_lddx_$_", "d\n$ld{$_} d a0 a0") for @tx;
        $m .= fn('cc_addxd', "d\naddi d a0 a0");
        $m .= fn('cc_ptrd1', "sub a0 t0 a0");
        $m .= fn('cc_ptrdp', "km1\nn\nsub a0 t0 a0\nsrai 63 a0 t1\nandi km1 t1 t1\nadd t1 a0 a0\nsrai n a0 a0");
        $line = "    cc_addsl n (optidxn.pl): V = L + V * 2^n (slli, add); cc_lddx_X d, cc_addxd d: the load at V + d, V + d (d -2048..2047); cc_ptrd1, cc_ptrdp k-1 n: (L - V) / 1, / 2^n toward zero, as cc_ptrdiff (X not set).\n";
    } else {
        %ld = (i8 => 'ldursb', i16 => 'ldursh', i32 => 'ldursw', i64 => 'ldur', u8 => 'ldurb', u16 => 'ldurh', u32 => 'ldurw', u64 => 'ldur');
        $m = fn('cc_addsl', "n\nadd.sh 0 x0 n x9 x0");
        $m .= fn("cc_lddx_$_", "d\n$ld{$_} d x0 x0") for @tx;
        $m .= fn('cc_addxd', "d\naddi d x0 x0");
        $m .= fn('cc_ptrd1', "sub x0 x9 x0");
        $line = "    cc_addsl n (optidxn.pl): V = L + V * 2^n (add, lsl #n); cc_lddx_X d: the load at V + d (ldur, d -256..255); cc_addxd d: V + d (d 0..4095); cc_ptrd1: L - V, as cc_ptrdiff of chars.\n";
    }
    $t =~ s/^(opt:\n  comment\n(?:    .*\n)+)/$1$line/m or die "optidxn: no opt: group in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$m/m or die "optidxn: no opt: group in $tf\n";
    save();
    exit;
}
for my $k (qw(riscv64 aarch64)) {
    open my $h, '<', "macros/$k.ff.txt" or die "optidxn: macros/$k.ff.txt: $!\n";
    local $/; my $s = <$h>;
    $s =~ /^  cc_addsl:\n/m or die "optidxn: macros/$k.ff.txt has no cc_addsl (T=macros/<target>.ff.txt first)\n";
}

# ---- optx_tab: its names' offsets (optidx.pl's, and cc_addsl appended)
$t =~ /^  optx_tab:\n((?:    ascii\n      .*\n)+)/m or die "optidxn: no optx_tab\n";
my ($xend, $xb) = ($+[1], '');
for my $l ($1 =~ /^      (.*)$/mg) {
    next if $l eq '\e';
    (my $b = $l) =~ s/\\(?:(\\)|(n)|x([0-9a-fA-F]{2}))/defined $1 ? "\\" : defined $2 ? "\n" : chr hex $3/ge;
    $xb .= $b;
}
my %xo;
for ([x => "cc_x\0"], [add => "cc_add\0"], [addx => "cc_addx\0"], [lea => "cc_leaix\0"], [ldix => "cc_ldix_i8\0"], [lddx => "cc_lddx_i8\0"], [addxd => "cc_addxd\0"]) {
    my $i = index($xb, $_->[1]);
    die "optidxn: $_->[1] not in optx_tab\n" if $i < 0;
    $xo{$_->[0]} = $i;
}
$xo{addsl} = length $xb;
substr($t, $xend, 0) = "    ascii\n      cc_addsl\\x00\n";
my $xa = sub { my ($i, $o, $r) = @_; my $c = "${i}la optx_tab $r\n"; while ($o > 2000) { $c .= "${i}addi 2000 $r $r\n"; $o -= 2000 } "$c${i}addi $o $r $r" };
my $xla = sub { my $c = shift; $c =~ s/^(\s*)la optx:(\w+) (\S+)$/$xa->($1, $xo{$2} \/\/ die("optidxn: $2\n"), $3)/mge; $c };
my $dl = $xo{lddx} - $xo{ldix};

# ---- optsync's list again, with cc_addsl (as optidx.pl makes it)
{
    my (%all, %kill, %body);
    for my $k (qw(riscv64 x86_64 aarch64 arm)) {
        open my $h, '<', "macros/$k.ff.txt" or die "optidxn: macros/$k.ff.txt: $!\n";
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
    die "optidxn: cc_addsl not kept by optsync\n" unless grep { $_ eq 'cc_addsl' } @keep;
    sub h { my $h = 0; $h = ($h * 31 + ord) & 0xffffffff for split //, $_[0]; $h & 511 }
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
    die "optidxn: the names are past 32 KiB\n" if $off > 32767;
    my $tab = '';
    for my $d (0 .. 127) {
        my $v = join "", map { sprintf "%04x", $slot[4 * $d + 3 - $_] } 0 .. 3;
        $tab .= "    dword\n      0x$v\n";
    }
    my @nm;
    while (length $blob > 200) { $blob =~ s/^(.{180,200}?\\x00)//s or $blob =~ s/^(.{200})//s; push @nm, $1 }
    push @nm, $blob if length $blob;
    my $nm = join '', map { "    ascii\n      $_\n" } @nm;
    $t =~ s/^  opt_spnm:\n.*?^  opt_spht:\n(?:    dword\n      0x[0-9a-f]+\n){128}/  opt_spnm:\n$nm  align\n    8\n  opt_spht:\n$tab/ms or die "optidxn: optsync's table\n";
}

# ---- optc: states 40..46 on riscv64 and aarch64 too
edit(\$t, 'optc', asm(8, "
    OXT:
    li 40 t0
    bge rel:OX1 t0 s10
    bnez OTOP s10
    la targ_abi t0
    ld 0 t0 t0
    li 3 t1
    bne rel:OTOP t1 t0
"), asm(8, "
    OXT:
    li 40 t0
    bge rel:OX1 t0 s10
    bnez OTOP s10
    la targ_abi t0
    ld 0 t0 t0
    addi -2 t0 t0
    li 2 t1
    bltu rel:OTOP t0 t1
"));
# (state 40 and cc_ptrdiff: on aarch64 only k 1)
edit(\$t, 'optc', asm(10, "
    call cstreq
    beqz OXA a0
    la optc_s t0
    sd 0 zero t0
    la optx_k t0
    ld 0 t0 t1
"), asm(10, "
    call cstreq
    beqz OXA a0
    la targ_abi t0
    ld 0 t0 t0
    addi -2 t0 t0
    seqz t0 t0
    la optx_k t1
    ld 0 t1 t1
    addi -1 t1 t1
    sltu t1 zero t1
    and t1 t0 t0
    bnez OXA t0
    la optc_s t0
    sd 0 zero t0
    la optx_k t0
    ld 0 t0 t1
"));
# (state 45 and a load: cc_lddx_X d where d fits)
edit(\$t, 'optc', asm(10, $xla->("
    call orin
    bltz OXF a0
    slli 2 a0 t1
    slli 3 a0 t2
    add t1 t2 t1
    la optx:lddx s4
")), asm(10, $xla->("
    call orin
    bltz OXF a0
    mv a0 s11
    la optx_d t0
    ld 0 t0 a0
    li 0 a1
    call optxf
    beqz OXF a0
    mv s11 a0
    slli 2 a0 t1
    slli 3 a0 t2
    add t1 t2 t1
    la optx:lddx s4
")));
# (state 42 and a load, after its pop: stage C's own where it is not x86_64)
edit(\$t, 'optc', asm(8, "
    OXE1:
    li 2 s5
"), asm(8, "
    OXE1:
    mv s4 a0
    call optxn
    li 0 s10
    bnez OCH a0
    li 2 s5
"));
$t =~ s/^(      optc:\n        comment\n(?:          .*\n)*?          40 cc_li_pos k cc_x held \(k 1 2 4 8, )x86_64\)/$1x86_64, riscv64, aarch64: optidxn.pl)/m or die "optidxn: optc's comment\n";

# ---- optcf: an element's lea and a field's add as each target has them
edit(\$t, 'optcf', asm(8, $xla->("
    OFX6:
    la optx:lea a0
    li 2 a1
    la optx_k t0
    ld 0 t0 a2
    la optx_d t0
    ld 0 t0 a3
    li 0 a5
    call prim0
")), asm(8, "
    OFX6:
    call optxl
"), asm(10, $xla->("
    la optx:addxd a0
    li 1 a1
    la optx_d t0
    ld 0 t0 a2
    li 0 a5
    call prim0
")), asm(10, "
    la optx_d t0
    ld 0 t0 a0
    call optxa
"));

# ---- the functions
my $f = '';
# a0 1 where d (a0) fits the target's cc_lddx_X (a1 0) or cc_addxd (a1 1); t0..t2
$f .= fn('optxf', "
    la targ_abi t0
    ld 0 t0 t0
    li 3 t1
    beq rel:XF1 t1 t0
    li 4 t1
    beq rel:XF4 t1 t0
    li 2 t1
    bne rel:XF0 t1 t0
    bnez XF2 a1
    li -256 t1
    blt rel:XF0 t1 a0
    li 255 t1
    blt rel:XF0 a0 t1
    j XF1
    XF2:
    srli 12 a0 t1
    bnez XF0 t1
    j XF1
    XF4:
    li -2048 t1
    blt rel:XF0 t1 a0
    li 2047 t1
    blt rel:XF0 a0 t1
    XF1:
    li 1 a0
    ret
    XF0:
    li 0 a0
    ret
", 6);
# V + d (a0), optc_in set by the caller: cc_addxd d where it fits, else li d into X and cc_addx
$f .= fn('optxa', $xla->("
    enter1
    mv a0 s4
    li 1 a1
    call optxf
    beqz XA1 a0
    la optx:addxd a0
    li 1 a1
    mv s4 a2
    li 0 a5
    call prim0
    leave1
    XA1:
    la opt_lipos a0
    bgez XA2 s4
    la opt_lineg a0
    XA2:
    li 2 a1
    mv s4 a2
    li 0 a3
    la optx:x a5
    call prim0
    la optx:addx a0
    li 0 a1
    li 0 a5
    call prim0
    leave1
"), 6);
# V = L + V * k (optx_k), optc_in set by the caller: cc_add where k is 1, else cc_addsl n (k = 2^n)
$f .= fn('optxs', $xla->("
    addi -16 sp sp
    sd 0 ra sp
    la optx_k t0
    ld 0 t0 t1
    li 1 t0
    bne rel:XS1 t0 t1
    la optx:add a0
    li 0 a1
    li 0 a5
    call prim0
    j XS9
    XS1:
    srli 1 t1 t2
    srli 3 t1 t3
    sub t3 t2 a2
    la optx:addsl a0
    li 1 a1
    li 0 a5
    call prim0
    XS9:
    ld 0 sp ra
    addi 16 sp sp
    ret
"), 6);
# an element's address (states 42, 43 flushed), optc_in set by the caller: x86_64's lea, else optxs and optxa (optx_d)
$f .= fn('optxl', $xla->("
    addi -16 sp sp
    sd 0 ra sp
    la targ_abi t0
    ld 0 t0 t0
    li 3 t1
    bne rel:XL1 t1 t0
    la optx:lea a0
    li 2 a1
    la optx_k t0
    ld 0 t0 a2
    la optx_d t0
    ld 0 t0 a3
    li 0 a5
    call prim0
    j XL9
    XL1:
    call optxs
    la optx_d t0
    ld 0 t0 a0
    beqz XL9 a0
    call optxa
    XL9:
    ld 0 sp ra
    addi 16 sp sp
    ret
"), 6);
# a0 0 on x86_64; else an element's load (cc_ldix_X name a0, k optx_k, d optx_d, its pop emitted) as the target has it: optxs, then cc_lddx_X d where d fits, else optxa and cc_lddx_X 0; a0 1
$f .= fn('optxn', "
    enter2
    la targ_abi t0
    ld 0 t0 t0
    li 3 t1
    bne rel:XN1 t1 t0
    li 0 a0
    leave2
    XN1:
    addi $dl a0 s4
    la optc_in t0
    li 1 t1
    sd 0 t1 t0
    call optxs
    la optx_d t0
    ld 0 t0 s5
    mv s5 a0
    li 0 a1
    call optxf
    bnez XN2 a0
    mv s5 a0
    call optxa
    li 0 s5
    XN2:
    mv s4 a0
    li 1 a1
    mv s5 a2
    li 0 a5
    call prim0
    la optc_in t0
    sd 0 zero t0
    li 1 a0
    leave2
", 6);
my %cmt = (optxf => 'a0 1 where d (a0) fits the target\'s cc_lddx_X (a1 0) or cc_addxd (a1 1): x86_64 any, riscv64 -2048..2047, aarch64 -256..255 and 0..4095 (optidxn.pl)',
    optxa => 'V + d (a0) as stage C emits it: cc_addxd d where it fits, else li d into X and cc_addx (optidxn.pl)',
    optxs => 'V = L + V * k (optx_k) as stage C emits it: cc_add where k is 1, else cc_addsl n (optidxn.pl)',
    optxl => 'an element\'s address as stage C emits it (optcf): x86_64 cc_leaix k d, else optxs and optxa (optidxn.pl)',
    optxn => 'a0 0 on x86_64; else an element\'s load (cc_ldix_X a0, k, d, its pop emitted) as stage C emits it: optxs, cc_lddx_X d, or optxa and cc_lddx_X 0; a0 1 (optidxn.pl)');
$f =~ s/^(      (\w+):\n)/$1 . ($cmt{$2} ? "        comment\n          $cmt{$2}\n" : '')/mge;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

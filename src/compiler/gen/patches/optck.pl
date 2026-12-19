# optck.pl: -O, an element of a constant index as an offset (lane S4, item
# 2), after optsc.pl; run on ttpc.ff.
#
#   p[1] and a field after it were the base into L (stage D's cc_setreg
#   cc_l in place of the push and the pop), li 1 into V, the scaled add
#   (cc_addsl n, or cc_add where the size is 1: optidxn.pl, optia.pl), the
#   load at V + 0 (cc_lddx_X 0): riscv64 mv t0, a0, li a0, 1, slli, add,
#   ld 0(a0). Stage E (optbj.pl) now knows where L is V (optck_v +0: the
#   primitive before was cc_setreg cc_l); an li into V of c >= 0 then is
#   held (state 8), and a cc_add or cc_addsl n after it is V + d, d = c
#   << n, held as cc_addxd d (state 9) where d fits (optxf: riscv64
#   -2048..2047, aarch64 0..4095, arm 0..255, x86_64 any); a cc_lddx_X 0
#   after that is cc_lddx_X d where d fits the load (optxf), else the
#   cc_addxd goes first. L stays the base (the cc_setreg is kept). Anything
#   else, or a flush, emits what is held as it was (optckf). x86_64's
#   elements are cc_leaix and cc_ldix_X (optidx.pl): not these.
#   optck_v: +0 L is V, +8 the li (a0..a5), +56 d.
#
# The decisions depend only on the primitives' names and li's values, the
# same in both passes. Not inside compile time. Without -O every byte is as
# before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
exit if $tf =~ m{macros/};

# (optreg.pl's or_names: appended at its end, at its offset)
sub names_add {
    my ($asc) = @_;
    $t =~ /^  or_names:\n((?:    ascii\n      .*\n)+)/m or die "optck: no or_names\n";
    my ($end, $body) = ($+[1], $1);
    my $off = 0;
    for my $l ($body =~ /^      (.*)$/mg) { (my $b = $l) =~ s/\\(?:\\|n|x[0-9a-fA-F]{2})/X/g; $off += length $b }
    substr($t, $end, 0) = $asc;
    $off;
}
my @nm = ('cc_add', 'cc_addsl', 'cc_addxd', map { "cc_lddx_$_" } qw(i8 i16 i32 i64 u8 u16 u32 u64));
my (%o, $p); $p = 0; for (@nm) { $o{$_} = $p; $p += length($_) + 1 }
my $base = names_add("    ascii\n      " . join('', map { "$_\\x00" } @nm[0 .. 2]) . "\n    ascii\n      " . join('', map { "$_\\x00" } @nm[3 .. $#nm]) . "\\x00\n");
my $la = sub { my ($k, $r) = @_; "la or_names $r\nli32 " . ($base + $o{$k}) . " t3\nadd t3 $r $r" };

# ---- the variable
once(\$t, "  optpc_v:\n    reserve\n      96\n", "  optpc_v:\n    reserve\n      96\n  optck_v:\n    reserve\n      64\n", 'optpc_v');
# (the resets of a pass and of generic's compile, after optbj.pl's of opte_v: L is V no more)
my $n = ($t =~ s/^( +)(la\n\1  opte_v\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n\1sd\n\1  8\n\1  zero\n\1  t0\n\1sd\n\1  16\n\1  zero\n\1  t0\n)/$1 . $2 . "$1la\n$1  optck_v\n$1  t0\n$1sd\n$1  0\n$1  zero\n$1  t0\n"/mge);
$n == 2 or die "optck: the resets: $n\n";

{
    my ($fa, $ta) = find(\$t, 'opte');
    die "optck: opte has EK labels\n" if substr($t, $fa, $ta - $fa) =~ /^ +EK\w*:$/m;
}
# ---- opte: first, where L is V (optck_v), states 8 and 9
edit(\$t, 'opte', asm(8, "
    mv a5 s9
    la opte_v t0
    ld 0 t0 t1
    beqz E1 t1
    li 6 t2
"), asm(8, "
    mv a5 s9
    la optck_v t0
    ld 0 t0 s10
    sd 0 zero t0
    la opte_v t0
    ld 0 t0 t2
    li 8 t3
    beq rel:EK8 t3 t2
    li 9 t3
    beq rel:EK9 t3 t2
    bnez EK1 t2
    beqz EK0 s10
    bltz EK0 s6
    beqz EK0 s9
    mv s4 a0
    la opt_lipos a2
    call cstreq
    beqz EK0 a0
    mv s9 a0
    la opt_v a2
    call cstreq
    beqz EK0 a0
    la optck_v t0
    sd 8 s4 t0
    sd 16 s5 t0
    sd 24 s6 t0
    sd 32 s7 t0
    sd 40 s8 t0
    sd 48 s9 t0
    la opte_v t0
    li 8 t1
    sd 0 t1 t0
    li 1 t1
    la opt_held t0
    sd 0 t1 t0
    li 1 t0
    leave8
    EK8:
    la optck_v t0
    ld 24 t0 s10
    bnez EK8B s5
    mv s4 a0
    @{[ $la->('cc_add', 'a2') ]}
    call cstreq
    beqz EKF a0
    mv s10 s11
    j EK8D
    EK8B:
    li 1 t1
    bne rel:EKF t1 s5
    li 63 t1
    bltu rel:EKF s6 t1
    mv s4 a0
    @{[ $la->('cc_addsl', 'a2') ]}
    call cstreq
    beqz EKF a0
    sll s6 s10 s11
    srl s6 s11 t1
    bne rel:EKF t1 s10
    EK8D:
    mv s11 a0
    li 1 a1
    call optxf
    beqz EKF a0
    la optck_v t0
    sd 56 s11 t0
    la opte_v t0
    li 9 t1
    sd 0 t1 t0
    li 1 t0
    leave8
    EK9:
    li 1 t1
    bne rel:EKF t1 s5
    bnez EKF s6
    mv s4 a0
    @{[ $la->('cc_lddx_i8', 'a1') ]}
    li 0 a2
    li 0 a3
    call orin
    bltz EKF a0
    la optck_v t0
    ld 56 t0 s11
    mv s11 a0
    li 0 a1
    call optxf
    beqz EKF a0
    la opte_v t0
    sd 0 zero t0
    mv s4 a0
    li 1 a1
    mv s11 a2
    li 0 a3
    li 0 a4
    li 0 a5
    call opteem
    li 1 t0
    leave8
    EKF:
    call optckf
    j EK2
    EK0:
    beqz EK1 s9
    mv s4 a0
    la opt_setreg a2
    call cstreq
    beqz EK1 a0
    mv s9 a0
    la opt_l a2
    call cstreq
    beqz EK1 a0
    la optck_v t0
    li 1 t1
    sd 0 t1 t0
    EK1:
    EK2:
    mv s4 a0
    mv s5 a1
    mv s6 a2
    mv s7 a3
    mv s8 a4
    mv s9 a5
    la opte_v t0
    ld 0 t0 t1
    beqz E1 t1
    li 6 t2
"));

# ---- optefx (a flush, and E2): states 8 and 9 emit what they hold; L is V no more
edit(\$t, 'optefx', asm(8, "
    beqz F9 s4
    li 6 t1
    blt rel:FP0 t1 s4
"), asm(8, "
    beqz F9 s4
    li 8 t1
    blt rel:FK0 t1 s4
    call optckf
    leave2
    FK0:
    li 6 t1
    blt rel:FP0 t1 s4
"), asm(8, "
    la opte_v t0
    ld 0 t0 s4
"), asm(8, "
    la optck_v t0
    sd 0 zero t0
    la opte_v t0
    ld 0 t0 s4
"));

# ---- the function
my $f = fn('optckf', "
    la opte_v t0
    ld 0 t0 t1
    li 8 t2
    blt rel:KF9 t2 t1
    addi -16 sp sp
    sd 0 ra sp
    sd 0 zero t0
    li 8 t2
    bne rel:KF1 t2 t1
    la optck_v t0
    ld 8 t0 a0
    ld 16 t0 a1
    ld 24 t0 a2
    ld 32 t0 a3
    ld 40 t0 a4
    ld 48 t0 a5
    call opteem
    j KF8
    KF1:
    @{[ $la->('cc_addxd', 'a0') ]}
    li 1 a1
    la optck_v t0
    ld 56 t0 a2
    li 0 a3
    li 0 a4
    li 0 a5
    call opteem
    KF8:
    ld 0 sp ra
    addi 16 sp sp
    KF9:
    ret
", 6);
$f =~ s/^(      optckf:\n)/$1        comment\n          what stage E's states 8 and 9 hold (optck_v: an li into V, or V + d as cc_addxd d) emitted as it was, state 0 (optck.pl)\n/m;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
$t =~ s/^(      opte:\n        comment\n          .*\n)/$1          states 8 and 9: after cc_setreg cc_l an li c into V held, a cc_add or cc_addsl n after it V + (c << n) as cc_addxd, a cc_lddx_X 0 after that cc_lddx_X d (optck.pl)\n/m or die "optck: opte's comment\n";
save();

# optbj.pl: -O, a conditional jump over a jump made one (lane S4, loop
# rotation's first part), after optdq.pl; run on ttpc.ff.
#
#   if (c) break; and a loop's test at its bottom come out as a conditional
#   jump over a jump: cc_jXX L1, cc_jmp L2, label L1 (x86_64 jge L1; jmp
#   L2; L1:). Stage E, the last of -O (prim0's Z9, after optsync.pl and
#   check-Ol's checks, before optdq.pl and optsh.pl), holds a conditional
#   jump of a known label (optecj: cc_j + eq ne lt ge gt le ltu geu gtu leu
#   with "" pi ni r rr, z nz with "" _p): jcond names its label (opte_v
#   +8, while seq runs), optdead.pl's EJ the label of the cc_jmp it emits.
#   A cc_jmp after it is held too. The label placed next (label: opte_v
#   +16 while it flushes) is the conditional jump's, or one cjalias placed
#   where it is (cj_al): the two are the other condition's jump to L2
#   (opteinv: cc_jge L1 is cc_jlt L2), in place of both. Anything else, or
#   a flush (optflush, after stage D's), emits what it holds as it was
#   (opteem: prim0 again, past stage E, opte_v +40). sp: nothing between
#   the two moved it (it would have emitted them), so the jump to L2 leaves
#   with sp as the cc_jmp did, and L1 is reached with sp as its jump had
#   it (optcjl.pl's and optif.pl's records hold).
#
#   opte_v: +0 state (0 none, 1 a jump held, 2 and a cc_jmp), +8 jcond's
#   label + 1, +16 the label being placed + 1, +24 the cc_jmp's label + 1,
#   +32 the conditional jump's + 1, +40 opteem runs, +48 its primitive
#   (a0..a5), +96 the cc_jmp's, +144 the name made, +168 the label + 1 of
#   the jump opteemj emits.
#
# The decisions depend only on the primitives' names and the labels'
# numbers, the same in both passes. Not inside compile time. Without -O
# every byte is as before (stage E holds nothing).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# ---- the variables
once(\$t, "  optd_buf:\n    reserve\n      384\n", "  optd_buf:\n    reserve\n      384\n  opte_v:\n    reserve\n      256\n", 'optd_buf');

# ---- each pass and generic's compile: none held, no label
my $n = ($t =~ s/^( +)(la\n\1  optc_s\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n\1la\n\1  optd_s\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n)/$1 . $2 . "$1la\n$1  opte_v\n$1  t0\n$1sd\n$1  0\n$1  zero\n$1  t0\n$1sd\n$1  8\n$1  zero\n$1  t0\n$1sd\n$1  16\n$1  zero\n$1  t0\n"/mge);
$n == 2 or die "optbj: the resets: $n\n";

# ---- prim0: what opteem emits skips stage E (and every stage before it)
edit(\$t, 'prim0', "        la\n          opt_on\n          t0\n        ld\n          0\n          t0\n          t0\n        beqz\n          Z9\n          t0\n",
    asm(8, "
    la opte_v t0
    ld 40 t0 t0
    bnez ZE t0
") . "        la\n          opt_on\n          t0\n        ld\n          0\n          t0\n          t0\n        beqz\n          Z9\n          t0\n");
# ---- prim0's Z9: stage E
# (flat: Z9 and ZE empty labels, optlcheck.pl's check of what arrives goes right after Z9, before stage E)
edit(\$t, 'prim0', "        Z9:\n", "        Z9:\n" . asm(8, "
    la opt_on t0
    ld 0 t0 t0
    beqz ZE t0
    la ccs t0
    ld CC_jit t0 t0
    bnez ZE t0
    addi -64 sp sp
    sd 0 ra sp
    sd 8 a0 sp
    sd 16 a1 sp
    sd 24 a2 sp
    sd 32 a3 sp
    sd 40 a4 sp
    sd 48 a5 sp
    call opte
    ld 0 sp ra
    ld 8 sp a0
    ld 16 sp a1
    ld 24 sp a2
    ld 32 sp a3
    ld 40 sp a4
    ld 48 sp a5
    addi 64 sp sp
    beqz ZE t0
    ret
") . "        ZE:\n");
$t =~ s/^(      prim0:\n        comment\n)/$1          with -O stage E holds a conditional jump and a cc_jmp after it: at the first one's label they are one, the other condition's (opte, optbj.pl)\n/m or die;

# ---- F0 (optflush): stage E's after stage D's
edit(\$t, 'opt', "          call\n            optcf\n          call\n            optdf\n", "          call\n            optcf\n          call\n            optdf\n          call\n            optef\n");

# ---- jcond: its label known to stage E while seq runs
edit(\$t, 'jcond', "        slli\n          3\n          a0\n          a0\n", asm(8, "
    la opte_v t1
    addi 1 a0 t2
    sd 8 t2 t1
    slli 3 a0 a0
"), "        mv\n          t0\n          a0\n        j\n          seq\n", asm(8, "
    mv t0 a0
    addi -16 sp sp
    sd 0 ra sp
    call seq
    la opte_v t0
    sd 8 zero t0
    ld 0 sp ra
    addi 16 sp sp
    ret
"));

# ---- optdead.pl's EJ: the label of the cc_jmp it emits
{
    my ($from, $to) = find(\$t, 'opt');
    my $e = substr($t, $from, $to - $from);
    my $old = asm(10, "
    sd 0 zero t0
    addi -16 sp sp
    sd 0 ra sp
    la opt_jbuf t0
    ld 0 t0 a0
    ld 8 t0 a1
    ld 16 t0 a2
    ld 24 t0 a3
    ld 32 t0 a4
    ld 40 t0 a5
    call prim0
    ld 0 sp ra
    addi 16 sp sp
    ret
");
    my $new = asm(10, "
    sd 0 zero t0
    addi -32 sp sp
    sd 0 ra sp
    la opte_v t0
    ld 8 t0 t1
    sd 8 t1 sp
    la opt_jlab t1
    ld 0 t1 t1
    addi 1 t1 t1
    sd 8 t1 t0
    la opt_jbuf t0
    ld 0 t0 a0
    ld 8 t0 a1
    ld 16 t0 a2
    ld 24 t0 a3
    ld 32 t0 a4
    ld 40 t0 a5
    call prim0
    la opte_v t0
    ld 8 sp t1
    sd 8 t1 t0
    ld 0 sp ra
    addi 32 sp sp
    ret
");
    my $c = () = $e =~ /\Q$old\E/g;
    $c == 1 or die "optbj: EJ found $c times\n";
    $e =~ s/\Q$old\E/$new/;
    substr($t, $from, $to - $from) = $e;
}

# ---- label: the label being placed known to stage E while it flushes (owpre's flush too)
edit(\$t, 'label', "          sp\n        call\n          optjl\n        call\n          ospre\n", "          sp\n" . asm(8, "
    call optel1
    call optjl
    call ospre
"), "        call\n          optjl\n        call\n          optflush\n", asm(8, "
    call optjl
    call optflush
    call optel0
"));

# ---- the functions
my @c = (['ltu', 7], ['geu', 8], ['gtu', 9], ['leu', 10], ['eq', 1], ['ne', 2], ['lt', 3], ['ge', 4], ['gt', 5], ['le', 6], ['nz', 12], ['z', 11]);
my %str = map { ($_->[1] => $_->[0]) } @c;
my $f = '';
# optecj: a0 a name: a0 its condition 1..12 (or 0: not a conditional jump), a1 the suffix after it
{
    my $s = "
    lbu 0 a0 t0
    li 99 t1
    bne rel:C0 t1 t0
    lbu 1 a0 t0
    bne rel:C0 t1 t0
    lbu 2 a0 t0
    li 95 t1
    bne rel:C0 t1 t0
    lbu 3 a0 t0
    li 106 t1
    bne rel:C0 t1 t0
    addi 4 a0 a0
";
    for my $i (0 .. $#c) {
        my ($w, $k) = @{ $c[$i] };
        my $next = $i == $#c ? 'C0' : "CC$i";
        my @b = map { ord } split //, $w;
        for my $j (0 .. $#b) { $s .= "    lbu $j a0 t0\n    li $b[$j] t1\n    bne rel:$next t1 t0\n" }
        $s .= "    addi " . scalar(@b) . " a0 a1\n    li $k t2\n    j SF\n";
        $s .= "    CC$i:\n" unless $i == $#c;
    }
    $s .= "
    C0:
    li 0 a0
    ret
    SF:
    lbu 0 a1 t0
    beqz OK t0
    li 11 t1
    blt rel:SA t1 t2
    li 95 t1
    bne rel:C0 t1 t0
    lbu 1 a1 t0
    li 112 t1
    bne rel:C0 t1 t0
    lbu 2 a1 t0
    bnez C0 t0
    j OK
    SA:
    li 114 t1
    bne rel:SR t1 t0
    lbu 1 a1 t0
    beqz OK t0
    bne rel:C0 t1 t0
    lbu 2 a1 t0
    bnez C0 t0
    j OK
    SR:
    li 112 t1
    beq rel:SI t1 t0
    li 110 t1
    bne rel:C0 t1 t0
    SI:
    lbu 1 a1 t0
    li 105 t1
    bne rel:C0 t1 t0
    lbu 2 a1 t0
    bnez C0 t0
    OK:
    mv t2 a0
    ret
";
    $f .= fn('optecj', $s, 6);
}
# opteinv: a0 a conditional jump's name: a0 the other condition's (opte_v +144), 0 if it is none
{
    my $s = "
    enter2
    call optecj
    beqz I9 a0
    mv a0 s4
    mv a1 s5
    la opte_v t0
    addi 144 t0 t0
    li 99 t1
    sb 0 t1 t0
    sb 1 t1 t0
    li 95 t1
    sb 2 t1 t0
    li 106 t1
    sb 3 t1 t0
    addi 4 t0 t0
";
    for my $k (1 .. 12) {
        my $inv = $k % 2 ? $k + 1 : $k - 1;
        my @b = map { ord } split //, $str{$inv};
        $s .= "    li $k t1\n    bne rel:IN$k t1 s4\n";
        $s .= "    li $b[$_] t1\n    sb $_ t1 t0\n" for 0 .. $#b;
        $s .= "    addi " . scalar(@b) . " t0 t0\n    j IS\n    IN$k:\n";
    }
    $s .= "
    j I9
    IS:
    lbu 0 s5 t1
    sb 0 t1 t0
    beqz ID t1
    addi 1 s5 s5
    addi 1 t0 t0
    j IS
    ID:
    la opte_v a0
    addi 144 a0 a0
    leave2
    I9:
    li 0 a0
    leave2
";
    $f .= fn('opteinv', $s, 6);
}
# opte: stage E, a0..a5 a primitive: t0 1 when it holds it (prim0 then emits nothing), else 0
$f .= fn('opte', "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    mv a4 s8
    mv a5 s9
    la opte_v t0
    ld 0 t0 t1
    beqz E1 t1
    li 1 t2
    bne rel:E2 t2 t1
    ld 8 t0 t1
    beqz E2 t1
    mv s4 a0
    la opt_jmp a2
    call cstreq
    beqz E2 a0
    la opte_v t0
    ld 8 t0 t1
    sd 24 t1 t0
    sd 96 s4 t0
    sd 104 s5 t0
    sd 112 s6 t0
    sd 120 s7 t0
    sd 128 s8 t0
    sd 136 s9 t0
    li 2 t1
    sd 0 t1 t0
    li 1 t0
    leave8
    E2:
    li 0 a0
    call optefx
    E1:
    la opte_v t0
    ld 8 t0 t1
    beqz E9 t1
    mv s4 a0
    call optecj
    beqz E9 a0
    la opte_v t0
    ld 8 t0 t1
    sd 32 t1 t0
    sd 48 s4 t0
    sd 56 s5 t0
    sd 64 s6 t0
    sd 72 s7 t0
    sd 80 s8 t0
    sd 88 s9 t0
    li 1 t1
    sd 0 t1 t0
    la opt_held t0
    sd 0 t1 t0
    li 1 t0
    leave8
    E9:
    li 0 t0
    leave8
", 6);
# optef: optflush's (F0): what stage E holds emitted, a jump and a cc_jmp made one at the jump's label
$f .= fn('optef', "
    li 1 a0
    j optefx
", 6);
# optefx: a0 1 where the two may be made one: what stage E holds emitted
$f .= fn('optefx', "
    enter2
    la opte_v t0
    ld 0 t0 s4
    beqz F9 s4
    sd 0 zero t0
    li 2 t1
    bne rel:FN t1 s4
    beqz FN a0
    ld 16 t0 a0
    beqz FN a0
    ld 32 t0 a1
    call optealias
    beqz FN a0
    la opte_v t0
    ld 48 t0 a0
    call opteinv
    beqz FN a0
    la opte_v t0
    ld 24 t0 t1
    sd 168 t1 t0
    ld 56 t0 a1
    ld 64 t0 a2
    ld 72 t0 a3
    ld 80 t0 a4
    ld 88 t0 a5
    ld 112 t0 t1
    li 1 t2
    bne rel:FT t2 a1
    mv t1 a2
    j FU
    FT:
    mv t1 a3
    FU:
    call opteemj
    leave2
    FN:
    la opte_v t0
    ld 32 t0 t1
    sd 168 t1 t0
    ld 48 t0 a0
    ld 56 t0 a1
    ld 64 t0 a2
    ld 72 t0 a3
    ld 80 t0 a4
    ld 88 t0 a5
    call opteemj
    li 2 t1
    bne rel:F9 t1 s4
    la opte_v t0
    ld 96 t0 a0
    ld 104 t0 a1
    ld 112 t0 a2
    ld 120 t0 a3
    ld 128 t0 a4
    ld 136 t0 a5
    call opteem
    F9:
    leave2
", 6);
# optealias: a0 the label being placed + 1, a1 a jump's + 1: a0 1 when the jump's is it, or placed where it is (cj_al)
$f .= fn('optealias', "
    bne rel:A1 a1 a0
    li 1 a0
    ret
    A1:
    addi -1 a0 a0
    addi -1 a1 a1
    la cj_aln t0
    ld 0 t0 t1
    la cj_al t2
    A2:
    beqz A8 t1
    ld 0 t2 t3
    bne rel:A3 t3 a1
    ld 8 t2 t3
    bne rel:A3 t3 a0
    li 1 a0
    ret
    A3:
    addi 16 t2 t2
    addi -1 t1 t1
    j A2
    A8:
    li 0 a0
    ret
", 6);
# opteemj: a jump emitted (a0..a5; opte_v +168 its label + 1)
$f .= fn('opteemj', "
    j opteem
", 6);
# opteem: a0..a5 emitted past stage E
$f .= fn('opteem', "
    addi -16 sp sp
    sd 0 ra sp
    la opte_v t0
    li 1 t1
    sd 40 t1 t0
    call prim0
    la opte_v t0
    sd 40 zero t0
    ld 0 sp ra
    addi 16 sp sp
    ret
", 6);
# optel1, optel0: label's a0 known to stage E while it flushes; every register kept but t0
$f .= fn('optel1', "
    addi -16 sp sp
    sd 0 t1 sp
    la opte_v t0
    addi 1 a0 t1
    sd 16 t1 t0
    ld 0 sp t1
    addi 16 sp sp
    ret
", 6);
$f .= fn('optel0', "
    la opte_v t0
    sd 16 zero t0
    ret
", 6);
my %cmt = (optecj => 'a0 a name: a0 its condition 1..12 when it is a conditional jump stage E takes (cc_j + eq ne lt ge gt le ltu geu gtu leu, then nothing pi ni r rr; z nz, then nothing _p), else 0; a1 the suffix (optbj.pl)',
    opteinv => 'a0 a conditional jump\'s name: a0 the name of the other condition\'s (opte_v +144), 0 where it is none (optbj.pl)',
    opte => 'stage E of -O (optbj.pl), prim0\'s a0..a5: a conditional jump of a known label held, then a cc_jmp; t0 1 when it holds the primitive, else 0 (what it held emitted first)',
    optef => 'optflush\'s part of stage E (F0, after optdf): what it holds emitted; at the conditional jump\'s label (opte_v +16) it and the cc_jmp after it are the other condition\'s jump to the cc_jmp\'s label',
    optefx => 'what stage E holds emitted (opte_v +0 none); a0 1: a jump and a cc_jmp after it are made one where the label being placed is the jump\'s (optealias)',
    optealias => 'a0 the label being placed + 1, a1 a jump\'s label + 1: a0 1 when they are one, or cjalias placed the jump\'s where the other is (cj_al)',
    opteemj => 'a jump emitted past stage E (a0..a5; opte_v +168 its label + 1)',
    opteem => 'a0..a5 emitted past stage E: prim0 with opte_v +40 set',
    optel1 => 'label\'s a0 (+ 1) the label stage E knows is being placed (opte_v +16); every register kept but t0',
    optel0 => 'no label being placed (opte_v +16); every register kept but t0');
$f =~ s/^(      (\w+):\n)/$1 . ($cmt{$2} ? "        comment\n          $cmt{$2}\n" : '')/mge;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

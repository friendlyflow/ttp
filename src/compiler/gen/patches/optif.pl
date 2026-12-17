# optif.pl: -O, what sp is kept at if's labels and a condition's false
# label (lane S4, item 5), after optcjl.pl; run on ttpc.ff.
#
#   optcjl.pl watches a condition's true label: owjc records what sp is at
#   each jump to it, owpre keeps the label where every way into it has sp
#   at one value, owpost makes that what sp is after it. Every other label
#   forgot what sp is, so the statement after an if (its else label, its
#   end label) set sp again, and a loop's jump back after an if set it
#   before the jump (x86_64 lea N(rbp), rsp; jmp: 5% of roundtrip's
#   instructions). These labels are of the same kind: made by if (its false
#   label, where the condition is no chain, and its end label, of else and
#   else if), by cjln (a chain's false label: of if, ?:...) or as the break
#   label of while, do while, for and switch (a loop's false label too),
#   reached only by the jumps before them (jzv's, the chain's, the jump
#   over else, break's) and by falling in, their address never taken. Now
#   they are watched too (owmark): what sp is is kept after them where
#   every way has one value. A jump to such a label once it is kept stops
#   ttpc, as optcjl.pl's do. A loop's chain (while (p < e && *p == ' '))
#   jumps to its own false label, which cjalias places where the break
#   label is: owalias makes the chain's ways the break label's, and a jump
#   to the chain's label after that stops ttpc (owjc: aliased, 5).
#
# The decisions depend only on the tree and the labels' numbers, the same
# in both passes. Not inside compile time (owmark). Without -O every byte
# is as before (no label is watched).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# ---- cjln: a chain's false label watched
edit(\$t, 'cjln', "        call\n          newlabel\n", "        call\n          newlabel\n" . asm(8, "
    call owmark
"));
# ---- if: its false label (no chain), its end label (else, else if)
edit(\$t, 'if',
    "          call\n            expr\n          call\n            newlabel\n          mv\n            a0\n            s7\n",
    "          call\n            expr\n          call\n            newlabel\n" . asm(10, "
    call owmark
") . "          mv\n            a0\n            s7\n",
    "        call\n          next\n        call\n          newlabel\n        mv\n          a0\n          s4\n",
    "        call\n          next\n        call\n          newlabel\n" . asm(8, "
    call owmark
") . "        mv\n          a0\n          s4\n",
    "          call\n            next\n          call\n            newlabel\n          mv\n            a0\n            s4\n",
    "          call\n            next\n          call\n            newlabel\n" . asm(10, "
    call owmark
") . "          mv\n            a0\n            s4\n");
# ---- the break labels of while, do while, for and switch
my $own = asm(8, "\n    call owmark\n");
edit(\$t, $_, "        call\n          newlabel\n        mv\n          a0\n          s8\n", "        call\n          newlabel\n$own        mv\n          a0\n          s8\n") for qw(while dowhile);
edit(\$t, $_, "        call\n          newlabel\n        la\n          ccs\n          t0\n        sd\n          CC_brk\n", "        call\n          newlabel\n$own        la\n          ccs\n          t0\n        sd\n          CC_brk\n") for qw(forloop switch);
# ---- cjalias: a chain's false label placed where a loop's break label is (while, do while, for): its ways go to the break label
edit(\$t, 'cjalias', "        la\n          cj_aln\n", asm(8, "
    addi -16 sp sp
    sd 0 ra sp
    call owalias
    ld 0 sp ra
    addi 16 sp sp
") . "        la\n          cj_aln\n");
# ---- owjc: a jump to a label aliased (5) stops ttpc, as one to a kept label
edit(\$t, 'owjc', "          li\n            4\n            t3\n          beq\n            rel\n              JD\n            t3\n            t1\n",
    "          li\n            4\n            t3\n          beq\n            rel\n              JD\n            t3\n            t1\n" . asm(10, "
    li 5 t3
    beq rel:JD t3 t1
"));
my $f = fn('owalias', "
    la opt_on t1
    ld 0 t1 t1
    beqz A9 t1
    la ccs t1
    ld CC_jit t1 t1
    bnez A9 t1
    la optw_s t1
    add a1 t1 t2
    lbu 0 t2 t3
    beqz A9 t3
    add a0 t1 t1
    lbu 0 t1 t4
    li 5 t3
    sb 0 t3 t1
    li 1 t3
    beq rel:A9 t3 t4
    li 2 t3
    bne rel:AX t3 t4
    slli 3 a0 t4
    la optw_v t1
    add t4 t1 t4
    ld 0 t4 t4
    slli 3 a1 t3
    add t3 t1 t1
    lbu 0 t2 t3
    addi -1 t3 t3
    bnez A2 t3
    sd 0 t4 t1
    li 2 t3
    sb 0 t3 t2
    j A9
    A2:
    addi -1 t3 t3
    bnez A9 t3
    ld 0 t1 t3
    beq rel:A9 t3 t4
    AX:
    li 3 t3
    sb 0 t3 t2
    A9:
    ret
", 6);
$f =~ s/^(      owalias:\n)/$1        comment\n          a0 a chain's false label, a1 the label it is placed with (cjalias): where a1 is watched, a0's ways become a1's (what sp is at them, optif.pl), a0 aliased (5: a jump to it stops ttpc); a0 a1 kept, t1..t4 not\n/m;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
$t =~ s/^(      cjln:\n        comment\n          a0 the false label of the last record's chain, made if it has none)\n/$1; with -O watched (owmark, optif.pl)\n/m or die "optif: cjln's comment\n";
$t =~ s/^(      owmark:\n        comment\n          )a0 a condition's true label just made \(cjlt\)/${1}a0 a condition's true label just made (cjlt), a false one (cjln), if's false and end labels, a loop's or switch's break label (optif.pl)/m or die "optif: owmark's comment\n";
$t =~ s/^(      label:\n        comment\n          with -O a condition's true label) \(watched, optcjl.pl\)/$1, a false one, if's labels, a break label (watched, optcjl.pl, optif.pl)/m or die "optif: label's comment\n";
save();

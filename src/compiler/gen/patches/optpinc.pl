# optpinc.pl: -O, x++ and x-- as a statement without their old value (lane
# S3), after optcmp.pl; run on ttpc.ff.
#
#   x++ stores x + 1, then makes V the old value (li -1 into X, cc_addx: add
#   $-1 after the store), which a statement of its own throws away. stmt
#   notes where its item starts (opt_stst, CC_cur); unary's postfix ++ and
#   -- ask opdead first: with -O, outside compile time, its operand is that
#   start, the node after its ++ is no operator (the item ends there) and
#   either another item follows or, the last one, the group's value is not
#   used (optcmp.pl's cj_vs, cjvtop 0): then its value is dead and it is
#   compiled as the prefix one is (V the new value, no fix-up). Anything
#   else (an operand of an expression, the last item of a value's group or
#   of a function that returns one, a for's parts follow their own items)
#   keeps it.
#
# The decisions depend only on the tree, the same in both passes. Without
# -O every byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

once(\$t, "  optc_s:\n    reserve\n      8\n", "  optc_s:\n    reserve\n      8\n  opt_stst:\n    reserve\n      8\n  opt_pd:\n    reserve\n      8\n", 'optc_s');

# ---- stmt: where its item starts
edit(\$t, 'stmt', "      stmt:\n        enter2\n", "      stmt:\n        enter2\n" . asm(8, "
    la ccs t0
    ld CC_cur t0 t1
    la opt_stst t0
    sd 0 t1 t0
"));

# ---- unary's postfix ++ and --: as the prefix one where its value is dead
edit(\$t, 'unary', "        L4:\n          call\n            next\n          call\n            next\n          li\n            1\n            s7\n",
    "        L4:\n" . asm(10, "
    call opdead
    call next
    call next
    li 1 s7
    la opt_pd t0
    ld 0 t0 t0
    beqz PDX t0
    li 0 s7
") . asm(8, "
    PDX:
"));

my $f = fn('opdead', "
    addi -16 sp sp
    sd 0 ra sp
    la opt_pd t0
    sd 0 zero t0
    la opt_on t0
    ld 0 t0 t0
    beqz D9 t0
    la ccs t0
    ld CC_jit t0 t1
    bnez D9 t1
    ld CC_cur t0 t1
    ld CC_end t0 t2
    la opt_stst t3
    ld 0 t3 t3
    bne rel:D9 t3 t1
    addi 16 t1 t1
    bgeu rel:DL t2 t1
    ld 0 t1 a0
    call opof
    bgez D9 a0
    j DD
    DL:
    call cjvtop
    bnez D9 a0
    DD:
    li 1 t0
    la opt_pd t1
    sd 0 t0 t1
    D9:
    ld 0 sp ra
    addi 16 sp sp
    ret
", 6);
$f =~ s/^(      opdead:\n)/$1        comment\n          before a postfix ++ or -- (CC_cur its operand): opt_pd 1 where its value is dead, it a statement of its own whose value is not used (optpinc.pl); a0 t0..t3 not kept\n/m;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

# bpdots.pl (F-48): a base pcs function's first statement on arm. bpva takes a base pcs function on arm as variadic
# (CC_va: its floats and doubles in core registers and on the stack, as a variadic function's), and fnbody, after the
# parameters, skipped one node wherever CC_va was set, as the ... of a variadic function. A base pcs function has no
# ... there, so its first statement was dropped, silently: base pcs / int / return / 7 returned what was in r0,
# counter / = / 7 as the first statement stopped with "cannot compile: =". csema writes a comment there, which
# hid it in glibc and libgcc. Now fnbody skips the node only when it is the ... leaf. Test: progs/cbasepcs.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'cc/fnbody', asm(8, "
L2:
    la ccs t0
    ld CC_va t0 t0
    beqz L11 t0
    addi 8 s6 s6
    addi -1 s5 s5
") => asm(8, "
L2:
    la ccs t0
    ld CC_va t0 t0
    beqz L11 t0
    beqz L11 s5
    ld 0 s6 a0
    lbu NODE_children_len a0 t0
    bnez L11 t0
    call kwof
    li KW_dots t0
    bne rel:L11 t0 a0
    addi 8 s6 s6
    addi -1 s5 s5
"));
save();

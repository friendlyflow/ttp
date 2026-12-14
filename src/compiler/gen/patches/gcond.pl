# gcond.pl: F-2 (2026-12-14, found by progs: nettle's ecc-secp224r1.c,
# a struct global's field (-1 != 0) ? f : g): a global's item that is C's
# conditional with an address in an arm, int (*const h) (int) = 1 ? f :
# g, int *p = 1 ? &a : &b, csema's h: / fn / * pointer / : / 1 / ? / f /
# & address / : / g / & address, stopped ttpc: gval's last way for a :
# (L12) runs the : at compile time (ctrun), right for numbers only, so
# gfold.pl stops where gaddrin finds an address in it. Now, before that
# stop, gcond takes a : whose children are cond ? x : y (the ? and the :
# leaves at its top, the : that matches the ? by count, so an arm may hold
# a conditional of its own), with an address in no part of the condition:
# ctrun works out the condition (gqnode: a : holding the children before
# the ?, pnode's, kept by the : so that both passes give ctrun the same
# node: it keeps its results by node; a copy on the stack took another
# global's, a new node each pass ran it again and moved code), and gval gives the arm it picks, of the item's type, as an
# item of its own (a function's or a global's address, a number, a
# conditional again); an arm of several items that gval does not take
# whole (arr + 2) is given to gval as a : of its own (gqnode's too). A
# conditional of numbers only is ctrun's as before; one whose condition
# holds an address still stops (msg_gfold). Test progs/cgcond.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

once(\$t, "\n      gval:\n", "\n" . fn('gcond', "
    # a0 a : of a global's item that holds an address (gaddrin), a1 the
    # item's type: where the : is cond ? x : y and ctrun works out cond, a0
    # the value of the arm it picks (gval) and a1 1; else a1 0
    enter8
    mv a0 s4
    mv a1 s5
    lbu NODE_children_len s4 s8
    ld NODE_children s4 s9
    li 0 s6
GQ1:
    bgeu rel:GQ9 s8 s6
    slli 3 s6 t0
    add t0 s9 t0
    ld 0 t0 t1
    lbu NODE_children_len t1 t2
    bnez GQ2 t2
    lbu NODE_content_len t1 t2
    li 1 t3
    bne rel:GQ2 t3 t2
    ld NODE_content t1 t2
    lbu 0 t2 t2
    li 63 t3
    beq rel:GQ3 t3 t2
GQ2:
    addi 1 s6 s6
    j GQ1
GQ3:
    beqz GQ9 s6
    addi 1 s6 s7
    li 0 s10
GQ4:
    bgeu rel:GQ9 s8 s7
    slli 3 s7 t0
    add t0 s9 t0
    ld 0 t0 t1
    lbu NODE_children_len t1 t2
    bnez GQ6 t2
    lbu NODE_content_len t1 t2
    li 1 t3
    bne rel:GQ6 t3 t2
    ld NODE_content t1 t2
    lbu 0 t2 t2
    li 63 t3
    bne rel:GQ5 t3 t2
    addi 1 s10 s10
    j GQ6
GQ5:
    li 58 t3
    bne rel:GQ6 t3 t2
    beqz GQ7 s10
    addi -1 s10 s10
GQ6:
    addi 1 s7 s7
    j GQ4
GQ7:
    addi 1 s6 t0
    beq rel:GQ9 t0 s7
    addi 1 s7 t0
    bgeu rel:GQ9 s8 t0
    mv s4 a0
    mv s9 a1
    mv s6 a2
    mv s4 a3
    call gqnode
    mv a0 s10
    call gaddrin
    bnez GQ9 a0
    mv s10 a0
    li 1 t1
    la ct_targ t0
    sd 0 t1 t0
    la ctconst a1
    call ctrun
    la ct_targ t0
    sd 0 zero t0
    beqz GQA a0
    addi 1 s6 s10
    mv s7 s11
    j GQB
GQA:
    addi 1 s7 s10
    mv s8 s11
GQB:
    la gv_end t0
    ld 0 t0 t1
    addi -16 sp sp
    sd 0 t1 sp
    slli 3 s11 t1
    add t1 s9 t1
    sd 0 t1 t0
    slli 3 s10 a0
    add s9 a0 a0
    mv s5 a1
    call gval
    la gv_end t0
    ld 0 sp t1
    sd 0 t1 t0
    addi 16 sp sp
    slli 3 s11 t1
    add t1 s9 t1
    bne rel:GQC t1 a1
    li 1 a1
    leave8
GQC:
    addi 1 s4 a0
    slli 3 s10 a1
    add s9 a1 a1
    sub s10 s11 a2
    mv s4 a3
    call gqnode
    mv a0 s6
    la gv_end t0
    ld 0 t0 s7
    addi -16 sp sp
    sd 0 s6 sp
    addi 8 sp t1
    sd 0 t1 t0
    mv sp a0
    mv s5 a1
    call gval
    la gv_end t0
    sd 0 s7 t0
    addi 16 sp sp
    li 1 a1
    leave8
GQ9:
    li 0 a1
    leave8
", 6) . "      gval:\n", 'gval');

once(\$t, "\n      gval:\n", "\n" . fn('gqnode', "
    # a0 a key (gcond's : node, +1 for its arm), a1 the address of the first
    # of a2 children, a3 the node whose content it takes: a : node holding
    # them, pnode's, the same one in both passes (ctrun keeps its results by
    # node: a new node each pass would run it again, a node on the stack
    # would take another's result)
    enter5
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    la gq_n t0
    ld 0 t0 t1
    la gq_tab t2
    li 0 t3
GN1:
    bgeu rel:GN2 t1 t3
    slli 4 t3 t4
    add t4 t2 t4
    ld 0 t4 t5
    beq rel:GN3 s4 t5
    addi 1 t3 t3
    j GN1
GN3:
    ld 8 t4 a0
    leave5
GN2:
    call pnode
    mv a0 s8
    ld NODE_content s7 t0
    sd NODE_content t0 s8
    lbu NODE_content_len s7 t0
    sb NODE_content_len t0 s8
    sd NODE_children s5 s8
    sb NODE_children_len s6 s8
    la gq_n t0
    ld 0 t0 t1
    li32 1024 t2
    bgeu rel:GN4 t2 t1
    slli 4 t1 t4
    la gq_tab t2
    add t4 t2 t4
    sd 0 s4 t4
    sd 8 s8 t4
    addi 1 t1 t1
    sd 0 t1 t0
GN4:
    mv s8 a0
    leave5
", 6) . "      gval:\n", 'gval');
once(\$t, "  tw_fn:\n    reserve\n      8\n", "  tw_fn:\n    reserve\n      8\n  gq_n:\n    reserve\n      8\n  gq_tab:\n    reserve\n      16384\n", 'tw_fn');
edit(\$t, 'cc/gval', asm(8, "LGB:") . asm(10, "la msg_gfold a1\nli msg_gfold_len a2\nj diename") =>
    asm(8, "LGB:") . asm(10, "mv s5 a0\nmv s7 a1\ncall gcond\nbeqz GCD a1\naddi 8 s4 a1\nj L9") .
    asm(8, "GCD:") . asm(10, "mv s5 a0\ncall gaddrin\nla msg_gfold a1\nli msg_gfold_len a2\nj diename"));
save();

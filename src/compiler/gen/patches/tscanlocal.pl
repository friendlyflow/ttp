# tscanlocal.pl: a mention of the function's own local takes no temporary
# (P3 of the stack-frame round, 2026-12-08). treserve's scan (tscan) keeps
# room for a name cfind finds whose definition's type is in memory (LG: a
# global of a struct type, a function's struct result); in a library's
# code cfind finds the function's own locals before they are declared (a
# program's it does not), so each mention of a struct local, even its
# & address, reserved the struct's size: libgcc's uw_update_context_1 had
# 240 bytes for each &orig_context (2528 bytes of frame, 128 of them
# used), a library function with two getptr (orig & address) calls 176
# each. Now tscan passes over a definition inside the function being
# compiled (wfn_node: from it to its last descendant, the tree's nodes in
# order; tlocal) whose type is larger than 32 bytes, as tscanglob.pl does a
# global's, or neither wide nor complex (va_list, a small struct) and not
# named in a : (tlast, set by tscan for each child: a statement
# expression's value, cvalrec's ({ struct pt t = q; ...; t; }), is copied
# out through a temporary): a complex or wide one keeps its room, which a
# long double's or a complex value's operations take their temporaries from
# in a function that does not name the type (ccomplexq's conj, ~ z of a complex float128
# parameter: "a value of a type in memory ... conj:"). Test:
# progs/cstructarg with progs/cstructargdefs; ccomplexq.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'cc/tscan', "        L11:\n          mv\n            s6\n            a0\n          call\n            kind\n" =>
    "        L11:\n" . asm(10, "
    mv s6 a0
    call tlocal
    bnez L2 a0
") . "          mv\n            s6\n            a0\n          call\n            kind\n");
edit(\$t, 'cc/tscan', "        L32:\n          ld\n            0\n            s6\n            a0\n          call\n            tscan\n" =>
    "        L32:\n" . asm(10, "
    mv s4 a0
    mv s6 a1
    mv s7 a2
    call tlastset
") . "          ld\n            0\n            s6\n            a0\n          call\n            tscan\n");
{
    my ($from, $to) = find(\$t, 'cc/wlist');
    substr($t, $to, 0) = fn('tlocal', "
    # a0 a definition: 1 where it is inside the function being compiled
    # (wfn_node .. its last descendant) and its type is larger than 32
    # bytes, or neither wide nor complex (cx_nodes' cxn_f ... cxn_q) and not
    # a statement expression's value (tlast), else 0
    enter1
    mv a0 s4
    la wfn_node t0
    ld 0 t0 t1
    beqz TL0 t1
    bltu rel:TL0 t1 s4
    mv t1 t2
TL1:
    lbu NODE_children_len t2 t3
    beqz TL2 t3
    ld NODE_children t2 t4
    addi -1 t3 t3
    slli 3 t3 t3
    add t3 t4 t4
    ld 0 t4 t2
    j TL1
TL2:
    bltu rel:TL0 s4 t2
    lbu NODE_children_len s4 t0
    beqz TL0 t0
    ld NODE_children s4 a0
    slli 3 t0 t0
    add t0 a0 a1
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    call typerun
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
    bltz TL0 a0
    mv a0 s4
    call tsize
    li 32 t0
    blt rel:TLS a0 t0
    la tlast t0
    ld 0 t0 t0
    bnez TL0 t0
    mv s4 a0
    call fwidev
    bnez TL0 a0
    mv s4 a0
    call isstruct
    beqz TLS a0
    ld TY_base s4 t1
    la cxn_f t0
    beq rel:TL0 t0 t1
    la cxn_d t0
    beq rel:TL0 t0 t1
    la cxn_l t0
    beq rel:TL0 t0 t1
    la cxn_h t0
    beq rel:TL0 t0 t1
    la cxn_q t0
    beq rel:TL0 t0 t1
TLS:
    li 1 a0
    leave1
TL0:
    li 0 a0
    leave1
", 6) . fn('tlastset', "
    # tscan's child a1 (an item pointer, a2 the end) of the node a0: tlast 1
    # where it is an item of a : (a statement expression's: a local of a
    # record type its value is copied out, into a temporary), else 0
    la tlast t0
    sd 0 zero t0
    lbu NODE_content_len a0 t1
    li 1 t2
    bne rel:TQ9 t2 t1
    ld NODE_content a0 t1
    lbu 0 t1 t1
    li 58 t2
    bne rel:TQ9 t2 t1
    li 1 t1
    sd 0 t1 t0
TQ9:
    ret
", 6);
}
once(\$t, "  opt_on:\n", "  tlast:\n    reserve\n      8\n  opt_on:\n", 'opt_on');
save();

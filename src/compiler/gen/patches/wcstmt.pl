# wcstmt.pl: P-B of the temporary-estimate study (the coordinator,
# 2026-12-12): a wide function's wide temporaries are reserved per
# statement, not summed over the function. wcount gives each operator,
# conversion, declaration and wide literal of a wide function (wgate) 16
# bytes (++ and -- 128), and tsum summed them over every statement of the
# function, although wtstmt.pl's pool lets each statement reuse the room
# of the one before it. treserve took wtstmt.pl's pool (wlist: 32 bytes a
# node, 16 a leaf) only where it was less than that sum, so most wide
# functions kept the sum. Now wlist also works out a second pool (wt_wcm),
# where wscan gives a leaf wcount's bytes (an operator's result, a wide
# literal), or else 16 for its conversion (an int's or a number's into a
# wide operation; a c2ff tree writes its conversions as casts, a hand-
# written one not: progs/cwidesum's h), but none for a name of the
# function's wide list (wwnm: no conversion), and a node 16 (a call's wide
# result or argument, a conversion of its value, a cast, a declaration).
# wgrp's room for a : that is a value, the witnesses (wwgate) and the
# structure (a statement's leading items + its largest body) are as for the
# first. treserve takes the smaller pool, then the pool or the sum as before
# (the pool where it is less). In a wide run a ~ is a witness (wgate with
# wt_run): a conj of a complex double or float takes a wide temporary
# (unary's LCJ), though the type is not wide (fwide), so __conj's `return /
# : / ~ / z` had room only by the 32 bytes wscan gave its return node.
# wtemp still stops loudly (msg_wide) where a statement's wide temporaries
# pass the pool's end, and tmpguard where the others pass theirs.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# ---- the state: wt_wcm after wt_nxt (page 2 is full)
once(\$t, "  wt_nxt:\n    reserve\n      8\n", "  wt_nxt:\n    reserve\n      8\n  wt_wcm:\n    reserve\n      8\n", "wt_nxt");

# ---- wscan: with wt_wcm a node's own bytes are wcount's
edit(\$t, 'cc/wscan', asm(8, "
    mv a0 s4
    mv a1 s5
    li 32 s6
") => asm(8, "
    mv a0 s4
    mv a1 s5
    li 32 s6
    la wt_wcm t0
    ld 0 t0 t0
    beqz WM0 t0
    lbu NODE_children_len s4 t0
    bnez WM2 t0
    mv s4 a0
    call wcount
    mv a0 s6
    bnez W9 s6
    mv s4 a0
    call wwnm
    bnez W9 a0
    li 16 s6
    j W9
WM2:
    li 16 s6
    j W0
WM0:
"));

# ---- treserve: the smaller of the two pools
edit(\$t, 'treserve', asm(8, "
    mv s4 a0
    mv s5 a1
    li 0 a2
    li 1 a3
    call wlist
    sub s8 s6 t0
") => asm(8, "
    mv s4 a0
    mv s5 a1
    li 0 a2
    li 1 a3
    call wlist
    mv a0 s7
    la wt_wcm t0
    li 1 t1
    sd 0 t1 t0
    mv s4 a0
    mv s5 a1
    li 0 a2
    li 1 a3
    call wlist
    la wt_wcm t0
    sd 0 zero t0
    bgeu rel:TB1 a0 s7
    mv s7 a0
TB1:
") . asm(8, "
    li 0 s7
    sub s8 s6 t0
"));

# ---- wgate in a run (wt_run, wwgate's witnesses): a ~ is one. A conj of a
# complex value takes a wide temporary (unary's LCJ), but a complex double
# or float names no wide type (fwide), so __conj's `return / : / ~ / z`
# had no witness and kept room only by the 32 bytes wscan gave its return.
edit(\$t, 'cc/wgate', asm(8, "
L3:
    mv s4 a0
    call wname
") => asm(8, "
L3:
    la wt_run t0
    ld 0 t0 t0
    beqz WV0 t0
    mv s4 a0
    call opof
    li OP_inv t0
    beq rel:L8 t0 a0
WV0:
    mv s4 a0
    call wname
"));

# ---- tscan: a global's mention in a wide function keeps no room (tglob.pl)
# also in treserve's second tsum, which clears lookcache 160 to leave out
# wcount's bytes: there tglob.pl's test took every function for a narrow
# one, and a pool's function kept 16 bytes for each mention of a long
# double global. tw_fn is the function's own gate, from treserve's start.
once(\$t, "  wt_wcm:\n    reserve\n      8\n", "  wt_wcm:\n    reserve\n      8\n  tw_fn:\n    reserve\n      8\n", 'wt_wcm');
edit(\$t, 'cc/tscan', asm(10, "
    la lookcache t0
    ld 160 t0 t0
    bnez L2 t0
") => asm(10, "
    la tw_fn t0
    ld 0 t0 t0
    bnez L2 t0
"));
edit(\$t, 'treserve', asm(8, "
    la wt_stmts t0
    ld 0 t0 s10
") => asm(8, "
    la lookcache t0
    ld 160 t0 t1
    la tw_fn t0
    sd 0 t1 t0
    la wt_stmts t0
    ld 0 t0 s10
"));
save();

# wops.pl: P-C of the temporary-estimate study (the coordinator,
# 2026-12-12): the wide pool counts the wide operations, and a wide
# function always takes it. wcstmt.pl's pool (wt_wcm) gave every node 16
# bytes and treserve took the smaller of the pools and wcount's sum over
# the function; that sum is no bound: wcount counts no conversion, and
# where it was the smaller, wtemp drew on the room of the function's other
# temporaries (kk3 of progs/cwideops: `gx = 1` then `if gx` of a long
# double global stopped with msg_wide once wcstmt.pl left out the global's
# room; arm's `return a / 2` of a long double parameter always did). Now a
# wide function's body takes the pool, the smaller of the two, always.
# And in the second pool a node is 16 bytes only where it has a value:
# a statement node keeps none but a condition's (if, else if, while, for,
# do while: a wide condition's test) and a return's (its value's copy),
# while its items keep theirs; the
# leaves of a path (a node whose head names a variable, not a function or
# a function pointer: its items are field names or indexes) keep none (an
# operator among them keeps wcount's). tmpguard and wtemp still stop
# loudly where temporaries outgrow their room.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# ---- treserve: the pool, not wcount's sum
edit(\$t, 'treserve', asm(8, "
    li 0 s7
    sub s8 s6 t0
    bgeu rel:TR2 t0 a0
    mv a0 s7
") => asm(8, "
    li 0 s7
    mv a0 s7
"));

# ---- wscan: a statement node's and a path's leaves' bytes
my $cf = "ld NODE_content s4 a0\nlbu NODE_content_len s4 a1\nla tscan_quiet t0\nli 1 t1\nsd 0 t1 t0\nmv s4 a2\ncall cfind\nla tscan_quiet t0\nsd 0 zero t0";
edit(\$t, 'cc/wscan', asm(8, "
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
") => asm(8, "
    li 32 s6
    li 0 s11
    la wt_wcm t0
    ld 0 t0 t0
    beqz WM0 t0
    lbu NODE_children_len s4 t0
    bnez WM2 t0
    mv s4 a0
    call wcount
    mv a0 s6
    beqz WBG0 s6
    li 16 t0
    bne rel:W9 t0 s6
    la wt_big t0
    ld 0 t0 t0
    beqz W9 t0
    li 32 s6
    j W9
WBG0:
    li 3 t0
    beq rel:W9 t0 s5
"), asm(8, "
WM2:
    li 16 s6
    j W0
") => asm(8, "
WM2:
    li 16 s6
    mv s4 a0
    call wcount
    bnez W0 a0
    mv s4 a0
    call kwof
    li KW_if t0
    beq rel:W0 t0 a0
    li KW_elseif t0
    beq rel:W0 t0 a0
    li KW_while t0
    beq rel:W0 t0 a0
    li KW_for t0
    beq rel:W0 t0 a0
    li KW_dowhile t0
    beq rel:W0 t0 a0
    li KW_return t0
    beq rel:W0 t0 a0
    mv s4 a0
    li 1 a1
    call wkind
    beqz WP0 a0
    li 0 s6
    j W0
WP0:
    $cf
    beqz W0 a0
    mv a0 s10
    call kind
    li 1 t0
    beq rel:W0 t0 a0
    lbu NODE_children_len s10 t0
    beqz W0 t0
    ld NODE_children s10 a0
    slli 3 t0 t0
    add t0 a0 a1
    call tlskip
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    call typerun
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
    bltz W0 a0
    call isfnptr
    bnez W0 a0
    li 1 s11
    j W0
"), asm(8, "
WS:
    bgeu rel:W9 s9 s8
    ld 0 s8 a0
    li 1 a1
    call wscan
") => asm(8, "
WS:
    bgeu rel:W9 s9 s8
    ld 0 s8 a0
    li 1 a1
    beqz WS1 s11
    lbu NODE_children_len a0 t0
    bnez WS1 t0
    li 3 a1
WS1:
    call wscan
"));
# ---- wt_big: a function with a wide or complex value of more than 16
# bytes or a vector (complex float128's conj takes two temporaries, arm's
# vector of doubles too) gives an operator 32 bytes in the second pool
once(\$t, "  tw_fn:\n    reserve\n      8\n", "  tw_fn:\n    reserve\n      8\n  wt_big:\n    reserve\n      8\n", 'tw_fn');
{
    my ($from, $to) = find(\$t, 'cc/wlist');
    substr($t, $to, 0) = fn('wbig', "
    # a0 a type: wt_big = 1 where a value of it is wide (fwidev) or
    # complex (cx_nodes' cxn_f ... cxn_q) and a vector or larger than 16
    # bytes
    enter1
    mv a0 s4
    call fwidev
    bnez WB2 a0
    mv s4 a0
    call isstruct
    beqz WB9 a0
    ld TY_base s4 t1
    la cxn_f t0
    beq rel:WB2 t0 t1
    la cxn_d t0
    beq rel:WB2 t0 t1
    la cxn_l t0
    beq rel:WB2 t0 t1
    la cxn_h t0
    beq rel:WB2 t0 t1
    la cxn_q t0
    bne rel:WB9 t0 t1
WB2:
    mv s4 a0
    call isvector
    bnez WB1 a0
    mv s4 a0
    call tsize
    li 17 t0
    bltu rel:WB9 t0 a0
WB1:
    li 1 t1
    la wt_big t0
    sd 0 t1 t0
WB9:
    leave1
", 6);
}
edit(\$t, 'cc/wwcol', asm(8, "
    la wt_force t0
    sd 0 zero t0
") => asm(8, "
    la wt_force t0
    sd 0 zero t0
    la wt_big t0
    sd 0 zero t0
"), asm(8, "
    bltz WC1 a0
    call fwidev
") => asm(8, "
    bltz WC1 a0
    mv a0 s5
    call wbig
    mv s5 a0
    call fwidev
"));
edit(\$t, 'cc/wwc', asm(8, "
    mv a0 s6
    li 1 a1
    call wrec
") => asm(8, "
    mv a0 s6
    call wbig
    mv s6 a0
    li 1 a1
    call wrec
"));
save();

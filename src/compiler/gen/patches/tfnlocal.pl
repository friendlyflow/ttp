# tfnlocal.pl: a call through a local function pointer keeps its result's
# room whichever of the function's declarations of that name it reads
# (fault 65 (2), found by tmpguard.pl in compiler-check's abi step, arm:
# "outgrew the room ... main"). tfnroom (abixroom.pl) took a variable's
# type from cfind's definition, one of them; progs/abi's main declares p
# twice (fn1 * pointer, then fn24 * pointer, whose result needs room), and
# cfind's p was the first. Now treserve lists the function's declarations
# whose type is an address of a function whose result needs room
# (tfncol, tfndecl: tfn_tab, 256 of them; more are left out, and the guard
# stops) and tfnroom takes the largest room of a name's entries there too
# (tfnlook), besides cfind's. And a call that is an item of a literal
# (tlit's items, which tscan passes over: `rq: s20' / q 7`, a struct
# declared from a call through q) counts too: tsum and tscan add tfnsum,
# tfnroom of each node of the items and their descendants. And a function's
# own name without children, its address called where it stands (`: / cast
# void / 0 / cb_r_s20 / & address / . / 9`), counts the room of its result
# (FRF; a definition of the function being compiled, from wfn_node to its
# last descendant, is one of its locals, whatever kind says: cstructarg's orig). And tscan adds tfnroom's room as it returns (s8), where it added
# it as it began: its paths for a definition's or a global's size set s5,
# so a call through a function's address whose result is a struct lost it
# (abi's cb_r_s20 on arm, 4 bytes short). tfnroom's room is rounded up
# to the slot, as tscan's sizes are: troom's 8 bytes made treserve's sum
# 8 past a multiple of aarch64's 16-byte slot, so the frame's depth was
# too, and a64call's alignment pad (8) was not popped after a call (its
# slots are 16 bytes): sp stayed 8 off, the pushes before the call were
# read 8 off (abi's f16 on aarch64: a call through p_r_hc jumped to 0).
# treserve rounds its sum up to the slot too, whatever adds to it.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'cc/treserve', asm(8, "enter8\nmv a0 s4\nslli 3 a1 t0\nadd t0 a0 s5") =>
    asm(8, "enter8\nmv a0 s4\nslli 3 a1 t0\nadd t0 a0 s5\nla tfn_n t0\nsd 0 zero t0\nmv a2 a0\ncall tfncol"),
    asm(10, "la ccs t0\nld CC_depth t0 t1\nla wt_next t2") =>
    asm(10, "call slot\nadd a0 s6 s6\naddi -1 s6 s6\nneg a0 a0\nand a0 s6 s6\nla ccs t0\nld CC_depth t0 t1\nla wt_next t2"));
edit(\$t, 'cc/tfnroom',
    asm(8, "enter5\nmv a0 s4\nli 0 s6") => asm(8, "enter5\nmv a0 s4\nli 0 s6\nli 0 s8"),
    asm(10, "li 58 t1\nbeq rel:FR9 t1 t0\nla tscan_quiet t0") =>
        asm(10, "li 58 t1\nbeq rel:FR9 t1 t0\ncall tfnlook\nmv a0 s8\nld NODE_content s4 a0\nlbu NODE_content_len s4 a1\nla tscan_quiet t0"),
    asm(10, "call kind\nli 2 t0\nbne rel:FR9 t0 a0\nlbu NODE_children_len s5 t0") =>
        asm(10, "call kind\nli 2 t0\nbne rel:FRF t0 a0\nlbu NODE_children_len s5 t0"),
    "        FR9:\n" . asm(10, "mv s6 a0\nleave5") =>
        "        FRF:\n" . asm(10, "
    li 1 t0
    bne rel:FR9 t0 a0
    lbu NODE_children_len s4 t0
    bnez FR9 t0
    la wfn_node t0
    ld 0 t0 t1
    beqz FRG t1
    bltu rel:FRG t1 s5
    mv t1 t2
FRL:
    lbu NODE_children_len t2 t3
    beqz FRE t3
    ld NODE_children t2 t4
    addi -1 t3 t3
    slli 3 t3 t3
    add t3 t4 t4
    ld 0 t4 t2
    j FRL
FRE:
    bltu rel:FRG s5 t2
    j FR9
FRG:
    call abion
    beqz FR9 t0
    lbu NODE_children_len s5 t0
    beqz FR9 t0
    ld NODE_children s5 a0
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
    bltz FR9 a0
    mv a0 s7
    li 0 a1
    call abiresclass
    li 2 t0
    blt rel:FR9 t0 a0
    mv s7 a0
    call tsize
    addi 7 a0 a0
    andi -8 a0 a0
    mv a0 s6
") .
        "        FR9:\n" . asm(10, "bgeu rel:FRM s8 s6\nmv s8 s6") . "        FRM:\n" . asm(10, "call slot\nadd a0 s6 s6\naddi -1 s6 s6\nneg a0 a0\nand a0 s6 s6\nmv s6 a0\nleave5"));
{
    my ($from, $to) = find(\$t, 'cc/tfnroom');
    substr($t, $from, 0) = fn('tfncol', "
    # a0 a node: tfndecl of each of its descendants
    enter5
    mv a0 s4
    lbu NODE_children_len s4 s5
    ld NODE_children s4 s6
TC1:
    beqz TC9 s5
    ld 0 s6 a0
    call tfndecl
    ld 0 s6 a0
    call tfncol
    addi 8 s6 s6
    addi -1 s5 s5
    j TC1
TC9:
    leave5
", 6) . fn('tfndecl', "
    # a0 a node: a declaration whose type is an address of a function whose
    # result needs room (troom) goes in tfn_tab with that room
    enter3
    mv a0 s4
    lbu NODE_content_len s4 t0
    li 2 t1
    bltu rel:TD9 t1 t0
    ld NODE_content s4 t1
    add t0 t1 t1
    lbu -1 t1 t1
    li 58 t2
    bne rel:TD9 t2 t1
    lbu NODE_children_len s4 t0
    beqz TD9 t0
    ld NODE_children s4 a0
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
    bltz TD9 a0
    mv a0 s5
    call isfnptr
    beqz TD9 a0
    mv s5 a0
    call troom
    beqz TD9 a0
    la tfn_n t0
    ld 0 t0 t1
    li 256 t2
    bgeu rel:TD9 t2 t1
    slli 4 t1 t3
    la tfn_tab t4
    add t3 t4 t4
    sd 0 s4 t4
    sd 8 a0 t4
    addi 1 t1 t1
    sd 0 t1 t0
TD9:
    leave3
", 6) . fn('tfnlook', "
    # a0 a1 a name: the largest room of tfn_tab's declarations of it, or 0
    la tfn_n t0
    ld 0 t0 t0
    la tfn_tab t1
    li 0 t2
LK1:
    beqz LK9 t0
    ld 0 t1 t3
    lbu NODE_content_len t3 t4
    addi -1 t4 t4
    bne rel:LK8 t4 a1
    ld NODE_content t3 t3
    li 0 t5
LK2:
    beq rel:LK3 t5 a1
    add t5 t3 t6
    lbu 0 t6 t6
    add t5 a0 a2
    lbu 0 a2 a2
    bne rel:LK8 a2 t6
    addi 1 t5 t5
    j LK2
LK3:
    ld 8 t1 t6
    bgeu rel:LK8 t6 t2
    mv t6 t2
LK8:
    addi 16 t1 t1
    addi -1 t0 t0
    j LK1
LK9:
    mv t2 a0
    ret
", 6);
}
edit(\$t, 'cc/tscan', asm(8, "call tfnroom\nadd a0 s5 s5") => asm(8, "call tfnroom\nmv a0 s8"),
    "        L9:\n" . asm(10, "mv s5 a0\nleave5") => "        L9:\n" . asm(10, "add s8 s5 s5\nmv s5 a0\nleave5"));
edit(\$t, 'cc/tsum', asm(10, "call tlit\nadd a0 s6 s6\nmv a1 s4\nj L1") =>
    asm(10, "call tlit\nadd a0 s6 s6\naddi -16 sp sp\nsd 0 a1 sp\nmv s4 a0\ncall tfnsum\nadd a0 s6 s6\nld 0 sp a1\naddi 16 sp sp\nmv a1 s4\nj L1"));
edit(\$t, 'cc/tscan', asm(10, "call tlit\nadd a0 s5 s5\nmv a1 s6\nj L3") =>
    asm(10, "call tlit\nadd a0 s5 s5\naddi -16 sp sp\nsd 0 a1 sp\nmv s6 a0\ncall tfnsum\nadd a0 s5 s5\nld 0 sp a1\naddi 16 sp sp\nmv a1 s6\nj L3"));
{
    my ($from, $to) = find(\$t, 'cc/tfnroom');
    substr($t, $from, 0) = fn('tfnsum', "
    # a0 .. a1 nodes: tfnroom of each and of its descendants, summed
    enter5
    mv a0 s4
    mv a1 s5
    li 0 s6
FS1:
    bgeu rel:FS9 s5 s4
    ld 0 s4 a0
    call tfnroom
    add a0 s6 s6
    ld 0 s4 t0
    lbu NODE_children_len t0 t1
    ld NODE_children t0 a0
    slli 3 t1 t1
    add t1 a0 a1
    call tfnsum
    add a0 s6 s6
    addi 8 s4 s4
    j FS1
FS9:
    mv s6 a0
    leave5
", 6);
}
once(\$t, "  opt_on:\n", "  tfn_n:\n    reserve\n      8\n  tfn_tab:\n    reserve\n      4096\n  opt_on:\n", 'opt_on');
save();

# arrindex.pl: after a step of a path whose value is an array, the next leaf
# is its index, not a field (the master's fault 41, progs3's xz on every
# target): with optimal opts[8] a field of struct encoder and optimal a
# struct of the fields state and pos_prev, coder / opts / pos_prev / state
# (C's coder->opts[pos_prev].state, pos_prev a local) took pos_prev for the
# element's field, as after a pointer to a struct (p / f is p->f): the
# array had decayed to the address of its element (rvalue) before the
# next step looked. index notes in idxarr that the step it takes next
# follows an array, and then a leaf that names a local is that index; a
# leaf that names no local stays the element's field, C's arr->f, the
# first element's (glibc's). Test: progs/carrindex (4 targets).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'cc/index',
    "        call\n          open\n        mv\n          a0\n          s5\n        mv\n          a1\n          s6\n        L1:\n" =>
    "        call\n          open\n        mv\n          a0\n          s5\n        mv\n          a1\n          s6\n" . asm(8, "
    la idxarr t0
    sd 0 zero t0
") . "        L1:\n",
    "          call\n            isstruct\n          beqz\n            L2\n            a0\n          call\n            peek\n" =>
    "          call\n            isstruct\n          beqz\n            L2\n            a0\n" . asm(10, "
    call arrlocal
    bnez L2 a0
") . "          call\n            peek\n",
    "        L4:\n          call\n            more\n          beqz\n            L9\n            a0\n          call\n            rvalue\n" =>
    "        L4:\n          call\n            more\n          beqz\n            L9\n            a0\n" . asm(10, "
    call getty
    call isarray
    la idxarr t0
    sd 0 a0 t0
") . "          call\n            rvalue\n");
{
    my ($from, $to) = find(\$t, 'cc/stmts');
    substr($t, $to, 0) = fn('arrlocal', "
    # 1 where the step index takes next follows an array (idxarr) and its leaf names a local: that index
    enter1
    la idxarr t0
    ld 0 t0 t0
    beqz A8 t0
    call peek
    beqz A8 a0
    lbu NODE_children_len a0 t0
    bnez A8 t0
    ld NODE_content a0 t1
    lbu NODE_content_len a0 a1
    mv t1 a0
    call vfind
    beqz A8 a0
    li 1 a0
    j A9
A8:
    li 0 a0
A9:
    leave1
", 6);
}
once(\$t, "  tdefonly:\n    reserve\n      8\n", "  tdefonly:\n    reserve\n      8\n  idxarr:\n    reserve\n      8\n", 'tdefonly');
save();

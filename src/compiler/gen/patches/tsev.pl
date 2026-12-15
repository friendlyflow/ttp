# tsev.pl: F-4 (2026-12-14, found by tests4: glibc's structval-check,
# imaxdiv returning ldiv_t, which csema copies out through a statement
# expression: m: / imaxdiv_t / : / (__rc_2: / ldiv_t / imaxdiv ...) /
# (__rc_3: / imaxdiv_t / : / (cast / imaxdiv_t / * pointer) / __rc_2 / &
# address / * pointer) / __rc_3). vgroup copies a statement expression's
# value, one of its own locals of a type in memory, out before its room
# goes, into a temporary (wtempn's; wtemp's 16 for a wide value up to 16
# bytes), but tscan kept no room for it: tlocal keeps a local's room where
# it is named last in a : (tlast), and cfind finds no local declared in
# the : itself, so the mention kept nothing and wtempn stopped the compile
# ("a value of a type in memory ... in a function that does not name the
# type", riscv64, x86_64, arm; any target where nothing else left room).
# Since f701314 at least; a local of the function named last in a : was
# right. Now tsev gives a : whose last item names a declaration among its
# own items the room vgroup takes for it, and tscan adds it. In a function
# of the wide pool wtempn takes the pool's room (wlist) as before.
# Test progs/cstexpr (4 targets).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
{
    my ($from, $to) = find(\$t, 'cc/tscan');
    substr($t, $from, 0) = fn('tsev', "
    # a0 a node: where it is a : whose last item is a name that one of its
    # items declares (a statement expression's value), the room vgroup
    # takes to copy it out (wtemp's 16 for a wide value up to 16 bytes,
    # wtempn's for one in memory, rounded to 16), else 0
    enter5
    mv a0 s4
    li 0 s8
    lbu NODE_content_len s4 t0
    li 1 t1
    bne rel:TE9 t1 t0
    ld NODE_content s4 t0
    lbu 0 t0 t0
    li 58 t1
    bne rel:TE9 t1 t0
    lbu NODE_children_len s4 s5
    li 2 t0
    bltu rel:TE9 t0 s5
    ld NODE_children s4 s4
    addi -1 s5 s5
    slli 3 s5 t1
    add t1 s4 t1
    ld 0 t1 s6
    lbu NODE_children_len s6 t0
    bnez TE9 t0
    lbu NODE_content_len s6 s7
    beqz TE9 s7
TE1:
    beqz TE9 s5
    ld 0 s4 t0
    lbu NODE_content_len t0 t1
    addi 1 s7 t2
    bne rel:TE2 t2 t1
    ld NODE_content t0 t3
    add s7 t3 t4
    lbu 0 t4 t4
    li 58 t2
    bne rel:TE2 t2 t4
    ld NODE_content s6 t5
    li 0 t6
TE3:
    bgeu rel:TE4 s7 t6
    add t6 t3 t1
    lbu 0 t1 t1
    add t6 t5 t2
    lbu 0 t2 t2
    bne rel:TE2 t2 t1
    addi 1 t6 t6
    j TE3
TE2:
    addi 8 s4 s4
    addi -1 s5 s5
    j TE1
TE4:
    lbu NODE_children_len t0 t1
    beqz TE9 t1
    ld NODE_children t0 a0
    slli 3 t1 t1
    add t1 a0 a1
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
    bltz TE9 a0
    mv a0 s6
    call fwide
    beqz TE5 a0
    mv s6 a0
    call tsize
    li 16 t0
    bltu rel:TE5 a0 t0
    li 16 s8
TE5:
    mv s6 a0
    call inmem
    beqz TE9 a0
    mv s6 a0
    call tsize
    addi 15 a0 a0
    andi -16 a0 a0
    add a0 s8 s8
TE9:
    mv s8 a0
    leave5
", 6);
}
edit(\$t, 'cc/tscan', asm(8, "mv s4 a0\ncall tfnroom\nmv a0 s8") =>
    asm(8, "mv s4 a0\ncall tfnroom\nmv a0 s8\nmv s4 a0\ncall tsev\nadd a0 s8 s8"));
save();

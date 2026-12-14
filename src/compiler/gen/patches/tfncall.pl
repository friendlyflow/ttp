# tfncall.pl: P-D of the temporary-estimate study (the coordinator,
# 2026-12-12): a function pointer's mention keeps room for a call's
# result only where it is called. tfnroom gave each mention of a name of a
# function pointer type (a variable, a field path to one: FR3), and of the
# function's own function pointer declarations (tfnlook), troom's room,
# abiroomp's for the call through the address; but a leaf naming a
# function pointer is its value (stored, compared, passed: glibc's
# __libc_atexit tables, _IO_jump_t's), and only a node with items after the
# pointer calls it (index's L20 and W1, where abiroomp takes the room). Now
# a leaf's mention keeps no tfnlook room, and FR3 keeps troom's room only
# where the node has an item past the path to the pointer. A function's
# own name (FRF) and a cast to a function pointer type are as before.
# tmpguard still stops loudly where the temporaries outgrow the room.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'cc/tfnroom', asm(10, "
    call tfnlook
    mv a0 s8
") => asm(10, "
    call tfnlook
    mv a0 s8
    lbu NODE_children_len s4 t0
    bnez TC1 t0
    li 0 s8
") . asm(8, "TC1:"), asm(10, "
    mv s5 a0
    call isfnptr
    beqz FR4 a0
") => asm(10, "
    mv s5 a0
    call isfnptr
    beqz FR4 a0
    lbu NODE_children_len s4 t0
    bgeu rel:FR9 t0 s7
"));
save();

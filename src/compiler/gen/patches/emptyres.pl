# emptyres.pl: a struct of no bytes is returned in nothing on x86_64,
# aarch64 and arm too (as riscv64's rvresclass had it, and gcc does): a
# call's result of an empty struct (C's struct e {}, y = id (x)) stopped the
# compile without -O ("a value of a type in memory ... does not name the
# type"): x64resclass, a64resclass and arm's abiresclass gave it the class
# of a record in registers (3, no words), so x64res, a64res and abires took
# a 16-byte temporary (wtemp) for it that tscan had counted as its size, 0.
# Now the class is 0, as a scalar's of nothing: the result handlers leave a
# record of class 0 alone. Test: progs/cemptyres.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'x64resclass', asm(10, "
    bne rel:L9 t0 t1
    ld TY_base s4 t1
") => asm(10, "
    bne rel:L9 t0 t1
    mv s4 a0
    call tsize
    li 0 a1
    beqz L9 a0
    ld TY_base s4 t1
"));
edit(\$t, 'a64resclass', asm(8, "
LS:
    mv s4 a0
    call tsize
") => asm(8, "
LS:
    mv s4 a0
    call tsize
    li 0 a1
    beqz L9 a0
"));
edit(\$t, 'abiresclass', asm(8, "
L3:
    mv s4 a0
    call tsize
") => asm(8, "
L3:
    mv s4 a0
    call tsize
    beqz L9 a0
"));
save();

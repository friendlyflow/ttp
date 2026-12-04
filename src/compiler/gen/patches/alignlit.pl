# alignlit.pl: the literal of a record with its own align (fault 47,
# tests4's alignlit.c: struct s { long a; } __attribute__ ((aligned (16)));
# x = (struct s) { 7 }, which csema writes s: struct align 16 a: long and
# x = : s 7, stopped "ttpc: cannot compile: " with no name). litinit counts
# a struct's members by its children past struct and gives each its item
# through member, the n-th field (fields, which passes over align); the
# record's own align (align.pl) was taken for a member, one too many:
# member found no field of that number and stopped on no node (bad of 0:
# the message's name empty). Now litinit passes over a child that is the
# record's align (alval), counting those in s11, so the n-th field and the
# n-th child after them agree; and member names the record when it has no
# such field (cannot compile: s).
# Test: progs/calignlit.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'cc/litinit', asm(10, "
    li 0 s6
") . asm(8, "
N3:
    bgeu rel:N9 s7 s6
    mv s4 a0
") => asm(10, "
    li 0 s6
    li 0 s11
") . asm(8, "
N3:
    add s11 s6 t0
    bgeu rel:N9 s7 t0
    ld NODE_children s8 t0
    add s11 s6 t1
    addi 1 t1 t1
    slli 3 t1 t1
    add t1 t0 a0
    addi 8 a0 a1
    call alval
    beqz NC a0
    addi 1 s11 s11
    j N3
NC:
    mv s4 a0
"), asm(10, "
    ld NODE_children s8 t0
    addi 1 s6 t1
") => asm(10, "
    ld NODE_children s8 t0
    add s11 s6 t1
    addi 1 t1 t1
"));
edit(\$t, 'cc/member', asm(10, "
    li 0 a0
    call bad
") => asm(10, "
    ld TY_base s4 a0
    call bad
"));
save();

# sizeofvar.pl: F-20, sizeof / x of a local (or parameter) whose type is a
# scalar, long x; sizeof x, made ttpc stop on a segfault. primary's sizeof
# of a name finds the variable (vfind) and asks whether its type is an
# address of one element (a parameter that was an array: C's sizeof of the
# pointer, VAR_sz) by reading the type's kind, a record's field: a scalar
# type is a small number, no record (tbase's TY_REC bound), so it read
# low memory. A scalar type goes on to L56 now, its size (tsize), as a
# record that is no such address did.
# Test: progs/csizeofvar.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'cc/primary', asm(10, "
    ld VAR_type a0 t0
    ld TY_kind t0 t1
") => asm(10, "
    ld VAR_type a0 t0
    lui TY_REC t2
    bltu rel:L56 t2 t0
    ld TY_kind t0 t1
"));
save();

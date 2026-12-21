# gcastarith.pl: F-17, a global whose value is a cast and arithmetic,
# gc / long / : / cast / long / Green / + / 1 (C++'s (long) Green + 1, an
# enum's constant cast), made ttpc read a type at -1 and stop on a
# segfault. gval takes X + n and X - n of a cast X as an address: n
# elements of the cast's pointer type past X (elemsize); a cast to a scalar
# type has no element (tbase -1, tsize of it read memory at -1). Such a
# cast is no address: it goes to L12 now, the constant through compile
# time (ctconst), as the cast alone and a cast after the operator did.
# Test: progs/cgcastarith.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'cc/gval', asm(10, "
    call typerun
    bltz L12 a0
    call elemsize
    j L25
") => asm(10, "
    call typerun
    bltz L12 a0
    lui TY_REC t0
    bltu rel:L12 t0 a0
    call elemsize
    j L25
"));
save();

# wgateszof.pl: alignof and sizeof name a type, no value: they make no
# function wide (found measuring the stack frames against gcc's for
# tests4's minimal-stack nptl tests). wgate decides whether a function has
# values in temporaries (long double, float128, a vector); it walked the
# whole tree, the operands of alignof and sizeof too, so a function that
# only names long double there (glibc's malloc.c: MALLOC_ALIGNMENT is
# _Alignof (long double)) was wide, and wcount gave each of its operators
# and casts 16 bytes of temporary: __libc_calloc had 1768 bytes of frame,
# __libc_malloc 800, systrim 1408. Now wgate passes alignof and sizeof
# over (88, 48 and 96 bytes). Test: progs/cszofwide (4 targets, -O).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'cc/wgate',
    "        li\n          KW_vector\n          t0\n        beq\n          rel\n            L8\n          t0\n          a0\n" =>
    "        li\n          KW_vector\n          t0\n        beq\n          rel\n            L8\n          t0\n          a0\n" . asm(8, "
    li KW_sizeof t0
    beq rel:LY t0 a0
    li KW_alignof t0
    beq rel:LY t0 a0
"));
save();

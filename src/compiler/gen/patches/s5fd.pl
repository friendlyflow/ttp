# s5fd.pl: -O, on riscv64 a field's offsets summed only while the sum fits
# one addi (lane S5), after optidxn.pl, optrf.pl and optck.pl; run on ttpc.ff.
#
#   p->a.b, a field of a field, was li d into X and cc_addx, then li e into
#   X and cc_addx: stage C (optidx.pl's states 44..46) made the two V + d
#   with d the sum, while it stays inside -2^20..2^20 (x86_64's reach). On
#   riscv64 a sum past -2048..2047 of two offsets that each fit stopped the
#   build: "ttpc: out of range: addi" (curl's libtests with -O: a field at
#   1688 + 468 of struct Curl_easy). State 46 with a cc_addx now takes e
#   on riscv64 only where d + e fits; else what is held goes out as it is
#   (V + d, li e into X) and the cc_addx after it as it was.
#
# The decisions depend only on the primitives' names, li's values and the
# target, the same in both passes. Not inside compile time. Without -O
# every byte is as before; with -O every program that ttpc built before
# is built as before (the sums it changes stopped the build).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
exit if $tf =~ m{macros/};

edit(\$t, 'optc', asm(10, "
    add t1 t2 t2
    li 1 t3
    slli 20 t3 t3
    bge rel:OXF t3 t2
    sub t3 zero t4
    blt rel:OXF t4 t2
    sd 0 t2 t0
    li 45 s10
"), asm(10, "
    add t1 t2 t2
    li 1 t3
    slli 20 t3 t3
    bge rel:OXF t3 t2
    sub t3 zero t4
    blt rel:OXF t4 t2
    la targ_abi t3
    ld 0 t3 t3
    li 4 t4
    bne rel:OXR t4 t3
    li 2047 t4
    blt rel:OXF t2 t4
    li -2048 t4
    blt rel:OXF t4 t2
") . asm(8, "
    OXR:
    sd 0 t2 t0
    li 45 s10
"), "          44 li d into X, 45 and cc_addx (V + d), 46 and li e into X: a field's load at V + d in one load, else V + d in one add (optidx.pl)\n",
    "          44 li d into X, 45 and cc_addx (V + d), 46 and li e into X: a field's load at V + d in one load, else V + d in one add (optidx.pl); on riscv64 46 only while d + e fits -2048..2047 (s5fd.pl)\n");
save();

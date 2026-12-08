# dotidx.pl: a path after a . starts with no step behind it (fault 58,
# tests4's tst-signal1, tst-signal2, tst-cancel16, tst-flock2 on x86_64).
# glibc's __pthread_barrierattr_setpshared is : / (cast / pthread_barrierattr
# / * pointer) / attr / . / pshared = pshared, its parameter named as the
# field. index cleared idxarr (arrindex.pl, fault 41) where it opens a
# variable's path, but its . branch (L30) went on to the first step with
# idxarr as the last path compiled left it: after one that ended in an array
# step (h / a / 1) the leaf pshared, a local, was taken for an index, attr +
# pshared * 4, and the struct element written from it; the program read
# address 1. Alone the function was right: what was compiled before it
# decided. Now the . branch clears idxarr too. Test: progs/cdotidx (4
# targets, -O).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'cc/index',
    "          call\n            open\n          mv\n            a0\n            s5\n          mv\n            a1\n            s6\n        L32:\n" =>
    "          call\n            open\n          mv\n            a0\n            s5\n          mv\n            a1\n            s6\n" . asm(10, "
    la idxarr t0
    sd 0 zero t0
") . "        L32:\n");
save();

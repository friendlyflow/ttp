# charlit.pl: & address of a : holding a cast to char or u8 is a temporary
# too (fault 57: tests4's tst-cleanup5, xread (pipefds[0], &(char){0}, 1),
# which csema writes xread / pipefds 0 / (: / (cast / char) / 0) /
# & address / 1). tlit1, the test for a typed literal that & address takes
# into a temporary (words.pl), left out the one type code of char and u8:
# char is u8 on riscv64, aarch64 and arm, so there the : went on to addr as
# a path, its leaf value evaluated at compile time as a call of the shared
# page's :, and ttpc stopped with "wrong number of arguments: :"; x86_64's
# char (i8) took the temporary. u8 failed on every target. Now a cast to
# any scalar word but void is one. Test: progs/ccharlit (4 targets, -O).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'cc/tlit1',
    "        beqz\n          T0\n          a0\n        li\n          17\n          t0\n        beq\n          rel\n            T0\n          t0\n          a0\n        T1:\n" =>
    "        beqz\n          T0\n          a0\n        T1:\n");
save();

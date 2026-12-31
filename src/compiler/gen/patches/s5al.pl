# s5al.pl: the node room starts on a 64-byte line (lane S5, the user's choice of
# 2026-12-30), after libfold.pl, before s5lib.pl, s5nc.pl, s5lf.pl and s5tls.pl (which align their own tables).
#
#   nodes (the trees' room, 64 bytes a node) followed file_end with only align 8, so its address mod 64 moved with ttpc's code
#   size (16 at e7ac0c7a, 8 with s5lib + s5nc + s5lf). At 8 a node's content_len and content lie in two lines, and the walks
#   over the nodes (find_in, is_bits, reg_in) miss about twice as often as at 0: on glibc's stdlib for --target x86_64 (-j1)
#   find_in 118.9 misses per 1000 of its instructions at 8, 62.6 at 0. Now nodes (and ptrs, 512 MiB after it) takes align 64
#   (its layer has no room for more: idxtab and lookcache stay as they are). Only ttpc's own bss moves: every byte of the
#   output is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

once(\$t, "  bss\n  align\n    8\n  align\n    8\n  nodes:\n", "  bss\n  align\n    8\n  align\n    64\n  nodes:\n", 'nodes');
save();

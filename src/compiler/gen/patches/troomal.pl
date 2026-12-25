# troomal.pl: F-27 on arm, a call through a function pointer whose result
# is a struct in memory aligned to 8 (a u64 or a double in it) kept 4
# bytes too few for its temporary: troom (tfnroom's room for such a call)
# added the alignment's pad beyond 8 bytes only (resal - 8), as if the
# temporaries' next place were 8-aligned; abiroomp aligns it up to the
# result's alignment, and on arm, whose slot is 4, the place may be 4 past
# a multiple of 8 (tmpguard: "the temporaries of a function outgrew the
# room treserve kept for them"). Now the pad is resal less the smaller of
# the slot and 8: 4 on arm for an 8-aligned result, as before on the
# targets whose slot is 8 or more. Test: progs/cfnvar on arm.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'cc/troom',
    asm(10, "call resal\nli 8 t0\nblt rel:LA1 a0 t0\nmv s5 a0\nleave2") . asm(8, "LA1:\nadd s5 a0 a0\naddi -8 a0 a0\nleave2") =>
    asm(10, "call resal\nmv a0 s4\ncall slot\nli 8 t0\nbge rel:LA2 t0 a0\nmv a0 t0") . asm(8, "LA2:\nblt rel:LA1 s4 t0\nmv s5 a0\nleave2\nLA1:\nadd s5 s4 a0\nsub t0 a0 a0\nleave2"));
save();

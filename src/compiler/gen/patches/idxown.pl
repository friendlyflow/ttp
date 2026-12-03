# idxown.pl: the index of nodes whose names are looked up (idx_state, the
# owners of find_label's index) holds 1048576 of them, and past 256 probes
# an owner is walked as one of few names (fault 44's second part, progs4's
# tmp/manytypes: 70000 struct types ran past 600 s without a word, 60000
# took the time glibc's pages take). idx_state kept each owner (a node
# of 32 children or more, or a layer last, and each struct whose fields
# are looked up) in a hash of 65536 slots (idxown) and probed for a free
# one without end: the 65537th owner never came back. Now the slots are
# their own room (idx_own2, 2^20 of 32 bytes, memory only) and a full run
# of probes gives state 2 (walked: clfind's lfind) in a slot of its own
# (idx_full) that nothing reads. Test: ctime's cmanytypes (gen/mkmanytypes.pl).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my ($from, $to) = find(\$t, 'idx_state');
substr($t, $from, $to - $from) = "    idx_state:\n" . asm(6, "
    srli 3 a0 t0
    li32 1048575 t1
    and t1 t0 t0
    li 0 t5
B1:
    slli 5 t0 t2
    la idx_own2 t3
    add t3 t2 t2
    ld 0 t2 t4
    beqz B8 t4
    beq rel:B9 t4 a0
    addi 1 t0 t0
    li32 1048575 t1
    and t1 t0 t0
    addi 1 t5 t5
    li 256 t1
    bltu rel:B1 t1 t5
    la idx_full a1
    li 2 a0
    ret
B8:
    sd 0 a0 t2
    sd 8 zero t2
    mv t2 a1
    li 0 a0
    ret
B9:
    mv t2 a1
    ld 8 t2 a0
    ret
");
once(\$t, "  tdefonly:\n    reserve\n      8\n", "  tdefonly:\n    reserve\n      8\n  idx_own2:\n    reserve\n      33554432\n  idx_full:\n    reserve\n      32\n", 'tdefonly');
save();

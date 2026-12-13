# tpool.pl: P-A' of the temporary-estimate study (the coordinator,
# 2026-12-12): in a function whose wide temporaries come from the pool
# (wt_on), a mention of a name whose value is wide keeps no temporary room
# outside it. tscan gave each mention of a call whose result is in memory
# (kind 1: the function's name) and of a long double or other wide local
# (tlocal keeps a wide one) its size, for wtemp, which takes a wide value's
# temporaries from that room where there is no pool (CC_tnext up to
# lookcache 168). With the pool, wtemp takes them from it alone, so
# treserve's second tsum, the room beside the pool, now leaves out a
# local's mention when its type is wide (fwidev: tw_pool); a call's (kind
# 1: tw_kind) keeps its room, which cc/call takes for a result in memory
# whatever its type (__negtf2's fromd: tmpguard stopped it), and a complex
# value keeps its room. tmpguard still stops
# loudly where the temporaries outgrow the room, wtemp where the pool ends.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
once(\$t, "  tw_fn:\n    reserve\n      8\n", "  tw_fn:\n    reserve\n      8\n  tw_pool:\n    reserve\n      8\n  tw_kind:\n    reserve\n      8\n", 'tw_fn');
edit(\$t, 'cc/tscan', "        LG:\n          mv\n            s6\n            a0\n" => "        LG:\n" . asm(10, "
    mv s6 a0
    call kind
    la tw_kind t0
    sd 0 a0 t0
") . "          mv\n            s6\n            a0\n");
edit(\$t, 'cc/tscan', asm(8, "
    mv a0 s6
    call inmem
    beqz L2 a0
") => asm(8, "
    mv a0 s6
    call inmem
    beqz L2 a0
    la tw_pool t0
    ld 0 t0 t0
    beqz TP1 t0
    la tw_kind t0
    ld 0 t0 t0
    li 1 t1
    beq rel:TP1 t1 t0
    mv s6 a0
    call fwidev
    bnez L2 a0
TP1:
"));
edit(\$t, 'treserve', asm(8, "
    sd 160 zero t0
    mv s4 a0
    mv s5 a1
    call tsum
    mv a0 s8
") => asm(8, "
    sd 160 zero t0
    la tw_pool t0
    li 1 t1
    sd 0 t1 t0
    mv s4 a0
    mv s5 a1
    call tsum
    mv a0 s8
    la tw_pool t0
    sd 0 zero t0
"));
save();

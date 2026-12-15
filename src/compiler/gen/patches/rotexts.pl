# rotexts.pl: F-5b, a global's texts (char *p = "x", gval's gtexts) are
# read-only, as a function's are since segments.pl. A global placed where
# it stands had them right after it, in its run of data (RW). A global of
# a round of datasep's data (dataplace) now has them in the round's pool:
# rppool takes them (rp_vars: the count, rp_base, the texts' nodes), and
# after the round rpend starts code (segto) and emits them there, from
# rp_at's address for the round: where the first pass put them, which the
# second checks. gval's text is at rp_base (and the global's own offset),
# as a section's is at sec_tbase (secpool). A section's texts, compile
# time's and those of a global placed where it stands are where they were.
# Test progs/crodata (its gtext). Run on ttpc.ff after segments.pl.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# rppool and rpend, in the cc group beside segto
{
    my ($from, $to) = find(\$t, 'cc/segto');
    my $msg = "ttpc: the texts of a round of globals are not where the first pass put them\\n";
    my $len = length("ttpc: the texts of a round of globals are not where the first pass put them\n");
    substr($t, $to, 0) = "      rppool:\n        comment\n          the texts of the global being placed (gbase's) in a round of the data, for after the round (rp_vars: 0 the count, 8 rp_base, the texts' nodes from 16), and rp_base after them (gen/patches/rotexts.pl)\n"
        . asm(8, "
    enter3
    call gbase
    mv a0 s4
    la rp_vars s5
    li 0 s6
Q1:
    ld 24 s4 t0
    bgeu rel:Q8 t0 s6
    ld 0 s5 t1
    li32 65536 t2
    bgeu rel:Q7 t2 t1
    slli 3 s6 t2
    la gtexts t3
    add t2 t3 t2
    ld 0 t2 t2
    slli 3 t1 t3
    add t3 s5 t3
    sd 16 t2 t3
    addi 1 t1 t1
    sd 0 t1 s5
    addi 1 s6 s6
    j Q1
Q8:
    ld 16 s4 t0
    ld 8 s5 t2
    add t0 t2 t2
    sd 8 t2 s5
    leave3
Q7:
    li 0 a0
    call bad
")
        . "      rpend:\n        comment\n          the end of a round of the data: its texts (rppool's), if any, as code (segto), from where the first pass put them (rp_at, per round), read-only (gen/patches/rotexts.pl)\n"
        . asm(8, "
    enter3
    la rp_vars s4
    ld 0 s4 t0
    beqz R9 t0
    li 1 a0
    call segto
    la data_state t0
    ld 16 t0 t1
    slli 3 t1 t1
    la rp_at t2
    add t1 t2 s5
    la cur_pc t0
    ld 0 t0 t0
    la pass t1
    ld 0 t1 t1
    li 1 t2
    bne rel:R1 t2 t1
    sd 0 t0 s5
    j R2
R1:
    ld 0 s5 t1
    bne rel:R8 t1 t0
R2:
    li 0 s6
R3:
    ld 0 s4 t0
    bgeu rel:R4 t0 s6
    slli 3 s6 t1
    add t1 s4 t1
    ld 16 t1 t1
    ld NODE_content t1 a0
    lbu NODE_content_len t1 a1
    call emit_raw
    la zero_byte a0
    li 1 a1
    call emit_raw
    addi 1 s6 s6
    j R3
R4:
    sd 0 zero s4
R9:
    leave3
R8:
    la RM a1
    li $len a2
    j die
") . "        RM:\n          ascii\n            $msg\n          align\n            4\n";
}

# dataplace: a round starts its pool empty, at rp_at's address; ends with rpend
edit(\$t, 'cc/dataplace', asm(10, "
    li 2 a0
    call segto
    call dbgdata0
") => asm(10, "
    li 2 a0
    call segto
    la data_state t0
    ld 16 t0 t1
    slli 3 t1 t1
    la rp_at t2
    add t1 t2 t2
    ld 0 t2 t2
    la rp_vars t0
    sd 0 zero t0
    sd 8 t2 t0
    call dbgdata0
"), asm(10, "
    call dbgdata1
    sd 0 zero s4
") => asm(10, "
    call dbgdata1
    call rpend
    sd 0 zero s4
"));

# gval: a text of a global of a round is at rp_base
edit(\$t, 'cc/gval', "          GT1:\n" . asm(12, "
    ld 0 s6 a0
    ld 8 s6 t0
    add t0 a0 a0
") => "          GT1:\n" . asm(12, "
    la ccs t0
    ld CC_jit t0 t0
    bnez GT3 t0
    la data_state t0
    ld 0 t0 t0
    beqz GT3 t0
    la rp_vars t0
    ld 8 t0 a0
    j GT2
GT3:
    ld 0 s6 a0
    ld 8 s6 t0
    add t0 a0 a0
"));

# global: the texts of a global of a round go to its pool
edit(\$t, 'cc/global', "          GS9:\n" => "          GS9:\n" . asm(10, "
    la ccs t0
    ld CC_jit t0 t0
    bnez L6 t0
    la data_state t0
    ld 0 t0 t0
    beqz L6 t0
    call rppool
    j L7
"));

# rp_vars: a count, rp_base, 65536 texts; rp_at: the pool's address per round (255 at most)
once(\$t, "  wt_big:\n", "  rp_vars:\n    reserve\n      524304\n  rp_at:\n    reserve\n      2048\n  wt_big:\n", 'wt_big');
save();

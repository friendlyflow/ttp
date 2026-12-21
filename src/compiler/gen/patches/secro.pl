# secro.pl: a section's texts are read-only too (secpool after rotexts.pl):
# a global of a section (char *p = "x" with C's section attribute) kept its
# texts right after the section's __stop_, in the section's run of data
# (RW). Now secplace, after the stop label, starts a run of code (segto)
# for the section's texts, where they stay read-only; the next section, or
# whatever follows, starts its own run as before. sec_tat records the
# texts' address per section in the first pass, which the second checks
# and gives sec_tbase (the first pass takes the stop label's address, as
# before: only the texts' contents depend on it). Nothing changes in
# compile time's JIT (no runs) or for a section without texts. Test
# progs/csecro.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
my $msg = "ttpc: the texts of a section are not where the first pass put them\\n";
my $len = length("ttpc: the texts of a section are not where the first pass put them\n");

# the texts' base: the first pass's address of them, else the stop label's
edit(\$t, 'cc/secplace', asm(10, "
    addi 96 s6 a0
    call label_addr
    la sec_tbase t0
    sd 0 a0 t0
") => asm(10, "
    addi 96 s6 a0
    call label_addr
    la sec_tat t1
    addi -1 s5 t2
    slli 3 t2 t2
    add t2 t1 t1
    ld 0 t1 t1
    beqz SB1 t1
    mv t1 a0
SB1:
    la sec_tbase t0
    sd 0 a0 t0
"), asm(8, "
P3:
    addi 96 s6 a0
    call ccg
    li 0 s9
") => asm(8, "
P3:
    addi 96 s6 a0
    call ccg
    la sec_texts t0
    ld 0 t0 t0
    beqz Z0 t0
    la ccs t0
    ld CC_jit t0 t0
    bnez Z0 t0
    li 1 a0
    call segto
    la sec_tat t2
    addi -1 s5 t1
    slli 3 t1 t1
    add t1 t2 t2
    la cur_pc t0
    ld 0 t0 t0
    la pass t1
    ld 0 t1 t1
    li 1 t3
    bne rel:ZR1 t3 t1
    sd 0 t0 t2
    j Z0
ZR1:
    ld 0 t2 t1
    bne rel:ZR8 t1 t0
Z0:
    li 0 s9
"), asm(8, "
P9:
    mv s7 a0
    leave8
") => asm(8, "
P9:
    mv s7 a0
    leave8
ZR8:
    la ZM a1
    li $len a2
    j die
") . "        ZM:\n          ascii\n            $msg\n          align\n            4\n");

# sec_tat: the texts' address per section (16 at most)
once(\$t, "  rp_vars:\n", "  sec_tat:\n    reserve\n      128\n  rp_vars:\n", 'rp_vars');
save();

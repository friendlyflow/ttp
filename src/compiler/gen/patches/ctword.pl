# ctword.pl (F-40): a global's item worked out while compiling (ctrun under ct_targ) takes the target's word for the
# types ttpc gives by their codes, not by their names: the suffixes L and UL, size_t (sizeof, alignof) and ptrdiff_t
# (a pointer difference). They were the host's: on an arm host for an 8-byte target one word, so ULONG_MAX
# (L 9223372036854775807 * UL 2 + UL 1) was 0x00000000ffffffff (glibc's __strtol_ul_max_tab and rem_tab) and
# - sizeof x zero-extended (cgsizeof); on a 64-bit host for arm eight bytes, so UL 0xffffffff + UL 1 was 2^32 and
# - sizeof x 0xfffffffffffffff8. ctcode maps long's code (8) and u64's (24) as ctlong maps long: under ct_targ, an
# arm host and an 8-byte target give the pair (72, 88), a 64-bit host and a 4-byte target int's and u32's (4, 20).
# LL and ULL take i64's and u64's codes while compiling, as their names do (a pair on an arm host). sizeof's value is
# a pair's two words there (cc_lip, as numlit's), a pointer difference is converted (fcvt). Outside compile time
# nothing changes. Test: cctwide (4 hosts, 4 targets: the same bytes as gcc's).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

{
    my ($from) = find(\$t, 'tyname');
    substr($t, $from, 0) = fn('ctcode', "
    la ccs t0
    ld CC_jit t0 t0
    beqz C9 t0
    la ct_targ t0
    ld 0 t0 t0
    beqz C9 t0
    la targ_word t0
    ld 0 t0 t0
    addi -8 t0 t0
    bnez C4 t0
    li host_name_len t0
    addi -3 t0 t0
    bnez C9 t0
    li 64 t0
    or t0 a0 a0
    ret
C4:
    li host_name_len t0
    addi -3 t0 t0
    beqz C9 t0
    addi -4 a0 a0
C9:
    ret
", 6) . fn('ctfix', "
    enter2
    mv a0 s4
    call ctcode
    mv a0 s5
    beq rel:F9 s5 s4
    mv s4 a0
    mv s5 a1
    call fcvt
    mv s5 a0
    call setty
F9:
    leave2
", 6) . fn('ctsize', "
    enter2
    mv a0 s4
    li TY_U64 a0
    call ctcode
    mv a0 s5
    andi 64 s5 t0
    beqz Z1 t0
    la cc_lip a0
    li 2 a1
    slli 32 s4 a2
    srli 32 a2 a2
    srli 32 s4 a3
    li 0 a5
    call prim
    j Z2
Z1:
    mv s4 a0
    li R_a0 a1
    call li
Z2:
    mv s5 a0
    call setty
    leave2
", 6);
}

# sufty: while compiling, L and UL by ctcode, LL and ULL a pair on an arm host
edit(\$t, 'sufty', asm(8, "
li 4 t0
beq rel:S4 t0 a0
") => asm(8, "
la ccs t0
ld CC_jit t0 t0
beqz SN t0
li 4 t0
beq rel:S4 t0 a0
li 5 t0
bne rel:SJ1 t0 a0
li 8 a0
j ctcode
SJ1:
li 6 t0
bne rel:SJ2 t0 a0
li 24 a0
j ctcode
SJ2:
li 7 t0
li 8 t1
beq rel:SJ3 t0 a0
li 24 t1
SJ3:
li host_name_len t0
addi -3 t0 t0
bnez SJ4 t0
li 64 t0
or t0 t1 t1
SJ4:
mv t1 a0
ret
SN:
li 4 t0
beq rel:S4 t0 a0
"));

# sizeof and alignof: their value by ctsize; a VLA's sizeof and a pointer difference converted by ctfix
edit(\$t, 'primary', asm(8, "
L51:
li R_a0 a1
call li
li TY_U64 a0
call setty
j L9
") => asm(8, "
L51:
call ctsize
j L9
"), asm(10, "
call vaddr
call rvalue
li TY_U64 a0
call setty
j L9
") => asm(10, "
call vaddr
call rvalue
li TY_U64 a0
call setty
li TY_U64 a0
call ctfix
j L9
"));
edit(\$t, 'binop', asm(8, "
L3:
mv s5 a0
call elemsize
li R_t1 a1
call li
la cc_ptrdiff a0
call seq
li TY_LONG s5
j L8
") => asm(8, "
L3:
mv s5 a0
call elemsize
li R_t1 a1
call li
la cc_ptrdiff a0
call seq
li TY_LONG a0
call setty
li TY_LONG a0
call ctfix
leave5
"));
save();

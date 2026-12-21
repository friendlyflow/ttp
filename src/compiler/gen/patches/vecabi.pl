# vecabi.pl: GNU C's vectors (vector_size) passed and returned as gcc does
# by default (no -mavx: progs/abi's vector cases). x86_64: a vector of more
# than 16 bytes is of the class MEMORY, as a struct of its size: on the
# stack, aligned to its alignment when over 16, 32 or 64 (gcc since 4.6, a struct of
# that alignment too), a result by the caller's address (rdi); it took one
# xmm register, losing the bytes past 16 (glibc's elf/tst-avx).
# aarch64 (AAPCS64's short vectors): a vector of 16 or 8 bytes in a v
# register (a long double's class: 5, the result's 8), on the stack in a
# slot of its size; it went as a struct, in x registers. arm (AAPCS's
# containerized vectors): a vector of 8 or 16 bytes as a homogeneous
# aggregate of 1 or 2 doubles, a 16-byte one in a q register (abivfp's
# start a multiple of 4 s registers: abi_vq), its result in d0 / q0; it went
# as a struct, in core registers. riscv64's (general registers, by the
# address of a copy past 16 bytes) were gcc's already.
# Every target: the temporary of a call's result in memory (call, its room
# in tscan) is aligned to its type's alignment, at most the frame's (16, arm
# 8; resal): gcc's code stores such a result with movaps (x86_64's 32-byte
# vector), the temporary was aligned to the slot only.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# x64resclass: a vector of more than 16 bytes is in memory (6), as a struct's
edit(\$t, 'x64resclass', asm(8, "
LV:
    li 8 a0
    li 0 a1
    leave1
") => asm(8, "
LV:
    mv s4 a0
    call tsize
    li 16 t0
    blt rel:LVM a0 t0
    li 8 a0
    li 0 a1
    leave1
LVM:
    li 6 a0
    li 0 a1
    leave1
"));
# x64class: such a vector on the stack (LS), as a struct of its size
edit(\$t, 'x64class', asm(10, "
    li TY_VECTOR t0
    beq rel:LQ t0 t1
") => asm(10, "
    li TY_VECTOR t0
    beq rel:LVX t0 t1
"));
edit(\$t, 'x64class', asm(8, "
LQ:
") => asm(8, "
LVX:
    mv s5 a0
    call tsize
    li 16 t0
    blt rel:LS a0 t0
LQ:
"));
# (LS: the slot of an alignment over 16 rounded up to it, 32 or 64: gcc's
# __m512 in memory beside an __m256 is at 64, not 32)
edit(\$t, 'x64class', asm(10, "
    addi 15 t0 t0
    andi -16 t0 t0
") . asm(8, "LS1:") => asm(10, "
    addi 15 t0 t0
    andi -16 t0 t0
    li 32 t1
    blt rel:LS1 t1 a0
    addi -1 a0 t1
    add t1 t0 t0
    neg a0 t1
    and t1 t0 t0
") . asm(8, "LS1:"));
# vecsz: a0 a type -> a0 its size if a vector, else 0
once(\$t, "      talign:\n", fn('vecsz', "
    lui TY_REC t0
    bltu rel:L0 t0 a0
    ld TY_kind a0 t1
    li TY_VECTOR t0
    bne rel:L0 t0 t1
    j tsize
L0:
    li 0 a0
    ret
", 6) . "      talign:\n", 'vecsz');
edit(\$t, 'a64class', asm(8, "
    bnez LP a0
    lui TY_REC t0
") => asm(8, "
    bnez LP a0
    mv s5 a0
    call vecsz
    li 5 s6
    li 16 t0
    beq rel:LF t0 a0
    li 8 t0
    beq rel:LF t0 a0
    lui TY_REC t0
"));
edit(\$t, 'a64class', asm(10, "
    bne rel:LF1 t1 s6
    li 16 a2
") => asm(10, "
    bne rel:LF1 t1 s6
    mv s5 a0
    call vecsz
    li 16 a2
    li 8 t1
    bne rel:LF1 t1 a0
    li 8 a2
"));
edit(\$t, 'a64resclass', asm(8, "
    mv a0 s4
    lui TY_REC t0
") => asm(8, "
    mv a0 s4
    call vecsz
    li 16 t0
    beq rel:LVQ t0 a0
    li 8 t0
    beq rel:LVQ t0 a0
    mv s4 a0
    lui TY_REC t0
"));
edit(\$t, 'a64resclass', asm(8, "
LS:
") => asm(8, "
LVQ:
    li 8 a0
    li 1 a1
    leave3
LS:
"));
# arm: a vector as a homogeneous aggregate of doubles (LU), the 16-byte one q-aligned
edit(\$t, 'abiclass', asm(10, "
    li 1 s11
    bnez LT s7
") => asm(10, "
    li 1 s11
    bnez LT s7
    mv s5 a0
    call vecsz
    li 1 s10
    li 2 s9
    li 8 t0
    beq rel:LU t0 a0
    li 2 s10
    li 16 t0
    beq rel:LVQ t0 a0
"));
edit(\$t, 'abiclass', asm(8, "
LU:
") => asm(8, "
LVQ:
    la abi_vq t0
    li 2 t1
    sd 0 t1 t0
    mv s4 a0
    mv s10 a1
    mv s9 a2
    call abivfp
    la abi_vq t0
    sd 0 zero t0
    bltz LV a0
    mv s10 a1
    li 2 a2
    leave8
LU:
"));
edit(\$t, 'abiresclass', asm(10, "
    bnez L3 s5
") => asm(10, "
    bnez L3 s5
    mv s4 a0
    call vecsz
    li 1 a1
    li 8 t0
    beq rel:LVR t0 a0
    li 2 a1
    li 16 t0
    beq rel:LVR t0 a0
"));
edit(\$t, 'abiresclass', asm(8, "
L3:
") => asm(8, "
LVR:
    li 5 a0
    leave3
L3:
"));
# arm (AAPCS C.?: a CPRC on the stack leaves the core registers as they
# are): an argument that the VFP registers had no room for (LV) went on the
# stack and took the core registers too (NCRN 4), so an int after it (gcc:
# r0) was read from the stack; now L4V places it without the core
# registers' count (an hfa as a vector)
edit(\$t, 'abiclass', asm(8, "
LV:
    mul s10 s9 s6
    li 1 t0
    sub t0 s9 s9
    j L4
") => asm(8, "
LV:
    mul s10 s9 s6
    li 1 t0
    sub t0 s9 s9
    j L4V
L4V:
    ld 8 s4 t0
    beqz L3 s9
    addi 7 t0 t0
    andi -8 t0 t0
    j L3
"));
# abivfp: its start steps by the unit and abi_vq (2: a q register of doubles)
edit(\$t, 'abivfp', asm(8, "
    mul a2 a1 t0
") => asm(8, "
    la abi_vq t6
    ld 0 t6 t6
    add a2 t6 t6
    mul a2 a1 t0
"));
edit(\$t, 'abivfp', asm(10, "
    add a2 t3 t3
    j L1
") => asm(10, "
    add t6 t3 t3
    j L1
"));
once(\$t, "  eh_stk:\n", "  abi_vq:\n    reserve\n      8\n  eh_stk:\n", 'abi_vq');
# x86_64, until a function says it is compiled for AVX: a direct call of an
# asm function with a vector of more than 16 bytes stops (x64vasm at
# x64call's start, over abi_types): ttpc passes it in memory, as gcc without
# -mavx, but the C may be compiled with -mavx and the asm take it in ymm
my $vmsg = "ttpc: a vector of more than 16 bytes goes in memory (gcc's ABI without -mavx), an asm function may want it in a ymm register: no direct call of ";
{ my $esc = $vmsg; $esc =~ s/ $/\\x20/;
once(\$t, "      talign:\n", fn('x64vasm', "
    enter3
    mv a0 s4
    beqz L9 a0
    call defkw
    li KW_asm t0
    bne rel:L9 t0 a0
    la pair_args t0
    ld 0 t0 s5
    li 0 s6
L1:
    bge rel:L9 s5 s6
    la abi_types t0
    slli 3 s6 t1
    add t1 t0 t0
    ld 0 t0 a0
    call vecsz
    addi 1 s6 s6
    li 16 t0
    bge rel:L1 a0 t0
    mv s4 a0
    la VM a1
    li " . length($vmsg) . " a2
    ld NODE_content a0 a3
    lbu NODE_content_len a0 a4
    add a4 a3 t0
    lbu -1 t0 t0
    addi -58 t0 t0
    seqz t0 t0
    sub t0 a4 a4
    j die_name
L9:
    leave3
", 6) . "        VM:\n          ascii\n            $esc\n          align\n            4\n      talign:\n", 'x64vasm'); }
edit(\$t, 'x64call', asm(8, "
    sd 56 a5 sp
") => asm(8, "
    sd 56 a5 sp
    mv s5 a0
    call x64vasm
"));
# resal: a0 a type -> a0 the alignment of its temporary: its own, at most the frame's (16; 8 where the slot is 4), at least the slot
once(\$t, "      talign:\n", fn('resal', "
    enter2
    call talign
    mv a0 s4
    call slot
    mv a0 s5
    li 16 t0
    li 4 t1
    bne rel:L1 t1 s5
    li 8 t0
L1:
    mv s4 a0
    blt rel:L2 t0 s4
    mv t0 a0
L2:
    blt rel:L3 s5 a0
    leave2
L3:
    mv s5 a0
    leave2
", 6) . "      talign:\n", 'resal');
# call: the temporary's end rounded up to resal's alignment (FP is aligned to the frame's)
edit(\$t, 'call', asm(10, "
    neg a0 a0
    and a0 s8 s8
    la ccs t0
    ld CC_tnext t0 t1
    add s8 t1 t1
    sd CC_tnext t1 t0
") => asm(10, "
    neg a0 a0
    and a0 s8 s8
    mv s6 a0
    call resal
    la ccs t0
    ld CC_tnext t0 t1
    add s8 t1 t1
    addi -1 a0 t2
    add t2 t1 t1
    neg a0 t2
    and t2 t1 t1
    sd CC_tnext t1 t0
"));
# tscan: the room of such a result grows by its alignment past the slot
edit(\$t, 'tscan', asm(8, "
    neg a0 a0
    and a0 s5 s5
") . asm(8, "L2:") => asm(8, "
    neg a0 a0
    and a0 s5 s5
    mv s6 a0
    call resal
    add a0 s5 s5
    call slot
    sub a0 s5 s5
") . asm(8, "L2:"));
# abiroomp (a call through an address) the same, troom (its room) by the alignment past 8
edit(\$t, 'abiroomp', asm(10, "
    andi -8 a0 a0
    la ccs t0
    ld CC_tnext t0 t1
    add a0 t1 t1
    sd CC_tnext t1 t0
") => asm(10, "
    andi -8 a0 a0
    mv a0 s5
    mv s4 a0
    call resal
    la ccs t0
    ld CC_tnext t0 t1
    add s5 t1 t1
    addi -1 a0 t2
    add t2 t1 t1
    neg a0 t2
    and t2 t1 t1
    sd CC_tnext t1 t0
"));
edit(\$t, 'troom', asm(10, "
    andi -8 a0 a0
    leave2
") => asm(10, "
    andi -8 a0 a0
    mv a0 s5
    mv s4 a0
    call resal
    li 8 t0
    blt rel:LA1 a0 t0
    mv s5 a0
    leave2
") . asm(8, "
LA1:
    add s5 a0 a0
    addi -8 a0 a0
    leave2
"));
save();

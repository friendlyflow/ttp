# tlsmaxal.pl: the TLS image is aligned to its largest thread local
# (fault 46, tests4's tlsalign.c: struct big { char a; char b
# __attribute__ ((aligned (512))); }; static __thread struct big s; &s.b
# was not a multiple of 512, in main nor in a thread). tlsplace aligned the
# image to 64 and the frames said 64 everywhere: PT_TLS's p_align (glibc
# aligns each thread's block to it) and, on aarch64 and arm (TLS variant I
# with a TCB), the image's place after the thread pointer, the TCB rounded
# up to it (cc_addtls's tp + 64, tprel's + 64). Now tlsmax finds A, 64 or
# the largest alignment (gdalign) of the thread locals tlsplace lays out
# (those put off and the library's it reaches after the image's place),
# and tlsplace aligns to A and puts two labels A - 64 bytes apart before
# the image: zeros, max (4096, A) of them (+ 64 where A is more than 64, so
# that the image stays at a multiple of A), __tls_al0, A - 64 zeros,
# __tls_al1, __tls_start. The frames make A of them (tls_align, the
# header's p_align; aarch64's and arm's tprel adds it); tlsalign (x86_64,
# variant II: the image ends at the thread pointer) aligns __tls_end to A;
# on aarch64 and arm (targ_abi 2 and 1) tlsaddr adds A - 64 to a thread
# local's offset (cc_addtls adds tp + 64), and a C _start of the program's
# own points tp at __tls_al0 - 64 (tpinit, cc_settls), A below the image.
# With A 64 the bytes are as before. Test: progs/ctlsalign.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# tlsplace: align A, the zeros, __tls_al0, A - 64 zeros, __tls_al1
edit(\$t, 'tlsplace', asm(10, "
    li 64 a2
    li 0 a5
    call prim
    la irel_words a0
    addi 12 a0 a0
    li 1 a1
    li32 4096 a2
    li 0 a5
    call prim
") => asm(10, "
    call tlsmax
    mv a0 s5
    la irel_words a0
    addi 6 a0 a0
    li 1 a1
    mv s5 a2
    li 0 a5
    call prim
    li32 4096 a2
    bgeu rel:G1 s5 a2
    mv s5 a2
") . asm(8, "
G1:
    li 64 t0
    bgeu rel:G2 s5 t0
    addi 64 a2 a2
G2:
    la irel_words a0
    addi 12 a0 a0
    li 1 a1
    li 0 a5
    call prim
    la tls_names a0
    addi 20 a0 a0
    li 9 a1
    call libfind
    beqz T9 a0
    la irelnone a1
    call place
    addi -64 s5 a2
    beqz G3 a2
    la irel_words a0
    addi 12 a0 a0
    li 1 a1
    li 0 a5
    call prim
G3:
    la tls_names a0
    addi 29 a0 a0
    li 9 a1
    call libfind
    beqz T9 a0
    la irelnone a1
    call place
"));
# tlsalign (variant II): __tls_end at a multiple of A
edit(\$t, 'tlsalign', asm(8, "
    li 64 a2
") => asm(8, "
    la tls_d a2
    ld 0 a2 a2
    addi 64 a2 a2
"));
# tlsaddr: on aarch64 and arm, the offset from tp + 64 is A - 64 more
edit(\$t, 'tlsaddr', asm(8, "
    sub a0 s5 a2
") => asm(8, "
    sub a0 s5 a2
    la targ_abi t0
    ld 0 t0 t0
    li 3 t1
    bgeu rel:TD t1 t0
    la tls_d t0
    ld 0 t0 t0
    add t0 a2 a2
TD:
"));
# tpinit: on aarch64 and arm, tp is A below the image: __tls_al0 - 64
edit(\$t, 'tpinit', asm(8, "
    call gaddr
") => asm(8, "
    mv a0 s5
    la targ_abi t0
    ld 0 t0 t0
    li 3 t1
    bgeu rel:PA t1 t0
    la tls_names a0
    addi 20 a0 a0
    li 9 a1
    call libfind
    beqz P8 a0
    mv a0 s5
PA:
    mv s5 a0
    call gaddr
"));
{
    my ($from, $to) = find(\$t, 'tlsplace');
    substr($t, $to, 0) = fn('tlsmax', "
    # A (A - 64 in tls_d): 64, or the largest alignment of a thread local tlsplace lays out, those put off and the library's after the image's place
    enter5
    li 64 s5
    la tls_vars s4
    ld 0 s4 s6
    li 0 s7
M1:
    bgeu rel:M3 s6 s7
    slli 3 s7 t1
    add t1 s4 t1
    ld 16 t1 a0
    call gdalign
    bgeu rel:M2 a0 s5
    mv a0 s5
M2:
    addi 1 s7 s7
    j M1
M3:
    call libbase
    mv a0 s6
    li32 32768 t1
    add t1 s4 t1
    ld 0 t1 s7
M4:
    ld 0 s6 t0
    bgeu rel:M6 t0 s7
    slli 3 s7 t1
    add t1 s6 t1
    ld 32 t1 s8
    mv s8 a0
    call istls
    beqz M5 a0
    mv s8 a0
    call gdalign
    bgeu rel:M5 a0 s5
    mv a0 s5
M5:
    addi 1 s7 s7
    j M4
M6:
    addi -64 s5 t1
    la tls_d t0
    sd 0 t1 t0
    mv s5 a0
    leave5
", 6);
}
once(\$t, "  tls_names:\n    ascii\n      __tls_start__tls_end\n", "  tls_names:\n    ascii\n      __tls_start__tls_end__tls_al0__tls_al1\n", 'tls_names');
once(\$t, "  tdefonly:\n    reserve\n      8\n", "  tdefonly:\n    reserve\n      8\n  tls_d:\n    reserve\n      8\n", 'tdefonly');
save();

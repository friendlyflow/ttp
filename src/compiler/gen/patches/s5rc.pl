# s5rc.pl: find_reg's and find_fn's caches by offsets, two ways a set (lane S5, the master's fix of 2027-01-01),
# after s5tls.pl.
#
#   find_reg kept its answers direct mapped in 16384 slots of lookcache (a name of 32 bytes or less) and 32768 of
#   rgcache (a longer one); find_fn in 16384 slots of lookcache + 4194496 and, in front, FH's 65536 (a name in buf).
#   Each slot came from a hash of the name and the scope range scope_range gives (FH: the name's address), absolute
#   addresses in the symbols' room and buf. Every change of ttpc's size or bss moved them, and other (name, scope) pairs
#   fell on one slot, each missing at every lookup and scanning the scope and then syms..common_end: on rg x86_64,
#   3eb72ccf against 08b3ef31 (syms 0x27b0 higher) took 1,572 G instructions more in reg_in and is_bits, with the code
#   unchanged; the same source with syms moved back 5,194 G, 08b3ef31 with them moved up 7,835 G.
#   Now the range is hashed and kept as offsets from syms, a name in buf as its offset from buf, and each table is sets
#   of two slots in the same memory (lookcache's two: 8192 sets of 128 bytes; rgcache 16384; FH 32768): a hit in
#   either way answers, a new answer goes into way 0 and way 0's old one into way 1. Every answer is the scan's, so every
#   byte of the output is as before.
#   Measured (rg x86_64, perf record instructions:u): 5,083 G; with another multiplier 5,093, with 1 and with 64 unused
#   symbols before the shared page's 5,056 and 5,027 (is_bits + reg_in + find_in + streq 1,683 to 1,694 G); was 6,777.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my $cmp = sub { my ($o, $miss) = @_; my $s = '';
  $s .= "    ld " . ($o + 8 * $_) . " s6 t0\n    ld " . (8 * $_) . " s9 t1\n    bne rel:$miss t0 t1\n" for 0 .. 3;
  $s . "    ld " . ($o + 32) . " s6 t0\n    bne rel:$miss t0 s7\n    ld " . ($o + 40) . " s6 t0\n    bne rel:$miss t0 s8\n"
     . "    ld " . ($o + 48) . " s6 t0\n    bne rel:$miss t0 t2\n    ld " . ($o + 56) . " s6 a0\n    leave8\n" };
my $xcmp = sub { my ($o, $miss) = @_;
  "    ld " . ($o) . " s9 t0\n    bne rel:$miss t0 s7\n    ld " . ($o + 8) . " s9 t0\n    bne rel:$miss t0 s10\n"
  . "    ld " . ($o + 16) . " s9 t0\n    bne rel:$miss t0 s11\n    la lookcache t1\n    addi 104 t1 t1\n    ld 0 t1 t2\n"
  . "    ld " . ($o + 24) . " s9 t0\n    bne rel:$miss t0 t2\n    mv s4 a0\n    mv s5 a1\n    ld " . ($o + 32) . " s9 a2\n    mv s5 a3\n"
  . "    call streq\n    beqz $miss a0\n    ld " . ($o + 40) . " s9 a0\n    leave8\n" };
my $mv = sub { my ($b) = @_; join '', map { "    ld " . (8 * $_) . " $b t0\n    sd " . (64 + 8 * $_) . " t0 $b\n" } 0 .. 7 };
my $mix = sub { my ($src) = @_; "    $src t1\n    xor t1 t0 t0\n    srli 31 t0 t1\n    xor t1 t0 t0\n    mul t3 t0 t0\n" };
my $body = "
    enter8
    mv a0 s4
    mv a1 s5
    call scope_range
    mv a2 s10
    mv a3 s11
    la syms t1
    sub t1 a2 t0
    slli 8 t0 t0
    or s5 t0 s7
    sub t1 a3 s8
    li 0 s6
    li 32 t0
    bltu rel:LX s5 t0
    la lookcache s9
    addi 72 s9 s9
    sd 0 zero s9
    sd 8 zero s9
    sd 16 zero s9
    sd 24 zero s9
    li 0 t1
K1:
    beq rel:K2 t1 s5
    add t1 s4 t2
    lbu 0 t2 t2
    add t1 s9 t3
    sb 0 t2 t3
    addi 1 t1 t1
    j K1
K2:
    li32 73244475 t3
    ld 0 s9 t0
    srli 31 t0 t1
    xor t1 t0 t0
    mul t3 t0 t0
" . $mix->('ld 8 s9') . $mix->('ld 16 s9') . $mix->('ld 24 s9') . $mix->('mv s7') . $mix->('mv s8') . "
    srli 29 t0 t1
    xor t1 t0 t0
    li32 8191 t1
    and t1 t0 t0
    slli 7 t0 t0
    la lookcache t1
    li32 5243072 t2
    add t2 t1 t1
    add t1 t0 s6
    la lookcache t1
    addi 104 t1 t1
    ld 0 t1 t2
" . $cmp->(0, 'W1') . "W1:\n" . $cmp->(64, 'M1') . "
M1:
    mv s4 a0
    mv s5 a1
    mv s10 a2
    mv s11 a3
    call reg_in
    bgez M2 a0
    mv s4 a0
    mv s5 a1
    la syms a2
    la common_end a3
    ld 0 a3 a3
    call reg_in
M2:
    beqz M3 s6
" . $mv->('s6') . "
    ld 0 s9 t0
    sd 0 t0 s6
    ld 8 s9 t0
    sd 8 t0 s6
    ld 16 s9 t0
    sd 16 t0 s6
    ld 24 s9 t0
    sd 24 t0 s6
    sd 32 s7 s6
    sd 40 s8 s6
    la lookcache t1
    addi 104 t1 t1
    ld 0 t1 t2
    sd 48 t2 s6
    sd 56 a0 s6
M3:
    leave8
LX:
    li32 2166136261 t2
    li 0 t3
LH:
    bgeu rel:LH2 s5 t3
    add s4 t3 t4
    lbu 0 t4 t4
    xor t4 t2 t2
    li32 16777619 t5
    mul t5 t2 t2
    addi 1 t3 t3
    j LH
LH2:
    slli 32 t2 t2
    srli 32 t2 t2
    slli 16 t2 s7
    or s5 s7 s7
    la syms t1
    sub t1 s10 t0
    srli 4 t0 t0
    xor t0 t2 t0
    li32 16383 t1
    and t1 t0 t0
    slli 7 t0 t0
    la rgcache t1
    add t1 t0 s9
" . $xcmp->(0, 'X1') . "X1:\n" . $xcmp->(64, 'LXM') . "
LXM:
    mv s4 a0
    mv s5 a1
    mv s10 a2
    mv s11 a3
    call reg_in
    bgez LXS a0
    mv s4 a0
    mv s5 a1
    la syms a2
    la common_end a3
    ld 0 a3 a3
    call reg_in
LXS:
" . $mv->('s9') . "
    sd 0 s7 s9
    sd 8 s10 s9
    sd 16 s11 s9
    la lookcache t1
    addi 104 t1 t1
    ld 0 t1 t2
    sd 24 t2 s9
    sd 32 s4 s9
    sd 40 a0 s9
    leave8
";
my ($from, $to) = find(\$t, 'find_reg');
substr($t, $from, $to - $from) = "  find_reg:\n    comment\n      find_reg's caches by offsets from syms, two ways a set (s5rc.pl)\n" . asm(4, $body);

# find_fn: the same for its cache of lookcache + 4194496 (by the scope as offsets from syms, 8192 sets of two) and its
# front FH (a name in buf: by its offset from buf, 32768 sets of two at lookcache + 17891608)
my $ffn = <<'ASM';
    enter8
    mv a0 s4
    mv a1 s5
    call scope_range
    mv a2 s10
    mv a3 s11
    la syms t1
    sub t1 a2 t0
    slli 8 t0 t0
    or s5 t0 s7
    sub t1 a3 s8
    la lib_asm t0
    ld 0 t0 t0
    xor t0 s8 s8
    li 0 s6
    call FP
    bnez FQ t6
    li 32 t0
    bltu rel:M1 s5 t0
    la lookcache s9
    addi 40 s9 s9
    sd 0 zero s9
    sd 8 zero s9
    sd 16 zero s9
    sd 24 zero s9
    li 0 t1
K1:
    beq rel:K2 t1 s5
    add t1 s4 t2
    lbu 0 t2 t2
    add t1 s9 t3
    sb 0 t2 t3
    addi 1 t1 t1
    j K1
K2:
    li32 73244475 t3
    ld 0 s9 t0
    srli 31 t0 t1
    xor t1 t0 t0
    mul t3 t0 t0
    ld 8 s9 t1
    xor t1 t0 t0
    srli 31 t0 t1
    xor t1 t0 t0
    mul t3 t0 t0
    ld 16 s9 t1
    xor t1 t0 t0
    srli 31 t0 t1
    xor t1 t0 t0
    mul t3 t0 t0
    ld 24 s9 t1
    xor t1 t0 t0
    srli 31 t0 t1
    xor t1 t0 t0
    mul t3 t0 t0
    mv s7 t1
    xor t1 t0 t0
    srli 31 t0 t1
    xor t1 t0 t0
    mul t3 t0 t0
    mv s8 t1
    xor t1 t0 t0
    srli 31 t0 t1
    xor t1 t0 t0
    mul t3 t0 t0
    srli 29 t0 t1
    xor t1 t0 t0
    li32 8191 t1
    and t1 t0 t0
    slli 7 t0 t0
    la lookcache t1
    li32 4194496 t2
    add t2 t1 t1
    add t1 t0 s6
    ld 0 s6 t0
    ld 0 s9 t1
    bne rel:W1 t0 t1
    ld 8 s6 t0
    ld 8 s9 t1
    bne rel:W1 t0 t1
    ld 16 s6 t0
    ld 16 s9 t1
    bne rel:W1 t0 t1
    ld 24 s6 t0
    ld 24 s9 t1
    bne rel:W1 t0 t1
    ld 32 s6 t0
    bne rel:W1 t0 s7
    ld 40 s6 t0
    bne rel:W1 t0 s8
    la lookcache t1
    addi 104 t1 t1
    ld 0 t1 t2
    ld 48 s6 t0
    bne rel:W1 t0 t2
    ld 56 s6 a0
    j VF1
W1:
    ld 64 s6 t0
    ld 0 s9 t1
    bne rel:M1 t0 t1
    ld 72 s6 t0
    ld 8 s9 t1
    bne rel:M1 t0 t1
    ld 80 s6 t0
    ld 16 s9 t1
    bne rel:M1 t0 t1
    ld 88 s6 t0
    ld 24 s9 t1
    bne rel:M1 t0 t1
    ld 96 s6 t0
    bne rel:M1 t0 s7
    ld 104 s6 t0
    bne rel:M1 t0 s8
    la lookcache t1
    addi 104 t1 t1
    ld 0 t1 t2
    ld 112 s6 t0
    bne rel:M1 t0 t2
    ld 120 s6 a0
    j VF1
M1:
    call asmlib
    bnez M2 a0
    mv s4 a0
    mv s5 a1
    mv s10 a2
    mv s11 a3
    call find_in
    bnez M2 a0
    mv s4 a0
    mv s5 a1
    la syms a2
    la common_end a3
    ld 0 a3 a3
    call find_in
M2:
    beqz M3 s6
    ld 0 s6 t0
    sd 64 t0 s6
    ld 8 s6 t0
    sd 72 t0 s6
    ld 16 s6 t0
    sd 80 t0 s6
    ld 24 s6 t0
    sd 88 t0 s6
    ld 32 s6 t0
    sd 96 t0 s6
    ld 40 s6 t0
    sd 104 t0 s6
    ld 48 s6 t0
    sd 112 t0 s6
    ld 56 s6 t0
    sd 120 t0 s6
    ld 0 s9 t0
    sd 0 t0 s6
    ld 8 s9 t0
    sd 8 t0 s6
    ld 16 s9 t0
    sd 16 t0 s6
    ld 24 s9 t0
    sd 24 t0 s6
    sd 32 s7 s6
    sd 40 s8 s6
    la lookcache t1
    addi 104 t1 t1
    ld 0 t1 t2
    sd 48 t2 s6
    sd 56 a0 s6
M3:
    call FS
    j VF1
FQ:
    ld 32 t6 a0
VF1:
    beqz VF2 a0
    mv a0 t5
    call stis
    beqz VF3 a0
    mv t5 a0
    mv s4 a1
    mv s5 a2
    call fnvis
    leave8
VF3:
    mv t5 a0
VF2:
    leave8
FH:
    li 0 t6
    li 32 t0
    bgeu rel:H9 t0 s5
    la buf t0
    bltu rel:H9 t0 s4
    la bstate t1
    ld BS_buf t1 t1
    bgeu rel:H9 t1 s4
    li32 73244475 t1
    la buf t0
    sub t0 s4 t0
    mul t1 t0 t0
    xor s7 t0 t0
    mul t1 t0 t0
    srli 29 t0 t1
    xor t1 t0 t0
    li32 32767 t1
    and t1 t0 t0
    slli 7 t0 t0
    la lookcache t1
    li32 17891608 t2
    add t2 t1 t1
    add t1 t0 t6
H9:
    ret
FP:
    addi -16 sp sp
    sd 0 ra sp
    call FH
    ld 0 sp ra
    addi 16 sp sp
    beqz P9 t6
    ld 0 t6 t0
    bne rel:P8 s4 t0
    ld 8 t6 t0
    bne rel:P8 s7 t0
    ld 16 t6 t0
    bne rel:P8 s8 t0
    la lookcache t1
    ld 104 t1 t1
    ld 24 t6 t0
    bne rel:P8 t1 t0
    ret
P8:
    addi 64 t6 t6
    ld 0 t6 t0
    bne rel:P7 s4 t0
    ld 8 t6 t0
    bne rel:P7 s7 t0
    ld 16 t6 t0
    bne rel:P7 s8 t0
    la lookcache t1
    ld 104 t1 t1
    ld 24 t6 t0
    bne rel:P7 t1 t0
    ret
P7:
    li 0 t6
P9:
    ret
FS:
    addi -16 sp sp
    sd 0 ra sp
    call FH
    ld 0 sp ra
    addi 16 sp sp
    beqz S9 t6
    ld 0 t6 t0
    sd 64 t0 t6
    ld 8 t6 t0
    sd 72 t0 t6
    ld 16 t6 t0
    sd 80 t0 t6
    ld 24 t6 t0
    sd 88 t0 t6
    ld 32 t6 t0
    sd 96 t0 t6
    sd 0 s4 t6
    sd 8 s7 t6
    sd 16 s8 t6
    la lookcache t1
    ld 104 t1 t1
    sd 24 t1 t6
    sd 32 a0 t6
S9:
    ret
ASM
my ($f2, $t2) = find(\$t, 'find_fn');
substr($t, $f2, $t2 - $f2) = "  find_fn:\n    comment\n      find_fn's caches by offsets, two ways a set (s5rc.pl)\n" . asm(4, $ffn);
save();

# enumidx.pl: the enum constants of a page are found through an index
# (fault 49, progs4's OpenSSL on x86_64: 1 h 49 min, perf: is_layer 33 %,
# lookup and lookupn 32 %, lhead 12 %). enumconst asks, for every leaf that
# names no local, enumin of each scope (the program page among them) and
# pgenums of the program page whether an enum defines the name, and both
# walk every child of the page through its layers, defkw (kwof's lookup)
# and is_layer on each: the page's size for each name, quadratic. Now
# enumin and pgenums (each called first, at depth 0) of a node of 32
# children or more, or with a layer among them (a page of layers),
# ask enixq: the first time for that node (and the walk's kind: enumin's 0,
# pgenums' 1) enixbuild walks it as they do and puts each enum constant's
# name with its enum, the first one met, into en_tab (2^20 slots of node
# and kind, the name, its length, the enum; 786432 at most); a name found
# there is enumfind's of that enum, as the walk would have found it, a name
# not there none. The owners built are in en_own (65536 slots, 64 probes);
# one that finds no slot, or a build past MAX_DEPTH or a full en_tab
# (en_off: no index at all then), takes the walk as before. The output is
# the same byte for byte. Test: ctime's clookups (gen/mklookups.pl: 20000
# globals named past 32 bytes on layers, 341 s natively before, 7.5 s now);
# progs4's x86_64 OpenSSL tree (tmp/ossl/cs-x86_64) 5525 s before, 524 s.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

for my $f (['enumin', 0, 'E'], ['pgenums', 1, 'P']) {
    my ($fn, $mode, $p) = @$f;
    edit(\$t, "enumconst/$fn", asm(10, "
    enter5
    mv a0 s6
    mv a1 s7
    lbu NODE_children_len a0 s8
    ld NODE_children a0 s6
") => asm(10, "
    enter5
    mv a0 s6
    mv a1 s7
    bnez ${p}N0 s7
    li $mode a1
    call enixq
    beqz ${p}N0 a2
    leave5
") . asm(8, "
${p}N0:
    mv s6 a0
    lbu NODE_children_len a0 s8
    ld NODE_children a0 s6
"));
}
{
    my ($from, $to) = find(\$t, 'cc/stmts');
    substr($t, $to, 0) = fn('enixq', "
    # enumin's (a1 0) or pgenums' (a1 1) answer for node a0 and enumconst's name s4 s5 by the index: a2 1 and their a0 a1; a2 0 where it does not serve
    enter5
    mv a0 s6
    mv a1 s8
    la en_off t0
    ld 0 t0 t0
    bnez Z0 t0
    lbu NODE_children_len s6 a2
    li 32 t1
    bgeu rel:Z1 t1 a2
    ld NODE_children s6 a3
Z2:
    beqz Z0 a2
    ld 0 a3 a0
    call is_layer
    bnez Z1 a0
    addi 8 a3 a3
    addi -1 a2 a2
    j Z2
Z1:
    or s8 s6 s7
    mv s7 a0
    call enixbuilt
    beqz Z0 a0
    mv s7 a0
    mv s4 a1
    mv s5 a2
    call enixfind
    beqz Z8 a0
    mv s4 a1
    mv s5 a2
    call enumfind
    li 1 a2
    leave5
Z8:
    li 0 a0
    li 1 a2
    leave5
Z0:
    li 0 a2
    leave5
", 6) . fn('enixbuilt', "
    # 1 where the owner a0 (a node and its walk's kind in its low bits) is in the index (built now if new); 0 where it is not
    enter2
    mv a0 s4
    srli 3 s4 t0
    li32 65535 t1
    and t1 t0 s5
    li 0 t4
O1:
    slli 3 s5 t1
    la en_own t2
    add t2 t1 t3
    ld 0 t3 t0
    beqz O5 t0
    beq rel:O9 t0 s4
    addi 1 s5 s5
    li32 65535 t1
    and t1 s5 s5
    addi 1 t4 t4
    li 64 t1
    bltu rel:O1 t1 t4
    li 0 a0
    leave2
O5:
    sd 0 s4 t3
    andi -8 s4 a0
    mv s4 a1
    andi 7 s4 a2
    li 0 a3
    call enixbuild
    bnez OF a0
O9:
    li 1 a0
    leave2
OF:
    la en_off t0
    li 1 t1
    sd 0 t1 t0
    li 0 a0
    leave2
", 6) . fn('enixbuild', "
    # the enum constants of node a0 into the index under owner a1, walked as enumin (a2 0) or pgenums (a2 1) walk it, a3 layers deep: a0 0, -1 where it cannot (too deep, the index full)
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    lbu NODE_children_len s4 s8
    ld NODE_children s4 s9
B1:
    beqz B9 s8
    ld 0 s9 s10
    mv s10 a0
    call is_layer
    beqz B2 a0
    li MAX_DEPTH t0
    bgeu rel:BX t0 s7
    mv s10 a0
    mv s5 a1
    mv s6 a2
    addi 1 s7 a3
    call enixbuild
    bnez BX a0
    j B3
B2:
    beqz B4 s6
    mv s10 a0
    call is_group
    beqz B3 a0
    mv s10 a0
    mv s5 a1
    li 0 a2
    li 0 a3
    call enixbuild
    bnez BX a0
    j B3
B4:
    mv s10 a0
    call defkw
    li KW_enum t0
    bne rel:B3 t0 a0
    mv s10 a0
    mv s5 a1
    call enixenum
    bnez BX a0
B3:
    addi 8 s9 s9
    addi -1 s8 s8
    j B1
B9:
    li 0 a0
    leave8
BX:
    li -1 a0
    leave8
", 6) . fn('enixenum', "
    # the constants of the enum a0 (as enumfind reads them: past its first child, an items group's one level in) into the index under owner a1: a0 0, -1 where it is full
    enter8
    mv a0 s4
    mv a1 s5
    lbu NODE_children_len s4 s8
    ld NODE_children s4 s9
    addi -1 s8 s8
    addi 8 s9 s9
    li 0 s7
N1:
    beqz N8 s8
    ld 0 s9 s6
    mv s6 a0
    call kwof
    li KW_items t0
    beq rel:N5 t0 a0
    ld NODE_content s6 a1
    lbu NODE_content_len s6 a2
    addi -1 a2 a2
    mv s5 a0
    mv s4 a3
    call enixadd
    bnez NF a0
N2:
    addi 8 s9 s9
    addi -1 s8 s8
    j N1
N5:
    mv s9 s10
    mv s8 s11
    lbu NODE_children_len s6 s8
    ld NODE_children s6 s9
    li 1 s7
    j N1
N8:
    beqz N9 s7
    mv s10 s9
    mv s11 s8
    li 0 s7
    j N2
N9:
    li 0 a0
    leave8
NF:
    li -1 a0
    leave8
", 6) . fn('enixadd', "
    # the name a1 a2 of the enum a3 into the index under owner a0, unless that name is there (the first one met stays): a0 0, -1 where it is full
    enter5
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    la en_n t0
    ld 0 t0 t1
    li32 786432 t2
    bgeu rel:AF t2 t1
    mv s5 a0
    mv s6 a1
    call enixhash
    srli 3 s4 t0
    xor a0 t0 t0
    li32 1048575 t1
    and t1 t0 s8
A1:
    slli 5 s8 t1
    la en_tab t2
    add t2 t1 t3
    ld 0 t3 t0
    beqz A5 t0
    bne rel:A4 t0 s4
    ld 16 t3 t0
    bne rel:A4 t0 s6
    ld 8 t3 a2
    mv s5 a0
    mv s6 a1
    mv s6 a3
    call streq
    bnez A9 a0
A4:
    addi 1 s8 s8
    li32 1048575 t1
    and t1 s8 s8
    j A1
A5:
    sd 0 s4 t3
    sd 8 s5 t3
    sd 16 s6 t3
    sd 24 s7 t3
    la en_n t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
A9:
    li 0 a0
    leave5
AF:
    li -1 a0
    leave5
", 6) . fn('enixhash', "
    # a hash of the name a0 a1 (FNV-1a's steps)
    li32 2166136261 t0
    li32 16777619 t2
H1:
    beqz H9 a1
    lbu 0 a0 t1
    xor t1 t0 t0
    mul t2 t0 t0
    addi 1 a0 a0
    addi -1 a1 a1
    j H1
H9:
    mv t0 a0
    ret
", 6) . fn('enixfind', "
    # the enum the index has for the name a1 a2 under owner a0, or 0
    enter5
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv s5 a0
    mv s6 a1
    call enixhash
    srli 3 s4 t0
    xor a0 t0 t0
    li32 1048575 t1
    and t1 t0 s7
Q1:
    slli 5 s7 t1
    la en_tab t2
    add t2 t1 s8
    ld 0 s8 t0
    beqz Q8 t0
    bne rel:Q5 t0 s4
    ld 16 s8 t0
    bne rel:Q5 t0 s6
    ld 8 s8 a2
    mv s5 a0
    mv s6 a1
    mv s6 a3
    call streq
    bnez Q9 a0
Q5:
    addi 1 s7 s7
    li32 1048575 t1
    and t1 s7 s7
    j Q1
Q8:
    li 0 a0
    leave5
Q9:
    ld 24 s8 a0
    leave5
", 6);
}
once(\$t, "  opt_on:\n", "  en_tab:\n    reserve\n      33554432\n  en_own:\n    reserve\n      524288\n  en_n:\n    reserve\n      8\n  en_off:\n    reserve\n      8\n  opt_on:\n", 'opt_on');
save();

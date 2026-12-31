# s5lib.pl: libl answers from an index of its group (lane S5, the user's choice of 2026-12-30), after libfold.pl.
#
#   libl walked every child of lib_grp (through its layers) for each name libfind and enumconst asked, is_fn, is_layer and
#   streq on each: 97% of the asks were misses that walked the whole group (90 to 143 children). On the glibc milestone
#   stdlib (riscv64 stage2, -j1) libl and its callees were 22% of the instructions, on the 9 tools 18%; 4.04M asks
#   there were of 35.7k (group, name) pairs, and no pair ever had another answer.
#
#   Now libl at depth 0 (a1 0) asks lbfind first. lbfind keeps an owner entry per group (lb_own: 2^16 of 64 bytes, by
#   the node's address; past 256 probes the group is walked): +0 the node, +8 the state (1 indexed, 2 walked), +16 and
#   +24 the node's children and their count when it was indexed, +32 the generation (lookcache + 104, a new one per
#   page), +40 its table, +48 the table's mask. The first ask of a group in a generation counts its names as libl
#   would look at them (lbcnt, as flindex.pl's idx_count, which cc does not see); under 16 it is walked as before; else a table of 2^k >= twice the names, 16 bytes
#   a slot (the definition, its name's FNV-1a hash << 8 | length), is cut from lb_arena (64 MiB of memory only, none of
#   the file; filled from 0 again when the generation changes; full: walked), cleared, and filled in libl's own order,
#   the first of a name kept (lbwl, lbins). A group whose children are not those it was indexed with, a name over 255
#   bytes, or a deeper layer (a1 above 0) is walked by libl as before, so every answer is the walk's and every byte
#   of the output is as before.
#
#   A hit writes nothing (never write on a hit): with -j the processes of the second pass share the tables the first
#   pass filled (fork's copy on write) and copy a page only where they index a group the first pass did not ask.
#   Nothing is cleared at the start: the memory starts zero, a new generation rebuilds a group when it is asked.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

once(\$t, "  idx_own2:\n", "  lb_own:\n    reserve\n      4194304\n  lb_arena:\n    reserve\n      67108864\n  lb_top:\n    reserve\n      16\n  idx_own2:\n", 'idx_own2');

my ($from, $to) = find(\$t, 'libl');
my $blk = substr($t, $from, $to - $from);
$blk =~ s/^(\s+)libl:\n/$1libl:\n/ or die "s5lib: no libl\n";
my $i = ' ' x (length($1) + 2);
$blk =~ s/^(${i}comment\n${i}  the child of a0 named as libfind's s4 s5[^\n]*\n)/$1${i}  at depth 0 from the index of the group (lbfind, s5lib.pl) where it has one\n/m
  or die "s5lib: no libl comment\n";
$blk =~ s/^(${i}enter5\n.*?)^(${i}L1:\n)/
  my ($body, $l1) = ($1, $2); (my $in = $body) =~ s{^}{  }mg;
  asm(length($i), "
    bnez LB0 a1
    addi -16 sp sp
    sd 0 ra sp
    sd 8 a0 sp
    call lbfind
    ld 0 sp ra
    beqz LB1 a1
    addi 16 sp sp
    ret
LB1:
    ld 8 sp a0
    addi 16 sp sp
    li 0 a1
") . "${i}LB0:\n" . $in . $l1/mse or die "s5lib: no libl body\n";
substr($t, $from, $to - $from) = $blk;
my $o = ' ' x (length($i) - 2);
($from, $to) = find(\$t, 'libl');
substr($t, $to, 0) = join '',
  "${o}comment\n$o  lbfind: libl's answer for the group a0 and libfind's name s4 s5 from the group's index: a0 the definition or 0, a1 1; a1 0 where libl walks (s5lib.pl)\n",
  fn('lbfind', "
    enter8
    mv a0 s6
    li 255 t0
    bltu rel:LP s5 t0
    call lbown
    beqz LP a0
    mv a0 s9
    la lookcache t1
    ld 104 t1 t1
    ld 32 s9 t2
    bne rel:LN t1 t2
    ld 8 s9 t0
    li 2 t1
    beq rel:LP t1 t0
    beqz LN t0
    ld 16 s9 t0
    ld NODE_children s6 t1
    bne rel:LP t0 t1
    ld 24 s9 t0
    lbu NODE_children_len s6 t1
    bne rel:LP t0 t1
    j LF
LN:
    la lookcache t1
    ld 104 t1 t1
    sd 32 t1 s9
    ld NODE_children s6 t0
    sd 16 t0 s9
    lbu NODE_children_len s6 t0
    sd 24 t0 s9
    li 2 t0
    sd 8 t0 s9
    mv s6 a0
    li 0 a1
    call lbcnt
    li 16 t0
    bltu rel:LP t0 a0
    slli 1 a0 a0
    li 16 t1
LZ:
    bgeu rel:LY a0 t1
    slli 1 t1 t1
    j LZ
LY:
    la lb_top t3
    la lookcache t5
    ld 104 t5 t5
    ld 8 t3 t6
    beq rel:LX t5 t6
    sd 8 t5 t3
    sd 0 zero t3
LX:
    slli 4 t1 t2
    ld 0 t3 t4
    add t2 t4 t5
    li32 67108864 t6
    bltu rel:LP t5 t6
    sd 0 t5 t3
    la lb_arena t3
    add t3 t4 t4
    sd 40 t4 s9
    addi -1 t1 t1
    sd 48 t1 s9
    add t4 t2 t2
LC:
    bgeu rel:LD t2 t4
    sd 0 zero t4
    sd 8 zero t4
    addi 16 t4 t4
    j LC
LD:
    li 1 t0
    sd 8 t0 s9
    ld 40 s9 a0
    ld 48 s9 a1
    mv s6 a2
    li 0 a3
    call lbwl
LF:
    mv s4 a0
    mv s5 a1
    call lbhash
    slli 8 a0 s8
    or s5 s8 s8
    ld 48 s9 s10
    and s10 a0 s7
    ld 40 s9 s11
Q1:
    slli 4 s7 t1
    add s11 t1 t2
    ld 0 t2 s6
    beqz Q8 s6
    ld 8 t2 t3
    bne rel:Q5 t3 s8
    mv s4 a0
    mv s5 a1
    ld NODE_content s6 a2
    mv s5 a3
    call streq
    beqz Q5 a0
    mv s6 a0
    li 1 a1
    leave8
Q5:
    addi 1 s7 s7
    and s10 s7 s7
    j Q1
Q8:
    li 0 a0
    li 1 a1
    leave8
LP:
    li 0 a1
    leave8
", length($o)),
  "${o}comment\n$o  lbown: the owner entry of the group a0 in lb_own (a new one has the node and state 0), or 0 past 256 probes (s5lib.pl)\n",
  fn('lbown', "
    srli 3 a0 t0
    li32 65535 t1
    and t1 t0 t0
    li 0 t5
B1:
    slli 6 t0 t2
    la lb_own t3
    add t3 t2 t2
    ld 0 t2 t4
    beqz B8 t4
    beq rel:B9 t4 a0
    addi 1 t0 t0
    and t1 t0 t0
    addi 1 t5 t5
    li 256 t6
    bltu rel:B1 t6 t5
    li 0 a0
    ret
B8:
    sd 0 a0 t2
    sd 8 zero t2
B9:
    mv t2 a0
    ret
", length($o)),
  "${o}comment\n$o  lbwl: the names of the node a2 into the table a0 (mask a1), as libl finds them (its children that are definitions, through its layers, a3 deep) (s5lib.pl)\n",
  fn('lbwl', "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s9
    mv a3 s6
    lbu NODE_children_len s9 s7
    ld NODE_children s9 s8
W1:
    beqz W9 s7
    ld 0 s8 a0
    call is_fn
    beqz W5 a0
    ld 0 s8 a0
    call is_layer
    beqz W3 a0
    li MAX_DEPTH t0
    bgeu rel:W5 t0 s6
    mv s4 a0
    mv s5 a1
    ld 0 s8 a2
    addi 1 s6 a3
    call lbwl
    j W5
W3:
    mv s4 a0
    mv s5 a1
    ld 0 s8 a2
    call lbins
W5:
    addi 8 s8 s8
    addi -1 s7 s7
    j W1
W9:
    leave8
", length($o)),
  "${o}comment\n$o  lbcnt: how many names libl would look at under the node a0 (its definitions, through its layers, a1 deep); flindex.pl's idx_count (s5lib.pl)\n",
  fn('lbcnt', "
    enter5
    mv a0 s4
    mv a1 s5
    li 0 s6
    lbu NODE_children_len s4 s7
    ld NODE_children s4 s8
C1:
    beqz C9 s7
    ld 0 s8 a0
    call is_fn
    beqz C5 a0
    ld 0 s8 a0
    call is_layer
    beqz C3 a0
    li MAX_DEPTH t0
    bgeu rel:C5 t0 s5
    ld 0 s8 a0
    addi 1 s5 a1
    call lbcnt
    add a0 s6 s6
    j C5
C3:
    addi 1 s6 s6
C5:
    addi 8 s8 s8
    addi -1 s7 s7
    j C1
C9:
    mv s6 a0
    leave5
", length($o)),
  "${o}comment\n$o  lbhash: a0 = the 32-bit FNV-1a hash of the a1 bytes at a0; flindex.pl's hashname (s5lib.pl)\n",
  fn('lbhash', "
    li32 2166136261 t2
    li 0 t3
H1:
    bgeu rel:H2 a1 t3
    add a0 t3 t4
    lbu 0 t4 t4
    xor t4 t2 t2
    li32 16777619 t5
    mul t5 t2 t2
    addi 1 t3 t3
    j H1
H2:
    slli 32 t2 a0
    srli 32 a0 a0
    ret
", length($o)),
  "${o}comment\n$o  lbins: the definition a2 into the table a0 (mask a1) under its name, unless the name is there (the first one wins) (s5lib.pl)\n",
  fn('lbins', "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    ld NODE_content s6 s7
    lbu NODE_content_len s6 s8
    addi -1 s8 s8
    mv s7 a0
    mv s8 a1
    call lbhash
    slli 8 a0 s9
    or s8 s9 s9
    and s5 a0 s10
I1:
    slli 4 s10 t1
    add s4 t1 s11
    ld 0 s11 t2
    beqz I8 t2
    ld 8 s11 t3
    bne rel:I5 t3 s9
    mv s7 a0
    mv s8 a1
    ld NODE_content t2 a2
    mv s8 a3
    call streq
    bnez I9 a0
I5:
    addi 1 s10 s10
    and s5 s10 s10
    j I1
I8:
    sd 0 s6 s11
    sd 8 s9 s11
I9:
    leave8
", length($o));
save();

# s5nc.pl: param_count, is_insn and is_exec_op keep their answers per node (lane S5, the user's choice of 2026-12-30),
# after libfold.pl.
#
#   The three are asked of the same few nodes again and again, the definitions of the shared page that exec and
#   encode run: on the 9 tools (riscv64 stage2, -j1) param_count 21.3M times of 158 nodes, is_insn 8.8M of 158,
#   is_exec_op 7.7M of 244; on glibc's stdlib 86.5M, 35.7M, 30.8M of 313, 313, 608. Each walked the node's children
#   (is_fn, is_comment, has_byte on each) or exec_ops (11 entries an ask). No node ever gave another answer.
#
#   Now each answers first from its table (nc_pc, nc_is, nc_xo: 2048 slots of 64 bytes by the node's address, memory only: +0 the node,
#   +8 its children, +16 its content, +24 its count of children | its content's length << 8 | the generation
#   (lookcache + 104, a new one per page) << 16, +32 the answer) where all of that is still the node's; else its walk
#   (the code it was, now under its local label NW) answers and the answer goes into the slot. Only a node of the trees' room (nodes up to ptrs: read, or made by the
#   C layer; a workspace's room is used again, a new generation then) is kept, never one on the stack. A front uses
#   t0 t1 and keeps t2 (on the stack) and every other register as the walk left them, so its callers see what they saw.
#
#   A hit writes nothing (never write on a hit): with -j the processes of the second pass read what the first pass
#   kept (fork's copy on write). Nothing is cleared at the start: the memory starts zero. Every answer is the walk's,
#   so every byte of the output is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

once(\$t, "  idx_own2:\n", "  nc_pc:\n    reserve\n      131072\n  nc_is:\n    reserve\n      131072\n  nc_xo:\n    reserve\n      131072\n  idx_own2:\n", 'idx_own2');

# the walk: the function's code under the label NW (its code before its first label nested under NW, as a label holds it)
sub nw {
    my ($b) = @_;
    $b =~ /\A((?:    [^\n]*\n|      [^\n]*\n)*?)(?=^    [A-Z][A-Z0-9]*:\n|\z)/m or die "s5nc: no walk\n";
    my ($head, $rest) = ($1, substr($b, length $1));
    (my $in = $head) =~ s/^/  /mg;
    "    NW:\n" . $in . $rest;
}
sub front {
    my ($name, $tab, $what) = @_; my $walk = 'NW';
    my ($from, $to) = find(\$t, $name);
    my $blk = substr($t, $from, $to - $from);
    $blk =~ s/^  \Q$name\E:\n// or die "s5nc: $name is not at indent 2\n";
    substr($t, $from, $to - $from) = "  $name:\n"
      . "    comment\n      $what, from its slot in $tab where the node is the one kept there (its children, content and generation), else the walk's (NW), kept (s5nc.pl)\n"
      . asm(4, "
    la nodes t0
    bltu rel:NX t0 a0
    la ptrs t0
    bgeu rel:NX t0 a0
    addi -32 sp sp
    sd 0 t2 sp
    srli 3 a0 t0
    andi 2047 t0 t0
    slli 6 t0 t0
    la $tab t1
    add t1 t0 t0
    ld 0 t0 t1
    bne rel:NM t1 a0
    ld 8 t0 t1
    ld NODE_children a0 t2
    bne rel:NM t1 t2
    ld 16 t0 t1
    ld NODE_content a0 t2
    bne rel:NM t1 t2
    lbu NODE_children_len a0 t1
    lbu NODE_content_len a0 t2
    slli 8 t2 t2
    or t2 t1 t1
    la lookcache t2
    ld 104 t2 t2
    slli 16 t2 t2
    or t2 t1 t1
    ld 24 t0 t2
    bne rel:NM t1 t2
    ld 32 t0 a0
    ld 0 sp t2
    addi 32 sp sp
    ret
NM:
    ld 0 sp t2
    sd 8 ra sp
    sd 16 a0 sp
    call $walk
    sd 0 t2 sp
    ld 16 sp t1
    srli 3 t1 t0
    andi 2047 t0 t0
    slli 6 t0 t0
    la $tab t2
    add t2 t0 t0
    sd 0 t1 t0
    ld NODE_children t1 t2
    sd 8 t2 t0
    ld NODE_content t1 t2
    sd 16 t2 t0
    lbu NODE_content_len t1 t2
    slli 8 t2 t2
    lbu NODE_children_len t1 t1
    or t1 t2 t2
    la lookcache t1
    ld 104 t1 t1
    slli 16 t1 t1
    or t1 t2 t2
    sd 24 t2 t0
    sd 32 a0 t0
    ld 0 sp t2
    ld 8 sp ra
    addi 32 sp sp
    ret
NX:
    j $walk
")
      . nw($blk);
}
front('param_count', 'nc_pc', 'param_count: how many of the first children of the node a0 are leaves and no definitions');
front('is_insn', 'nc_is', 'is_insn: 1 if the children of the node a0 past its parameters are definitions, comments or texts with [');
front('is_exec_op', 'nc_xo', 'is_exec_op: 1 if the name of the node a0 (8 bytes at most) is one of exec_ops');
save();

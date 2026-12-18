# optbs.pl: -O, riscv64's conditional jumps back in one instruction (lane
# S4, loop rotation's third part), after optbj.pl and optrot.pl; run with
# T=macros/riscv64.ff.txt (then make refresh), then on ttpc.ff.
#
#   riscv64's conditional jump is the other condition's branch over a jal
#   (bge a0, t0, 8; jal target): a branch reaches +-4 KiB, and where a label
#   ahead is, pass 1 does not know. A label behind, placed in this pass, it
#   does: with -O stage E (optbj.pl), as it emits a conditional jump of a
#   known label (opteemj), takes the macro's twin of group near, NAME_b,
#   the branch itself (blt a0, t0, target), where the label is placed in
#   this pass (opte_pl, the pass by the label's number; newlabel clears it)
#   at most 4000 bytes back. The rotated loops' (optrot.pl) jumps back are
#   such. The distance is the same in both passes: pass 2 places what is
#   between as pass 1 did.
#
# On riscv64 with -O, outside compile time. Without -O every byte is as
# before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my %inv = (beq => 'bne', bne => 'beq', blt => 'bge', bge => 'blt', bltu => 'bgeu', bgeu => 'bltu');
my $cj = qr/cc_j(?:(?:eq|ne|lt|ge|gt|le|ltu|geu|gtu|leu)(?:|pi|ni|r|rr)|(?:z|nz)(?:|_p))/;

# ---- the twins (T=macros/riscv64.ff.txt)
if ($tf =~ m{(?:^|/)riscv64\.ff\.txt$}) {
    my $g = '';
    my $n = 0;
    while ($t =~ /^  ($cj):\n((?:    .*\n)+)/mg) {
        my ($name, $body) = ($1, $2);
        $body =~ s/^    (b\w+)\n      8\n      (\w+)\n      (\w+)\n    jal\n      rel\n        target\n      zero\n\z/"    " . ($inv{$1} \/\/ die("optbs: $name: $1\n")) . "\n      rel\n        target\n      $2\n      $3\n"/me
            or die "optbs: $name does not end in a branch over a jal\n";
        $g .= "  ${name}_b:\n$body";
        $n++;
    }
    die "optbs: $n jumps\n" unless $n == 54;
    $t =~ s/^(linux:\n)/near:\n  comment\n    the twins of -O's conditional jumps (optbs.pl): cc_jeq_b target is cc_jeq target as one branch (beq a0, t0, target, +-4 KiB); -O emits one in place of its macro where the target is a label behind, at most 4000 bytes back.\n$g$1/m or die "optbs: no group linux\n";
    save();
    exit;
}
exit if $tf =~ m{(?:^|/)macros/};

# ---- the marks: the pass a label was placed in, by its number
once(\$t, "  opte_v:\n    reserve\n      256\n", "  opte_v:\n    reserve\n      256\n  opte_pl:\n    reserve\n      524288\n", 'opte_v');
# newlabel: not placed
edit(\$t, 'newlabel', "        sb\n          0\n          zero\n          t2\n        ret\n", "        sb\n          0\n          zero\n          t2\n" . asm(8, "
    la opte_pl t2
    add a0 t2 t2
    sb 0 zero t2
    ret
"));
# optel0 (label, after its flush): placed in this pass
edit(\$t, 'optel0', "        ret\n", asm(8, "
    addi -16 sp sp
    sd 0 t1 sp
    la pass t0
    ld 0 t0 t0
    la opte_pl t1
    add a0 t1 t1
    sb 0 t0 t1
    ld 0 sp t1
    addi 16 sp sp
    ret
"));
# opteemj: on riscv64 the twin where the label is behind, near
edit(\$t, 'opteemj', "        j\n          opteem\n", asm(8, "
    la targ_abi t0
    ld 0 t0 t0
    li 4 t1
    bne rel:B9 t1 t0
    la opte_v t0
    ld 168 t0 t1
    beqz B9 t1
    addi -1 t1 t1
    la opte_pl t2
    add t1 t2 t2
    lbu 0 t2 t2
    la pass t3
    ld 0 t3 t3
    bne rel:B9 t3 t2
    slli 3 t1 t1
    la glabels t2
    add t1 t2 t2
    ld 0 t2 t2
    la cur_pc t3
    ld 0 t3 t3
    sub t2 t3 t3
    bltz B9 t3
    li 2000 t2
    addi 2000 t2 t2
    blt rel:B9 t3 t2
    la opte_v t0
    addi 176 t0 t0
    mv a0 t1
    B1:
    lbu 0 t1 t2
    beqz B2 t2
    sb 0 t2 t0
    addi 1 t1 t1
    addi 1 t0 t0
    j B1
    B2:
    li 95 t2
    sb 0 t2 t0
    li 98 t2
    sb 1 t2 t0
    sb 2 zero t0
    la opte_v a0
    addi 176 a0 a0
    B9:
    j opteem
"));
$t =~ s/^(      opteemj:\n        comment\n          .*)\n/$1; on riscv64 the twin of group near (NAME_b, one branch) where the label is placed in this pass at most 4000 bytes back (optbs.pl)\n/m or die "optbs: opteemj's comment\n";
save();

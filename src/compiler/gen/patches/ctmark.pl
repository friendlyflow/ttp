# ctmark.pl (F-41): a constructor or destructor behind a function's marks. ctone took constructor or destructor
# off a definition only as its first child, but csema writes the marks first: avx or avx512 (gcc's target ("avx2"),
# target ("avx512f")) and base pcs (pcs ("aapcs")), so C's __attribute__ ((constructor, target ("avx2"))) came as
# avx / constructor / void. ttpc then stopped: the constructor read as a call ("wrong number of arguments:
# constructor", or "unknown function" of a name in its body). Now ctfront, called by ctone first, moves a
# constructor or destructor that stands behind marks (leaves avx, avx512, base pcs) to the front, the marks after
# it in their order, so ctone takes it off as before and the marks stay for fnbody. A definition whose first child
# is no mark, constructor or destructor is left as it was. Test: progs/cctormark (x86_64's avx and avx512, arm's
# base pcs, before constructor with and without a priority and before destructor; constructor before avx as well).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'cc/ctone', asm(8, "call withstrip\nlbu NODE_children_len s4 t0\n") =>
  asm(8, "call withstrip\nmv s4 a0\ncall ctfront\nlbu NODE_children_len s4 t0\n"));
{
    my ($from, $to) = find(\$t, 'cc/ctone');
    substr($t, $to, 0) = "      ctfront:\n        comment\n"
      . "          the definition a0's constructor or destructor moved to the front where marks (avx, avx512, base pcs: leaves) stand before it, the marks after it in their order; else the definition as it was\n"
      . asm(8, "
    enter2
    mv a0 s4
    li 0 s5
CF1:
    lbu NODE_children_len s4 t0
    bgeu rel:CF9 t0 s5
    ld NODE_children s4 t0
    slli 3 s5 t1
    add t1 t0 t0
    ld 0 t0 a0
    call kwof
    li KW_constructor t0
    beq rel:CF5 t0 a0
    li KW_destructor t0
    beq rel:CF5 t0 a0
    ld NODE_children s4 t0
    slli 3 s5 t1
    add t1 t0 t0
    ld 0 t0 t0
    lbu NODE_children_len t0 t0
    bnez CF9 t0
    li KW_avx t0
    beq rel:CF4 t0 a0
    li KW_avx512 t0
    beq rel:CF4 t0 a0
    li KW_basepcs t0
    bne rel:CF9 t0 a0
CF4:
    addi 1 s5 s5
    j CF1
CF5:
    beqz CF9 s5
    ld NODE_children s4 t0
    slli 3 s5 t1
    add t1 t0 t1
    ld 0 t1 t2
CF6:
    beq rel:CF7 t0 t1
    ld -8 t1 t3
    sd 0 t3 t1
    addi -8 t1 t1
    j CF6
CF7:
    sd 0 t2 t0
CF9:
    leave2
");
}
save();

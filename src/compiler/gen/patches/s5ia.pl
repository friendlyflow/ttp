# s5ia.pl: aarch64's immediate forms of RV64 (lane S5, the user's choice of 2026-12-30), on macros/aarch64.ff.txt (T=, then
# make refresh), for mkhost -k (stage1's ttpc only).
#
#   rv.imm puts every immediate into x16 (movz and sxth) before the register form: addi, li, ld, lbu, sd and sb took 2 or 3
#   instructions for one (47.5% of RV64 ops on M). Now rv.fits: lists a form per op and range (lo hi, a step), which mkhost -k
#   picks where the immediate is a literal or a plain constant (NODE_*) it takes: add/sub #imm12, movz/movn, ldr/str scaled
#   (uimm12 x 8), ldur/stur (-256..255), ldrb/strb, ldurb/sturb. A form puts its value through rv.in (lo hi step v: v, or 2^62
#   when out of range or off the step), so that a form given what it does not take stops the build (ttpc: out of range), as
#   today's fields alone do not for every value (they let some negatives through and cut the low bits of a scaled offset).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my $new = <<'FF';
  comment
    The immediate forms (gen/patches/s5ia.pl): rv.fits: lists them, rv.op.form lo hi [step], first fit first; mkhost -k makes rv.op that form where the immediate is a literal or a plain constant it takes.
    rv.in lo hi step v: v when lo <= v <= hi and v - lo is a multiple of step, else 2^62, past every field, so the range check stops a form given what it does not take.
  rv.in:
    in_lo
    in_hi
    in_step
    in_v
    sub
      in_lo
      in_v
      t0
    sub
      in_v
      in_hi
      t1
    or
      t1
      t0
      t1
    addi
      -1
      in_step
      t2
    and
      t2
      t0
      t2
    sub
      t2
      zero
      t2
    or
      t2
      t1
      t1
    srai
      63
      t1
      t1
    addi
      1
      zero
      t2
    slli
      62
      t2
      t2
    xor
      in_v
      t2
      t2
    and
      t1
      t2
      t2
    xor
      in_v
      t2
      a0
  rv.fits:
    rv.addi.p
      0
      4095
    rv.addi.n
      -4095
      -1
    rv.li.p
      0
      65535
    rv.li.n
      -65536
      -1
    rv.ld.s
      0
      32760
      8
    rv.ld.u
      -256
      255
    rv.ldword.s
      0
      32760
      8
    rv.ldword.u
      -256
      255
    rv.lbu.s
      0
      4095
    rv.lbu.u
      -256
      255
    rv.sd.s
      0
      32760
      8
    rv.sd.u
      -256
      255
    rv.sb.s
      0
      4095
    rv.sb.u
      -256
      255
  rv.addi.p:
    imm
    rs1
    rd
    addi
      rv.in
        0
        4095
        1
        imm
      rs1
      rd
  rv.addi.n:
    imm
    rs1
    rd
    subi
      rv.in
        1
        4095
        1
        sub
          imm
          zero
          a0
      rs1
      rd
  rv.li.p:
    imm
    rd
    movz
      0
      rv.in
        0
        65535
        1
        imm
      rd
  rv.li.n:
    imm
    rd
    movn
      0
      rv.in
        0
        65535
        1
        xori
          -1
          imm
          a0
      rd
FF
for my $op (['ld', 'ldr', 'ldur', 'rs1 rd', 32760, 8], ['ldword', 'ldr', 'ldur', 'rs1 rd', 32760, 8], ['lbu', 'ldrb', 'ldurb', 'rs1 rd', 4095, 1],
            ['sd', 'str', 'stur', 'rs2 rs1', 32760, 8], ['sb', 'strb', 'sturb', 'rs2 rs1', 4095, 1]) {
    my ($rv, $s, $u, $regs, $hi, $st) = @$op;
    my ($a, $b) = split / /, $regs;
    my ($x, $y) = $rv =~ /^s/ ? ($b, $a) : ($a, $b);   # loads: rn rd; stores (imm rs2 rs1): rn = rs1, rt = rs2
    $new .= "  rv.$rv.s:\n    imm\n    $a\n    $b\n    $s\n      rv.in\n        0\n        $hi\n        $st\n        imm\n      $x\n      $y\n";
    $new .= "  rv.$rv.u:\n    imm\n    $a\n    $b\n    $u\n      rv.in\n        -256\n        255\n        1\n        imm\n      $x\n      $y\n";
}
once(\$t, "\n  rv.mv:\n", "\n" . $new . "  rv.mv:\n", 'rv.mv');
save();

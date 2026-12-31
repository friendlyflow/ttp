# s5im.pl: arm's immediate forms of RV64 (lane S5, the user's choice of 2026-12-30), on macros/arm.ff.txt (T=, then make
# refresh), for mkhost -k (stage1's ttpc only), after s5ia.pl (whose rv.in it shares the design of).
#
#   Every RV64 register is a 2-word slot at r10, and every immediate went in through rv.pair (movw movt twice) or movw movt:
#   addi 8 instructions, ld/sd 5, lbu/sb/ldword 6, li 5, slli/srli 10 (movi + the register shift). Now rv.fits: lists a
#   form per op and range, which mkhost -k picks where the immediate is a literal or a plain constant it takes: adds/subs #imm8
#   with adc/sbc #0 (nothing between them reads or sets the flags), ldrd/strd [r12, #imm] (-255..255), ldr/ldrb/strb [r12,
#   #imm] (-4095..4095), mov/mvn #imm8 with mov/mvn #0 for the high word, and shifts by 1..31 as lsl/lsr + orr of the other
#   word shifted. A form puts its value through rv.in (v, or 2^62 out of range or off the step): given what it does not take,
#   the build stops (ttpc: out of range).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my $in = asm(4, "
sub in_lo in_v t0
sub in_v in_hi t1
or t1 t0 t1
addi -1 in_step t2
and t2 t0 t2
sub t2 zero t2
or t2 t1 t1
srai 63 t1 t1
addi 1 zero t2
slli 62 t2 t2
xor in_v t2 t2
and t1 t2 t2
xor in_v t2 a0
");
my $new = "  comment
    The immediate forms (gen/patches/s5im.pl): rv.fits: lists them, rv.op.form lo hi [step], first fit first; mkhost -k makes rv.op that form where the immediate is a literal or a plain constant it takes.
    rv.in lo hi step v: v when lo <= v <= hi and v - lo is a multiple of step, else 2^62, past every field, so the range check stops a form given what it does not take. rv.r32 s: 32 - s.
  rv.in:
    in_lo
    in_hi
    in_step
    in_v
$in  rv.r32:
    s
    addi
      -32
      s
      t0
    sub
      t0
      zero
      a0
  rv.fits:
";
my @fits = (['addi.p', 0, 255], ['addi.n', -255, -1], ['li.p', 0, 255], ['li.n', -256, -1], ['ld.k', -255, 255],
            ['ldword.k', -4095, 4095], ['lbu.k', -4095, 4095], ['sd.k', -255, 255], ['sb.k', -4095, 4095], ['slli.k', 1, 31], ['srli.k', 1, 31]);
$new .= "    rv.$_->[0]\n      $_->[1]\n      $_->[2]\n" for @fits;
# the forms: in the text of the shared page's rv64: (two spaces a level), the guarded value as a nested call
my %f = (
 'addi.p' => ['imm rs1 rd', "ldrd\n  rv.s\n    rs1\n  r10\n  r0\naddsi\n  0\n  G\n  r0\n  r0\nadci\n  0\n  0\n  r1\n  r1\nstrd\n  rv.s\n    rd\n  r10\n  r0", [0, 255, 1, 'imm']],
 'addi.n' => ['imm rs1 rd', "ldrd\n  rv.s\n    rs1\n  r10\n  r0\nsubsi\n  0\n  G\n  r0\n  r0\nsbci\n  0\n  0\n  r1\n  r1\nstrd\n  rv.s\n    rd\n  r10\n  r0", [1, 255, 1, "sub\n  imm\n  zero\n  a0"]],
 'li.p' => ['imm rd', "movi\n  0\n  G\n  r0\nmovi\n  0\n  0\n  r1\nstrd\n  rv.s\n    rd\n  r10\n  r0", [0, 255, 1, 'imm']],
 'li.n' => ['imm rd', "mvni\n  0\n  G\n  r0\nmvni\n  0\n  0\n  r1\nstrd\n  rv.s\n    rd\n  r10\n  r0", [0, 255, 1, "xori\n  -1\n  imm\n  a0"]],
 'ld.k' => ['imm rs1 rd', "ldr\n  rv.s\n    rs1\n  r10\n  r12\nldrd\n  G\n  r12\n  r0\nstrd\n  rv.s\n    rd\n  r10\n  r0", [-255, 255, 1, 'imm']],
 'ldword.k' => ['imm rs1 rd', "ldr\n  rv.s\n    rs1\n  r10\n  r12\nldr\n  G\n  r12\n  r0\nasri\n  31\n  r0\n  r1\nstrd\n  rv.s\n    rd\n  r10\n  r0", [-4095, 4095, 1, 'imm']],
 'lbu.k' => ['imm rs1 rd', "ldr\n  rv.s\n    rs1\n  r10\n  r12\nldrb\n  G\n  r12\n  r0\nmovi\n  0\n  0\n  r1\nstrd\n  rv.s\n    rd\n  r10\n  r0", [-4095, 4095, 1, 'imm']],
 'sd.k' => ['imm rs2 rs1', "ldr\n  rv.s\n    rs1\n  r10\n  r12\nldrd\n  rv.s\n    rs2\n  r10\n  r0\nstrd\n  G\n  r12\n  r0", [-255, 255, 1, 'imm']],
 'sb.k' => ['imm rs2 rs1', "ldr\n  rv.s\n    rs1\n  r10\n  r12\nldr\n  rv.s\n    rs2\n  r10\n  r0\nstrb\n  G\n  r12\n  r0", [-4095, 4095, 1, 'imm']],
 'slli.k' => ['shamt rs1 rd', "ldrd\n  rv.s\n    rs1\n  r10\n  r0\nlsli\n  G\n  r1\n  r1\norr.lsr\n  H\n  r0\n  r1\n  r1\nlsli\n  G\n  r0\n  r0\nstrd\n  rv.s\n    rd\n  r10\n  r0", [1, 31, 1, 'shamt']],
 'srli.k' => ['shamt rs1 rd', "ldrd\n  rv.s\n    rs1\n  r10\n  r0\nlsri\n  G\n  r0\n  r0\norr.lsl\n  H\n  r1\n  r0\n  r0\nlsri\n  G\n  r1\n  r1\nstrd\n  rv.s\n    rd\n  r10\n  r0", [1, 31, 1, 'shamt']],
);
sub guard { my ($lo, $hi, $st, $v, $ind) = @_; my $p = ' ' x $ind;
    my $vv = join('', map { "$p  $_\n" } split /\n/, $v);
    "${p}rv.in\n$p  $lo\n$p  $hi\n$p  $st\n$vv" }
for my $k (map { $_->[0] } @fits) {
    my ($params, $body, $gd) = @{ $f{$k} };
    $new .= "  rv.$k:\n" . join('', map { "    $_\n" } split / /, $params);
    for my $l (split /\n/, $body) {
        my ($sp, $w) = $l =~ /^( *)(.*)$/; my $ind = 4 + length $sp;
        if ($w eq 'G') { $new .= guard(@$gd, $ind) }
        elsif ($w eq 'H') { $new .= guard(1, 31, 1, "rv.r32\n  shamt", $ind) }
        else { $new .= ' ' x $ind . "$w\n" }
    }
}
once(\$t, "\n  rv.mv:\n", "\n" . $new . "  rv.mv:\n", 'rv.mv');
save();

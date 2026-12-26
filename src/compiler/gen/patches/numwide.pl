# numwide.pl: F-28 past 64 bits, the user's choice (b): a number past 64
# bits gets a 128-bit type (language.ff.txt, numbers: the first that fits
# of int, long, i128; in hex of int, unsigned int, long, unsigned long,
# i128, u128). parse_num kept a number's low 64 bits only: 0x10000000000000003
# was 3, an int. Now:
#   num128 reads a number's text in 128 bits: its low and high words and
#   its state, 0 when its magnitude fits 64 bits (a decimal past long among
#   them: below), 1 past them, 2 past 128 bits;
#   parse_num, for a number of 17 digits or more, notes the last one past
#   64 bits (num_ws: its text and state; its value is the low 64 bits, as
#   before, so asm reads one as it did);
#   numlit (a C literal, leafval's) through numwlit: one past 64 bits is an
#   i128 (a hex one with bit 127 set a u128), loaded into the pair by the
#   new cc_li_p of riscv64, x86_64 and aarch64 (arm's loads an i64);
#   a decimal past long that fits 64 bits (9223372036854775808 ..
#   18446744073709551615, -9223372036854775809 ..) is so too, as gcc reads one
#   (the user's choice A): an i128, on arm an unsigned long long (gcc's there),
#   loaded by arm's cc_li_p in halves; in compile time code (CC_jit) and at
#   compile time (constval) it keeps its 64 bits, as before; under a suffix
#   (UL ...) it is the suffix's, as before (numsuf);
#   gval (a global's item, through gwide): such a number alone as the item
#   of an i128 or u128 is its 16 bytes (cc_ldhi its high word; a decimal past
#   long its high word 0, or -1 when negative);
#   constval and gstore (a value at compile time, through numct): one past
#   64 bits anywhere else stops, there are no i128 values at compile time
#   (msg_i128);
#   numstop: a number past 128 bits stops on every target ("a number past
#   128 bits: N"), one past 64 bits on arm, which has no i128 ("a number
#   past 64 bits on arm: N"), one in compile time code (CC_jit) msg_i128.
# Run on ttpc.ff and on macros/<target>.ff.txt of the 4 targets (arm's
# cc_li_p stays), then make refresh. Test: progs/clit128 (and the fail
# tests clit128fail1 .. 3).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

if ($tf =~ m{macros/(riscv64|x86_64|aarch64|arm)\.ff\.txt$}) {
    my $tg = $1;
    exit 0 if $tg eq 'arm';
    my %body = (
        riscv64 => "    auipc\n      0\n      a1\n    ld\n      16\n      a1\n      a0\n    ld\n      24\n      a1\n      a1\n"
                 . "    jal\n      20\n      zero\n    dword\n      lo\n    dword\n      hi\n",
        x86_64  => "    movabsq\n      lo\n      rax\n    movabsq\n      hi\n      rdx\n",
        aarch64 => "    cc_li_big\n      lo\n      x0\n    cc_li_big\n      hi\n      x1\n",
    );
    once(\$t, "  cc_push_p:\n",
        "  comment\n    cc_li_p lo hi: a 128-bit number, its low and high words, into the pair (gen/patches/numwide.pl)\n"
        . "  cc_li_p:\n    lo\n    hi\n$body{$tg}  cc_push_p:\n", 'cc_li_p');
    save();
    exit 0;
}

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
sub msg { my ($lab, $text, $ind) = @_; (my $m = $text) =~ s/ $/\\x20/; ' ' x $ind . "$lab:\n" . ' ' x ($ind + 2) . "ascii\n" . ' ' x ($ind + 4) . "$m\n" }

# ---- parse_num: a number of 17 digits or more through numwrec (its text's start at 32 in a frame 16 bytes larger)
edit(\$t, 'parse_num', asm(4, "addi -32 sp sp\n") => asm(4, "addi -48 sp sp\n"),
    asm(4, "add a1 a0 a1\nmv a1 s6\n") => asm(4, "sd 32 a0 sp\nadd a1 a0 a1\nmv a1 s6\n"),
    "    L6:\n" . asm(6, "beq rel:L2 s5 a1\nbne rel:L2 s6 a1\nbeqz L3 s4\n") =>
    "    L6:\n" . asm(6, "beq rel:L2 s5 a1\nbne rel:L2 s6 a1\nsub s5 s6 t1\nli 17 t2\nblt rel:L7 t2 t1\nld 32 sp a1\nmv s6 t1\ncall numwrec\n")
    . "    L7:\n" . asm(6, "beqz L3 s4\n"),
    "    L4:\n" . asm(6, "ld 0 sp ra\nld 8 sp s4\nld 16 sp s5\nld 24 sp s6\naddi 32 sp sp\nret\n") =>
    "    L4:\n" . asm(6, "ld 0 sp ra\nld 8 sp s4\nld 16 sp s5\nld 24 sp s6\naddi 48 sp sp\nret\n"));

# num128 and numwrec in the top layer's overflow layer 0: (the page 0: is full), before the C layer
my $m1 = "ttpc: a number past 128 bits: ";
my $m2 = "ttpc: a number past 64 bits on arm: ";
my $page0 = cfn('num128', "the number at a1 (a2 bytes, as parse_num reads it) in 128 bits: a1 its low word, a2 its high word, a3 0 when its magnitude fits 64 bits, 1 past them, 2 past 128 bits (gen/patches/numwide.pl); a0 kept", "
    add a1 a2 a2
    li 0 t5
    lbu 0 a1 t0
    li CH_minus t1
    bne rel:N1 t1 t0
    li 1 t5
    addi 1 a1 a1
N1:
    li 0 a3
    li 0 a4
    li 0 t6
    sub a1 a2 t0
    li 3 t1
    blt rel:ND t1 t0
    lbu 0 a1 t0
    li CH_zero t1
    bne rel:ND t1 t0
    lbu 1 a1 t0
    li CH_x t1
    bne rel:ND t1 t0
    addi 2 a1 a1
NH:
    bgeu rel:NE a2 a1
    lbu 0 a1 t0
    addi -48 t0 t1
    li 10 t2
    bltu rel:NH2 t2 t1
    addi -87 t0 t1
NH2:
    srli 60 a4 t2
    or t2 t6 t6
    slli 4 a4 a4
    srli 60 a3 t2
    or t2 a4 a4
    slli 4 a3 a3
    or t1 a3 a3
    addi 1 a1 a1
    j NH
ND:
    bgeu rel:NE a2 a1
    lbu 0 a1 t0
    addi -48 t0 t0
    srli 61 a4 t1
    or t1 t6 t6
    slli 3 a4 t1
    srli 61 a3 t2
    or t2 t1 t1
    slli 3 a3 t2
    slli 1 a4 t3
    srli 63 a3 t4
    or t4 t3 t3
    slli 1 a3 t4
    add t4 t2 a3
    sltu t2 a3 t4
    add t3 t1 t3
    sltu t1 t3 t2
    or t2 t6 t6
    add t4 t3 a4
    sltu t3 a4 t2
    or t2 t6 t6
    add t0 a3 a3
    sltu t0 a3 t2
    add t2 a4 t3
    sltu a4 t3 t1
    or t1 t6 t6
    mv t3 a4
    addi 1 a1 a1
    j ND
NE:
    li 0 t1
    beqz NS1 a4
    li 1 t1
NS1:
    beqz NS2 t6
    li 2 t1
NS2:
    beqz NS3 t5
    seqz a3 t0
    li -1 t2
    xor t2 a4 a4
    add t0 a4 a4
    neg a3 a3
NS3:
    mv a3 a1
    mv a4 a2
    mv t1 a3
    ret
", 4) . cfn('numwrec', "parse_num's number at a1 (t1 its end) of 17 digits or more: past 64 bits, its text and state into num_ws; a0, a2-a7 and t3-t6 kept (gen/patches/numwide.pl)", "
    addi -80 sp sp
    sd 0 ra sp
    sd 8 a2 sp
    sd 16 a3 sp
    sd 24 a4 sp
    sd 32 t3 sp
    sd 40 t4 sp
    sd 48 t5 sp
    sd 56 t6 sp
    sd 64 a1 sp
    sub a1 t1 a2
    sd 72 a2 sp
    call num128
    beqz NR9 a3
    la num_ws t0
    ld 64 sp t1
    sd 0 t1 t0
    ld 72 sp t1
    sd 8 t1 t0
    sd 16 a3 t0
NR9:
    ld 0 sp ra
    ld 8 sp a2
    ld 16 sp a3
    ld 24 sp a4
    ld 32 sp t3
    ld 40 sp t4
    ld 48 sp t5
    ld 56 sp t6
    addi 80 sp sp
    ret
", 4);
once(\$t, "\n1:\n  comment\n    the C layer", "\n$page0" . "1:\n  comment\n    the C layer", 'page 0 layer');

# ---- the C layer's helpers, in cc: before weakfnq
my $cc = cfn('numstop', "a number past 64 bits at a3 (a4 bytes), a1 its state (num128's), a2 1 at compile time: stop past 128 bits, on arm (targ_word 4), in compile time code (CC_jit) or with a2, else return (t0 t1 only) (gen/patches/numwide.pl)", "
    li 2 t0
    beq rel:NS2 t0 a1
    la targ_word t0
    ld 0 t0 t0
    li 4 t1
    beq rel:NSA t1 t0
    la ccs t0
    ld CC_jit t0 t0
    bnez NSJ t0
    bnez NSJ a2
    ret
NS2:
    la NSM a1
    li " . length($m1) . " a2
    j die_name
NSA:
    la NSR a1
    li " . length($m2) . " a2
    j die_name
NSJ:
    la msg_i128 a1
    li 87 a2
    j die_name
", 4) . msg('NSM', $m1, 6) . msg('NSR', $m2, 6) . "      align\n        4\n"
  . cfn('numct', "after a value at compile time (constval's eval_arg, gstore's gval): a number past 64 bits read meanwhile (num_ws) stops (numstop), there is no i128 value at compile time; else a0 a1 kept (gen/patches/numwide.pl)", "
    la num_ws t0
    ld 0 t0 t1
    bnez NC1 t1
    ret
NC1:
    mv t1 a3
    ld 8 t0 a4
    ld 16 t0 a1
    li 1 a2
    j numstop
", 4)
  . cfn('numwlit', "numlit's leaf a0: a number past 64 bits is an i128 (in hex with bit 127 set a u128), loaded by cc_li_p into the pair: a0 its type;\n        so is a decimal past long that fits 64 bits (on arm an unsigned long long, as gcc), not in compile time code; else a0 0 (gen/patches/numwide.pl)", "
    enter3
    mv a0 s4
    li 0 a0
    lbu NODE_content_len s4 a2
    li 17 t1
    blt rel:NW9 t1 a2
    ld NODE_content s4 a1
    call num128
    beqz NWD a3
    mv a1 s5
    mv a2 s6
    mv a3 a1
    li 0 a2
    ld NODE_content s4 a3
    lbu NODE_content_len s4 a4
    call numstop
    la cc_lip a0
    li 2 a1
    mv s5 a2
    mv s6 a3
    li 0 a5
    call prim
    li 64 a0
    ld NODE_content s4 t0
    lbu 1 t0 t0
    li 120 t1
    bne rel:NW9 t1 t0
    bgez NW9 s6
    li 80 a0
NW9:
    leave3
NWD:
    srai 63 a1 t0
    beq rel:NW9 t0 a2
    ld NODE_content s4 t0
    lbu 0 t0 t1
    li CH_minus t2
    bne rel:NWE t2 t1
    addi 1 t0 t0
NWE:
    lbu 1 t0 t1
    li CH_x t2
    beq rel:NW9 t2 t1
    la numsuf t0
    ld 0 t0 t0
    bnez NW9 t0
    la ccs t0
    ld CC_jit t0 t0
    bnez NW9 t0
    mv a1 s5
    mv a2 s6
    la targ_word t0
    ld 0 t0 t0
    li 4 t1
    beq rel:NWA t1 t0
    la cc_lip a0
    li 2 a1
    mv s5 a2
    mv s6 a3
    li 0 a5
    call prim
    li 64 a0
    leave3
NWA:
    la cc_lip a0
    li 2 a1
    slli 32 s5 a2
    srli 32 a2 a2
    srli 32 s5 a3
    li 0 a5
    call prim
    li 88 a0
    leave3
", 4)
  . cfn('gwide', "gval's leaf a0, the item of a global of type a1: a number past 64 bits or a decimal past long as an i128's or u128's item is its 16 bytes, a0 its low word, cc_ldhi its high word, a1 1; else a1 0 (gen/patches/numwide.pl)", "
    enter1
    mv a0 s4
    li 16 t0
    or t0 a1 t0
    li 80 t1
    bne rel:GW0 t1 t0
    lbu NODE_children_len s4 t0
    bnez GW0 t0
    lbu NODE_content_len s4 a2
    li 17 t1
    blt rel:GW0 t1 a2
    ld NODE_content s4 a1
    call num128
    beqz GWD a3
    mv a1 t3
    mv a2 t4
    mv a3 a1
    li 0 a2
    ld NODE_content s4 a3
    lbu NODE_content_len s4 a4
    call numstop
GWS:
    la cc_ldhi t0
    sd 0 t4 t0
    li 1 t1
    sd 8 t1 t0
    mv t3 a0
    li 1 a1
    leave1
GW0:
    li 0 a1
    leave1
GWD:
    srai 63 a1 t0
    beq rel:GW0 t0 a2
    ld NODE_content s4 t0
    lbu 0 t0 t1
    li CH_minus t2
    bne rel:GWE t2 t1
    addi 1 t0 t0
GWE:
    lbu 1 t0 t1
    li CH_x t2
    beq rel:GW0 t2 t1
    mv a1 t3
    mv a2 t4
    j GWS
", 4);
once(\$t, "    weakfnq:\n", "$cc    weakfnq:\n", 'weakfnq');

# ---- numlit: numwlit first
edit(\$t, 'cc/numlit', "      numlit:\n" . asm(8, "enter3\nmv a0 s5\nmv a1 s4\n") =>
    "      numlit:\n" . asm(8, "enter3\nmv a0 s5\nmv a1 s4\nmv s4 a0\ncall numwlit\nmv a0 s6\nbnez L9 a0\n"));

# ---- gval: an i128's item past 64 bits; constval and gstore: none at compile time
edit(\$t, 'cc/gval', "        L30:\n" . asm(10, "mv s5 a0\ncall constval\n") =>
    "        L30:\n" . asm(10, "mv s5 a0\nmv s7 a1\ncall gwide\nbnez LQG a1\nmv s5 a0\ncall constval\n"));
edit(\$t, 'cc/constval', asm(10, "call cleafchk\nli 0 a0\nmv s4 a1\nli 1 a2\ncall eval_arg\n") =>
    asm(10, "call cleafchk\nla num_ws t0\nsd 0 zero t0\nli 0 a0\nmv s4 a1\nli 1 a2\ncall eval_arg\ncall numct\n"));
edit(\$t, 'cc/gstore', asm(8, "call pgsign\ncall gval\n") =>
    asm(8, "call pgsign\nla num_ws t0\nsd 0 zero t0\ncall gval\ncall numct\n"));

# ---- num_ws: the last number past 64 bits parse_num read (text, length, state)
once(\$t, "\n  mem_end:\n", "\n  num_ws:\n    reserve\n      24\n  mem_end:\n", 'num_ws');

# ---- numsuf: 1 while a suffix's number (UL / 18446744073709551615) is compiled: a decimal past long there keeps its 64 bits, the suffix types it
edit(\$t, 'cc/unary', asm(10, "call sufty\nmv a0 s6\ncall unary\nj UV\n") =>
    asm(10, "call sufty\nmv a0 s6\nla numsuf t0\nli 1 t1\nsd 0 t1 t0\ncall unary\nla numsuf t0\nsd 0 zero t0\nj UV\n"));
once(\$t, "\n  mem_end:\n", "\n  numsuf:\n    reserve\n      8\n  mem_end:\n", 'numsuf');
save();

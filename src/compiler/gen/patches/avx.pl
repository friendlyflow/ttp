# avx.pl: the words avx and avx512 (the user's choice, 2026-12-20): first
# under a function's name, before its type, as base pcs, on a definition or
# a declaration (skipped on a function type, where they change nothing),
#
#   f:
#     avx
#     int
#     x:
#       vector / int / 8
#
# C's code compiled for AVX (-mavx, #pragma GCC target ("avx"), the
# attribute target ("avx")): on x86_64 a vector of 32 bytes is passed and
# returned in a ymm register, as gcc does there, not in memory (vecabi.pl);
# avx512 (-mavx512f) a vector of 64 bytes in a zmm register too. Elsewhere
# the words change nothing. As gcc's, a function's own mark is that of its
# parameters and result, and its calls pass and take their vectors by it,
# the caller's (gcc's code calls by its own ISA, through a pointer too).
#
# The mark is read where base pcs is: tlskip skips it; defkw, bprun
# (typerun) look past it; KW_avx 67 and KW_avx512 68 follow KW_basepcs, so
# the three are one range. fnbody's mkskip sets x64_avx, the function's
# own mark, the one x64class and x64resclass read (its
# parameters and its result: x64pplan, x64pparam, x64retf; its calls:
# x64call). isvafn, at a call (call, index), keeps the callee's mark in
# x64_cmark (a direct call's definition's), for x64vasm.
# Classes: 11 a vector in ymm (one SSE register: rdi.. and xmm0..7 counted
# as before), 12 in zmm; past xmm7 on the stack as in memory. A callee's
# ymm/zmm parameters are kept below SP at its start (cc_x64_savey,
# cc_x64_savez: 8 registers, 32 or 64 bytes each, abi_ysave its depth), as
# xmm ones are in cc_x64_save. A direct call that passes or returns a
# vector of more than 16 bytes stops where the two marks would pass it
# differently (vcls: 32 bytes in a register under avx or avx512, 64 under
# avx512 only), and for an asm function without a mark (x64vasm). A call
# with a vector (or struct) of an alignment of 32 or 64 on the stack aligns
# its arguments' area so at run time (cc_x64_realign, as gcc's caller does:
# its AVX callee reads such a vector with vmovdqa). With
# avxdefs in ttpc.defs.ff (T=ttpc.defs.ff) and the primitives in
# macros/x86_64.ff.txt (T=macros/x86_64.ff.txt). Test: progs/abi's avx
# case (gcc -mavx), progs/cavx, progs/cavxfail.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub E { my ($fn, $ind, @p) = @_; edit(\$t, $fn, map { asm($ind, $_) } @p) }

if ($t =~ /^ttpc:\n/m) {
    once(\$t, "  KW_basepcs:\n    addi\n      66\n      zero\n      a0\n",
        "  KW_basepcs:\n    addi\n      66\n      zero\n      a0\n  KW_avx:\n    addi\n      67\n      zero\n      a0\n  KW_avx512:\n    addi\n      68\n      zero\n      a0\n", 'KW_avx');
    save();
    exit;
}

if ($t =~ /^  cc_x64_resv:\n/m) {
    # the primitives: vmovdqu (VEX.256.F3.0F 6F / 7F) and vmovdqu64
    # (EVEX.512.F3.0F.W1 6F / 7F), their address a base and a disp32
    my $vex = sub { my ($op, $reg, $base, $disp, $i) = @_; $i //= '    ';
        "${i}byte\n$i  0xc4\n${i}vex3.1\n$i  $reg\n$i  0\n$i  $base\n$i  1\n${i}vex3.2\n$i  0\n$i  0\n$i  1\n$i  2\n${i}byte\n$i  $op\n${i}modrm.base\n$i  $base\n$i  $reg\n${i}word\n$i  $disp\n" };
    my $evex = sub { my ($op, $reg, $base, $disp, $i) = @_; $i //= '    ';
        "${i}byte\n$i  0x62\n${i}evex.0\n$i  $reg\n$i  0\n$i  $base\n$i  $reg\n$i  1\n${i}evex.1\n$i  1\n$i  0\n$i  2\n${i}evex.2\n$i  0\n$i  2\n$i  0\n$i  0\n${i}byte\n$i  $op\n${i}modrm.base\n$i  $base\n$i  $reg\n${i}word\n$i  $disp\n" };
    my $p = "  comment\n"
        . "    avx (avx.pl): cc_x64_ldy r s, cc_x64_ldz r s: ymm r, zmm r = the 32, the 64 bytes at the address at SP + s (an argument); cc_x64_rsty, cc_x64_rstz: ymm0's, zmm0's bytes stored at r11 (a result);\n"
        . "    cc_x64_rety, cc_x64_retz: ymm0, zmm0 = the bytes at V; cc_x64_savey, cc_x64_savez: ymm0..ymm7 (256 bytes), zmm0..zmm7 (512) kept below SP, 32 or 64 apart (the parameters).\n"
        . "    cc_x64_realign k n: SP rounded down by the mask k (-32, -64) and the n words at SP before moved there (a call's arguments, a vector of that alignment on the stack; rsi rdi rcx r11).\n";
    $p .= "  cc_x64_ldy:\n    r\n    s\n    movq.m\n      s\n      rsp\n      r11\n" . $vex->('0x6f', 'r', 'r11', 0);
    $p .= "  cc_x64_ldz:\n    r\n    s\n    movq.m\n      s\n      rsp\n      r11\n" . $evex->('0x6f', 'r', 'r11', 0);
    $p .= "  cc_x64_rsty:\n" . $vex->('0x7f', 'xmm0', 'r11', 0);
    $p .= "  cc_x64_rstz:\n" . $evex->('0x7f', 'xmm0', 'r11', 0);
    $p .= "  cc_x64_rety:\n" . $vex->('0x6f', 'xmm0', 'rax', 0);
    $p .= "  cc_x64_retz:\n" . $evex->('0x6f', 'xmm0', 'rax', 0);
    $p .= "  cc_x64_savey:\n    subq.i\n      256\n      rsp\n" . join('', map { $vex->('0x7f', "xmm$_", 'rsp', 32 * $_) } 0 .. 7);
    $p .= "  cc_x64_savez:\n    subq.i\n      512\n      rsp\n" . join('', map { $evex->('0x7f', "xmm$_", 'rsp', 64 * $_) } 0 .. 7);
    $p .= "  cc_x64_realign:\n    k\n    n\n    movq\n      rsp\n      r11\n    andq.i\n      k\n      rsp\n    movq\n      r11\n      rsi\n    movq\n      rsp\n      rdi\n    movq.i\n      n\n      rcx\n    rep\n    movsq\n";
    once(\$t, "  cc_x64_resv:\n    movq\n      r11\n      rax\n", "  cc_x64_resv:\n    movq\n      r11\n      rax\n$p", 'cc_x64_ldy');
    save();
    exit;
}

# the words, after base pcs
once(\$t, "      set debug\\x00set optimise\\x00set jobs\\x00base pcs\\x00\\x00\n", "      set debug\\x00set optimise\\x00set jobs\\x00base pcs\\x00avx\\x00avx512\\x00\\x00\n", 'KW_avx');

# the globals (layer 4, bss) and the primitives' names (a64p's, seq's: code's group 0:, before talign)
once(\$t, "  abi_vq:\n", "  x64_avx:\n    reserve\n      8\n  x64_cmark:\n    reserve\n      8\n  abi_ysave:\n    reserve\n      8\n  abi_vq:\n", 'x64_avx');
once(\$t, "      talign:\n", join('', map { my ($n, $z) = @$_; my $a = $z ? "\\x00cc_x64_$n" : "cc_x64_$n"; my $l = ($z ? 1 : 0) + length("cc_x64_$n");
    "      x64n_$n:\n        ascii\n          $a" . ("\\x00" x (16 - $l)) . "\n" } ['ldy', 0], ['ldz', 0], ['rsty', 1], ['rstz', 1], ['rety', 1], ['retz', 1], ['savey', 1], ['savez', 1], ['realign', 0]) . "      talign:\n", 'x64n_ldy');

# tlskip: the three words skipped as weak is
E('tlskip', 8, "
    li KW_basepcs t0
    bne rel:L9 t0 a0
", "
    li KW_basepcs t0
    sub t0 a0 t0
    li 3 t1
    bgeu rel:L9 t1 t0
");
# defkw: the keyword of the node after any of them
E('defkw', 8, "
    call kwof
    li KW_basepcs t0
    bne rel:L9 t0 a0
", "
    call kwof
    li KW_basepcs t0
    sub t0 a0 t1
    li 3 t0
    bgeu rel:L9 t0 t1
");
# bprun: a function type's run past any of them (base pcs 8 bytes, avx 3, avx512 6)
{
    my ($from, $to) = find(\$t, 'bprun');
    substr($t, $from, $to - $from) = fn('bprun', "
    bgeu rel:L8 a1 a0
    ld 0 a0 t0
    lbu NODE_content_len t0 t1
    li 8 t2
    beq rel:L1 t2 t1
    li 3 t2
    beq rel:L1 t2 t1
    li 6 t2
    bne rel:L8 t2 t1
L1:
    lbu NODE_children_len t0 t1
    bnez L8 t1
    enter2
    mv a0 s4
    mv a1 s5
    mv t0 a0
    call kwof
    li KW_basepcs t0
    sub t0 a0 t0
    li 3 t1
    bgeu rel:L9 t1 t0
    addi 8 s4 s4
    bgeu rel:L9 s5 s4
    ld 0 s4 a0
    lbu NODE_children_len a0 t1
    bnez L9 t1
    call kwof
    li KW_function t0
    bne rel:L9 t0 a0
    addi 8 s4 s4
L9:
    mv s4 a0
    mv s5 a1
    leave2
L8:
    ret
", 6);
}
# isvafn: the callee's mark (0, avx 1, avx512 2) kept in x64_cmark
E('isvafn', 8, "
    ld NODE_children s4 s6
", "
    ld NODE_children s4 s6
    la x64_cmark t0
    sd 0 zero t0
");
E('isvafn', 10, "
    call kwof
    li KW_dots t0
    li 1 t1
", "
    call kwof
    li KW_avx t0
    li 1 t1
    beq rel:LM t0 a0
    li KW_avx512 t0
    li 2 t1
    beq rel:LM t0 a0
    li KW_dots t0
    li 1 t1
");
E('isvafn', 8, "
L9:
    leave3
", "
L9:
    leave3
LM:
    la x64_cmark t0
    sd 0 t1 t0
    j L2
");
# fnbody: the definition's own mark (mkskip: bpskip's skip for the three)
E('fnbody', 8, "
    ld 0 s6 a0
    call bpskip
    add a0 s6 s6
", "
    ld 0 s6 a0
    call mkskip
    add a0 s6 s6
");
once(\$t, "      bpskip:\n", fn('mkskip', "
    enter2
    li 0 s4
    li 0 s5
    lbu NODE_children_len a0 t0
    bnez L1 t0
    call kwof
    li KW_basepcs t0
    sub t0 a0 t0
    li 3 t1
    bgeu rel:L1 t1 t0
    li 8 s4
    mv t0 s5
L1:
    la x64_avx t0
    sd 0 s5 t0
    mv s4 a0
    leave2
", 6) . "      bpskip:\n", 'mkskip');
# vcls: a0 a vector's size, a1 a mark -> a0 1 where it goes in a register (32 bytes under avx or avx512, 64 under avx512)
once(\$t, "      talign:\n", fn('vcls', "
    li 32 t0
    bne rel:L1 t0 a0
    seqz a1 a0
    seqz a0 a0
    ret
L1:
    li 64 t0
    bne rel:L9 t0 a0
    addi -2 a1 a0
    seqz a0 a0
    ret
L9:
    li 0 a0
    ret
", 6) . "      talign:\n", 'vcls');
# x64class: a vector of more than 16 bytes in a register by the mark: class 11 ymm, 12 zmm, one SSE register; past them in memory (LS)
E('x64class', 8, "
LVX:
    mv s5 a0
    call tsize
    li 16 t0
    blt rel:LS a0 t0
", "
LVX:
    mv s5 a0
    call tsize
    li 16 t0
    bge rel:LQ a0 t0
    la x64_avx t1
    ld 0 t1 a1
    call vcls
    beqz LS a0
    mv s5 a0
    call tsize
    srli 5 a0 s6
    addi 10 s6 s6
    ld 8 s4 t0
    li 8 t1
    bge rel:LS t1 t0
    addi 1 t0 t1
    sd 8 t1 s4
    mv s6 a0
    mv t0 a1
    li 0 a2
    leave8
");
# x64resclass: the result in ymm0 (11), zmm0 (12)
E('x64resclass', 8, "
LVM:
    li 6 a0
    li 0 a1
    leave1
", "
LVM:
    la x64_avx t1
    ld 0 t1 a1
    call vcls
    beqz LVM2 a0
    mv s4 a0
    call tsize
    srli 5 a0 a0
    addi 10 a0 a0
    li 0 a1
    leave1
LVM2:
    li 6 a0
    li 0 a1
    leave1
");
# x64pplan: a parameter in ymm / zmm (s10) keeps ymm0..7 (zmm0..7 under avx512) below SP, at abi_ysave
E('x64pplan', 8, "
    enter8
    mv a0 s4
    mv a1 s5
", "
    enter8
    mv a0 s4
    mv a1 s5
    li 0 s10
");
E('x64pplan', 8, "
L4:
    li 2 t0
    beq rel:L41 t0 a0
", "
L4:
    li 11 t0
    beq rel:L4Y t0 a0
    li 12 t0
    beq rel:L4Y t0 a0
    li 2 t0
    beq rel:L41 t0 a0
");
E('x64pplan', 8, "
L9:
    leave8
", "
L9:
    beqz LYE s10
    la x64n_savey a0
    li 32 t1
    la x64_avx t2
    ld 0 t2 t2
    li 2 t3
    bne rel:LY1 t3 t2
    la x64n_savez a0
    li 64 t1
LY1:
    call pushpop
    la ccs t0
    ld CC_depth t0 t1
    la abi_ysave t0
    sd 0 t1 t0
LYE:
    leave8
L4Y:
    li 1 s10
    j L42
");
# x64pparam: such a parameter is at FP - abi_ysave + 32 (64) * its register
E('x64pparam', 8, "
L5:
    li 5 t0
    bne rel:L6 t0 s6
", "
L5:
    addi -11 s6 t0
    li 2 t1
    bgeu rel:L5Q t1 t0
    la x64_avx t1
    ld 0 t1 t1
    addi 4 t1 t1
    sll t1 s7 t0
    la abi_ysave t1
    ld 0 t1 t1
    sub t0 t1 a0
    j LA
L5Q:
    li 5 t0
    bne rel:L6 t0 s6
");
# x64put1: the argument's register loaded from its address (cc_x64_ldy r s, cc_x64_ldz r s)
E('x64put1', 10, "
    li 5 t0
    la x64n_ldq a0
    bne rel:L3 t0 s4
", "
    li 11 t0
    la x64n_ldy a0
    beq rel:L21 t0 s4
    li 12 t0
    la x64n_ldz a0
    beq rel:L21 t0 s4
    li 5 t0
    la x64n_ldq a0
    bne rel:L3 t0 s4
");
# x64res: the result stored from ymm0 / zmm0 into its room
edit(\$t, 'x64res', asm(10, "
    li 8 t0
    bne rel:L5 t0 s4
    la x64n_rstq a0
    call seq
    j L8
") => asm(10, "
    li 11 t0
    la x64n_rsty a0
    beq rel:LTY t0 s4
    li 12 t0
    la x64n_rstz a0
    beq rel:LTY t0 s4
    li 8 t0
    bne rel:L5 t0 s4
    la x64n_rstq a0
") . asm(8, "
LTY:
    call seq
    j L8
"));
# x64retf: the function's result loaded into ymm0 / zmm0
E('x64retf', 8, "
    li 8 t0
    la x64n_retq a0
    beq rel:L7 t0 s5
", "
    li 8 t0
    la x64n_retq a0
    beq rel:L7 t0 s5
    li 11 t0
    la x64n_rety a0
    beq rel:L7 t0 s5
    li 12 t0
    la x64n_retz a0
    beq rel:L7 t0 s5
");
# x64call: the callee's mark (isvafn's) to x64vasm, with its result's type
E('x64call', 8, "
    sd 56 a5 sp
    mv s5 a0
    call x64vasm
", "
    sd 56 a5 sp
    la x64_cmark t0
    ld 0 t0 a2
    sd 0 zero t0
    mv s5 a0
    ld 56 sp a1
    call x64vasm
");
# x64vasm: a0 a direct call's definition, a1 its result's type, a2 its mark: its vectors of more than 16 bytes (its
# arguments, its result) stop for an asm function without a mark (VM), for marks that pass one differently (VX)
my $vm = "ttpc: a vector of more than 16 bytes goes in memory (gcc's ABI without -mavx), an asm function may want it in a ymm register (mark it avx): no direct call of ";
my $vx = "ttpc: a vector of more than 16 bytes, the caller's avx mark and the callee's pass it differently (gcc's -mavx and its default): no direct call of ";
{
    my ($from, $to) = find(\$t, 'x64vasm');
    my ($em, $ex) = map { (my $e = $_) =~ s/ $/\\x20/; $e } $vm, $vx;
    substr($t, $from, $to - $from) = fn('x64vasm', "
    enter8
    mv a0 s4
    mv a1 s8
    mv a2 s11
    beqz L9 a0
    call defkw
    li 0 s7
    li KW_asm t0
    bne rel:L0 t0 a0
    seqz s11 s7
L0:
    la pair_args t0
    ld 0 t0 s5
    li -1 s6
L1:
    bge rel:L9 s5 s6
    mv s8 a0
    bltz L2 s6
    la abi_types t0
    slli 3 s6 t1
    add t1 t0 t0
    ld 0 t0 a0
L2:
    addi 1 s6 s6
    call vecsz
    li 16 t0
    bge rel:L1 a0 t0
    la VM a1
    li " . length($vm) . " a2
    bnez LD s7
    mv a0 s9
    mv s11 a1
    call vcls
    mv a0 s10
    mv s9 a0
    la x64_avx t0
    ld 0 t0 a1
    call vcls
    beq rel:L1 a0 s10
    la VX a1
    li " . length($vx) . " a2
LD:
    mv s4 a0
    ld NODE_content a0 a3
    lbu NODE_content_len a0 a4
    add a4 a3 t0
    lbu -1 t0 t0
    addi -58 t0 t0
    seqz t0 t0
    sub t0 a4 a4
    j die_name
L9:
    leave8
", 6) . "        VM:\n          ascii\n            $em\n          align\n            4\n        VX:\n          ascii\n            $ex\n          align\n            4\n";
}
# x64call: a vector (or struct) of an alignment of 32 or 64 on the stack: the arguments' area aligned to it at run time, as gcc's
# caller does (andq; gcc's AVX callee reads such a vector with vmovdqa): cc_x64_realign, its words those the call pops (its
# arguments, their values, the area), then SP from FP after the call (syncsp; 96(sp) the mask)
once(\$t, "      talign:\n", fn('x64stal', "
    enter5
    mv a0 s4
    mv a1 s5
    li 0 s6
    li 0 s7
L1:
    bge rel:L9 s5 s6
    slli 5 s6 t0
    add t0 s4 t0
    ld 112 t0 t1
    addi 1 s6 s6
    li 8 t2
    bne rel:L1 t2 t1
    ld 128 t0 a0
    call talign
    bge rel:L1 a0 s7
    mv a0 s7
    j L1
L9:
    li 16 t0
    li 0 a0
    bge rel:L8 s7 t0
    mv s7 a0
    li 64 t0
    bge rel:L8 a0 t0
    li 64 a0
L8:
    leave5
", 6) . "      talign:\n", 'x64stal');
E('x64call', 8, "
    sd 24 zero sp
    mv a5 a0
", "
    sd 24 zero sp
    sd 96 zero sp
    mv a5 a0
");
E('x64call', 8, "
L7:
    li 0 s9
", "
L7:
    mv sp a0
    mv s8 a1
    call x64stal
    sd 96 a0 sp
    beqz L7A a0
    neg a0 a2
    ld 88 sp t0
    add s4 t0 t0
    srli 3 s10 t1
    add t1 t0 a3
    la x64n_realign a0
    li 2 a1
    call a64p
L7A:
    li 0 s9
");
E('x64call', 10, "
    srli 12 a1 t0
    bnez LE t0
", "
    ld 96 sp t0
    bnez LE t0
    srli 12 a1 t0
    bnez LE t0
");
save();

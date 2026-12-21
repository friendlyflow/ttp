# optpc.pl: -O, arm's branch on a compare of a pair with a small constant
# (lane S4), after optdv.pl; run with T=macros/arm.ff.txt (then make
# refresh), then on ttpc.ff.
#
#   On arm x != 1 of an i64 or u64 x is L the pair (cc_ldfpl_p ...), cc_li
#   1 into V and cc_ext_p (the int widened: asr r1, r0, #31), then the
#   compare's branch (cc_jne_p target, optcp.pl): ldr, ldr, movw r0, #1,
#   asr, cmp lr, r1, cmpeq ip, r0, bne (headers under qemu: 2.2% of arm's
#   instructions are that movw, as many that asr). Stage E (optbj.pl) now
#   holds, on arm (targ_abi 1), a cc_li_pos into V of 0..255 (state 6),
#   then a cc_ext_p (7); a condition's pair jump after them (cc_j<cond>_p,
#   optecj's condition 1..10 and suffix _p) is cc_j<cond>_pc k target
#   (macros/arm.ff.txt, made from cc_<cond>_p: the flags of L against k,
#   high word 0: cmp lr, #0, cmpeq ip, #k; subs, sbcs; rsbs, rscs), and it
#   goes through stage E as such (optecj takes the suffix _pc: a jump over
#   a cc_jmp is the other condition's). V is not k after it: nothing reads
#   V after a condition's jump (optcp.pl's jumps leave it the right
#   operand, not the condition). Anything else, or a flush, emits what is
#   held as it was (optpcf), then goes on. optpc_v: +0 the li (a0..a5), +48
#   the cc_ext_p.
#
# The decisions depend only on the primitives' names, li's values and the
# target, the same in both passes. Not inside compile time. Without -O every
# byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my @cond = qw(eq ne lt ge gt le ltu geu gtu leu);   # optecj's 1..10

# ---- the macros (T=macros/arm.ff.txt; the other targets have no pairs)
if ($tf =~ m{macros/} && $tf =~ m{(?:^|/)(\w+)\.ff\.txt$}) {
    exit unless $1 eq 'arm';
    die "optpc: $tf has cc_jlt_pc already\n" if $t =~ /^  cc_jlt_pc:$/m;
    my %imm = ("cmp\n      r1\n      lr\n" => "cmpi\n      0\n      0\n      lr\n",
        "cmp.if\n      cond.eq\n      r0\n      r12\n" => "cmpi.if\n      cond.eq\n      0\n      k\n      r12\n",
        "subs\n      r0\n      r12\n      r2\n" => "subsi\n      0\n      k\n      r12\n      r2\n",
        "sbcs\n      r1\n      lr\n      r2\n" => "sbcsi\n      0\n      0\n      lr\n      r2\n",
        "subs\n      r12\n      r0\n      r2\n" => "rsbsi\n      0\n      k\n      r12\n      r2\n",
        "sbcs\n      lr\n      r1\n      r2\n" => "rscsi\n      0\n      0\n      lr\n      r2\n");
    my $m = '';
    for my $c (@cond) {
        $t =~ /^  cc_j${c}_p:\n    target\n((?:    .*\n|      .*\n)+?)(    b\w+\n      arel\n        target\n)(?=  \S|\S)/m
            or die "optpc: cc_j${c}_p is not optcp.pl's (optcp.pl first)\n";
        my ($flags, $br) = ($1, $2);
        my @i = $flags =~ /(    \S+\n(?:      .*\n)*)/g;
        my $f = join '', map { my $k = substr($_, 4); $imm{$k} // die "optpc: cc_j${c}_p: $k" ; "    $imm{$k}" } @i;
        $m .= "  cc_j${c}_pc:\n    k\n    target\n$f$br";
    }
    my $c = "    cc_jeq_pc ... cc_jgeu_pc k target (optpc.pl): to target if L <cond> k, L a pair, k 0..255 (its high word 0), as cc_li_pos k, cc_ext_p and cc_j<cond>_p do (V is not k after it).\n";
    $t =~ s{^(opt:\n  comment\n(?:    .*\n)+)}{$1$c}m or die "optpc: no opt group comment in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$m/m or die "optpc: no opt: group in $tf\n";
    save();
    exit;
}
{
    open my $h, '<', "macros/arm.ff.txt" or die "optpc: macros/arm.ff.txt: $!\n";
    local $/; my $s = <$h>;
    $s =~ /^  cc_jlt_pc:\n/m or die "optpc: macros/arm.ff.txt has no cc_jlt_pc (T=macros/arm.ff.txt first)\n";
}
{ my ($fa, $ta) = find(\$t, "opte"); die "optpc: opte has EP labels\n" if substr($t, $fa, $ta - $fa) =~ /^ +EP\w*:$/m; my ($fb, $tb) = find(\$t, "optefx"); die "optpc: optefx has FP0\n" if substr($t, $fb, $tb - $fb) =~ /^ +FP0:$/m }

# (optreg.pl's or_names: appended at its end, at its offset; optx_tab has no room)
sub names_add {
    my ($asc) = @_;
    $t =~ /^  or_names:\n((?:    ascii\n      .*\n)+)/m or die "optpc: no or_names\n";
    my ($end, $body) = ($+[1], $1);
    my $off = 0;
    for my $l ($body =~ /^      (.*)$/mg) { (my $b = $l) =~ s/\\(?:\\|n|x[0-9a-fA-F]{2})/X/g; $off += length $b }
    substr($t, $end, 0) = $asc;
    $off;
}
# the names: cc_ext_p, then cc_j<cond>_pc, 12 bytes each, by condition 1..10
my $nb = join '', map { $_ . ('\x00' x (12 - length)) } 'cc_ext_p', map { "cc_j${_}_pc" } @cond;
my $no = names_add("    ascii\n      $nb\n");
my $la = sub { my ($o, $r) = @_; "la or_names $r\nli32 $o t3\nadd t3 $r $r" };

# ---- the variable
once(\$t, "  opte_v:\n    reserve\n      512\n", "  opte_v:\n    reserve\n      512\n  optpc_v:\n    reserve\n      96\n", 'opte_v');

# ---- opte: states 6 and 7 (EP), an li into V of 0..255 starts them at state 0 (E1)
edit(\$t, 'opte', asm(8, "
    la opte_v t0
    ld 0 t0 t1
    beqz E1 t1
    li 3 t2
    bne rel:E3 t2 t1
"), asm(8, "
    la opte_v t0
    ld 0 t0 t1
    beqz E1 t1
    li 6 t2
    bge rel:EP t2 t1
    li 3 t2
    bne rel:E3 t2 t1
"), asm(8, "
    E1:
    mv s4 a0
    call optdssp
    beqz ES3 a0
"), asm(8, "
    E1:
    la targ_abi t0
    ld 0 t0 t0
    li 1 t1
    bne rel:EP0 t1 t0
    beqz EP0 s9
    li 255 t1
    bltu rel:EP0 s6 t1
    mv s4 a0
    la opt_lipos a2
    call cstreq
    beqz EP0 a0
    mv s9 a0
    la opt_v a2
    call cstreq
    beqz EP0 a0
    la optpc_v t0
    sd 0 s4 t0
    sd 8 s5 t0
    sd 16 s6 t0
    sd 24 s7 t0
    sd 32 s8 t0
    sd 40 s9 t0
    la opte_v t0
    li 6 t1
    sd 0 t1 t0
    li 1 t1
    la opt_held t0
    sd 0 t1 t0
    li 1 t0
    leave8
    EP0:
    mv s4 a0
    call optdssp
    beqz ES3 a0
"), asm(8, "
    E9:
    li 0 t0
    leave8
"), asm(8, "
    E9:
    li 0 t0
    leave8
    EP:
    li 6 t2
    bne rel:EP7 t2 t1
    bnez EPF s5
    mv s4 a0
    @{[ $la->($no, 'a2') ]}
    call cstreq
    beqz EPF a0
    la optpc_v t0
    sd 48 s4 t0
    sd 56 s5 t0
    sd 64 s6 t0
    sd 72 s7 t0
    sd 80 s8 t0
    sd 88 s9 t0
    la opte_v t0
    li 7 t1
    sd 0 t1 t0
    li 1 t0
    leave8
    EP7:
    li 1 t1
    bne rel:EPF t1 s5
    mv s4 a0
    call optecj
    beqz EPF a0
    li 10 t1
    blt rel:EPF a0 t1
    lbu 0 a1 t0
    li 95 t1
    bne rel:EPF t1 t0
    lbu 1 a1 t0
    li 112 t1
    bne rel:EPF t1 t0
    lbu 2 a1 t0
    bnez EPF t0
    slli 2 a0 t1
    slli 3 a0 t2
    add t1 t2 t1
    @{[ $la->($no, 'a0') ]}
    add t1 a0 a0
    la opte_v t0
    sd 0 zero t0
    li 2 a1
    la optpc_v t0
    ld 16 t0 a2
    mv s6 a3
    li 0 a4
    li 0 a5
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    mv a4 s8
    mv a5 s9
    call opte
    bnez EP9 t0
    mv s4 a0
    mv s5 a1
    mv s6 a2
    mv s7 a3
    mv s8 a4
    mv s9 a5
    call opteem
    EP9:
    li 1 t0
    leave8
    EPF:
    call optpcf
    mv s4 a0
    mv s5 a1
    mv s6 a2
    mv s7 a3
    mv s8 a4
    mv s9 a5
    j E1
"));

# ---- optefx (a flush, and E2): states 6 and 7 emit what they hold
edit(\$t, 'optefx', asm(8, "
    la opte_v t0
    ld 0 t0 s4
    beqz F9 s4
"), asm(8, "
    la opte_v t0
    ld 0 t0 s4
    beqz F9 s4
    li 6 t1
    blt rel:FP0 t1 s4
    call optpcf
    leave2
    FP0:
"));

# ---- optecj: the suffix _pc too (after a compare's condition)
edit(\$t, 'optecj', asm(8, "
    SA:
    li 95 t1
    bne rel:SA1 t1 t0
    lbu 1 a1 t0
    li 112 t1
    bne rel:C0 t1 t0
    lbu 2 a1 t0
    bnez C0 t0
    j OK
"), asm(8, "
    SA:
    li 95 t1
    bne rel:SA1 t1 t0
    lbu 1 a1 t0
    li 112 t1
    bne rel:C0 t1 t0
    lbu 2 a1 t0
    beqz OK t0
    li 99 t1
    bne rel:C0 t1 t0
    lbu 3 a1 t0
    bnez C0 t0
    j OK
"));

# ---- the function
my $f = fn('optpcf', "
    la opte_v t0
    ld 0 t0 t1
    li 6 t2
    blt rel:PF9 t2 t1
    addi -16 sp sp
    sd 0 ra sp
    sd 8 t1 sp
    sd 0 zero t0
    la optpc_v t0
    ld 0 t0 a0
    ld 8 t0 a1
    ld 16 t0 a2
    ld 24 t0 a3
    ld 32 t0 a4
    ld 40 t0 a5
    call opteem
    ld 8 sp t1
    li 7 t2
    bne rel:PF8 t2 t1
    la optpc_v t0
    ld 48 t0 a0
    ld 56 t0 a1
    ld 64 t0 a2
    ld 72 t0 a3
    ld 80 t0 a4
    ld 88 t0 a5
    call opteem
    PF8:
    ld 0 sp ra
    addi 16 sp sp
    PF9:
    ret
", 6);
$f =~ s/^(      optpcf:\n)/$1        comment\n          what stage E's states 6 and 7 hold (optpc_v: an li into V, a cc_ext_p) emitted as it was, state 0 (optpc.pl)\n/m;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
$t =~ s/^(      opte:\n        comment\n          .*\n)/$1          on arm states 6 and 7: an li into V of 0..255 and a cc_ext_p held, a pair's jump after them cc_j<cond>_pc k (optpc.pl)\n/m or die "optpc: opte's comment\n";
save();

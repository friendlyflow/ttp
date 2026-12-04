# optldl.pl: -O on x86_64, two more of stage C (lane S3, after optpush.pl);
# run with T=macros/x86_64.ff.txt (then make refresh), then on ttpc.ff.
#
#   x < y of two locals in registers was cc_ldr x, cc_setreg cc_l, cc_ldr y
#   (mov rbx,rax; mov rax,r10; mov r12,rax). Stage C holds a cc_ldr_X r
#   (state 70) and cc_setreg cc_l after it (71); a cc_ldr_* or cc_ldfp_*
#   after them (each sets V, reading neither V nor L) makes them cc_ldrl_X
#   r: L = register r as cc_ldr_X reads it (movq r,r10), V set by the next
#   one; anything else gets the cc_ldr as it was and cc_setreg through stage
#   C again (optimm.pl's x + 5 holds it), a flush both as they were.
#
#   p - q of two char pointers was L - V divided by 1 (li 1 into X,
#   cc_ptrdiff: push rdx, cqo, idiv, pop rdx: an idiv each time). Stage C's
#   state 40 (optidx.pl: li k into X, k 1 2 4 8) with cc_ptrdiff after it is
#   cc_ptrd1 (k 1: L - V) or cc_ptrdp k-1 n (k 2^n: L - V, plus k - 1 where
#   it is negative, shifted right by n: idiv's quotient, toward zero, for
#   every value). X is not k after them (optxcheck.pl knows them).
#
# The decisions depend only on the primitives' names and arguments, the same
# in both passes. Not inside compile time. Without -O every byte is as
# before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my @tx = qw(i8 i16 i32 i64 u8 u16 u32 u64);

# ---- the macros of x86_64
if ($tf =~ m{(?:^|/)x86_64\.ff\.txt$}) {
    my %ld = (i8 => 'movsbq r r10', i16 => 'movswq r r10', i32 => 'movslq r r10', i64 => 'movq r r10',
        u8 => 'movzbq r r10', u16 => 'movzwq r r10', u32 => 'movl r r10d', u64 => 'movq r r10');
    my $m = '';
    $m .= fn("cc_ldrl_$_", "r\n$ld{$_}") for @tx;
    $m .= fn('cc_ptrd1', "negq rax\naddq r10 rax");
    $m .= fn('cc_ptrdp', "km1\nn\nnegq rax\naddq r10 rax\nmovq rax r11\nsarq.i 63 r11\nandq.i km1 r11\naddq r11 rax\nsarq.i n rax");
    my $line = "    cc_ldrl_X r (optldl.pl): L = register r as cc_ldr_X reads it; cc_ptrd1, cc_ptrdp k-1 n: (L - V) / 1, / 2^n toward zero, as cc_ptrdiff (X not set).\n";
    $t =~ s/^(opt:\n  comment\n(?:    .*\n)+)/$1$line/m or die "optldl: no opt: group in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$m/m or die "optldl: no opt: group in $tf\n";
    save();
    exit;
}
exit if $tf =~ m{(?:^|/)(riscv64|aarch64|arm)\.ff\.txt$};

# (optidx.pl's table optx_tab, the last room of layer 2: what a later patch adds is appended there, at its offset)
sub xtab_add {
    my ($asc) = @_;
    $t =~ /^  optx_tab:\n((?:    ascii\n      .*\n)+)/m or die "no optx_tab (optidx.pl first)\n";
    my ($end, $body) = ($+[1], $1);
    my $off = 0;
    # (a byte each escape of FF.pm's: \\ \n \xNN; \e is none)
    for my $l ($body =~ /^      (.*)$/mg) { next if $l eq '\e'; (my $b = $l) =~ s/\\(?:\\|n|x[0-9a-fA-F]{2})/X/g; $off += length $b }
    substr($t, $end, 0) = $asc;
    $off;
}
my $xadds = sub { my ($i, $o, $r) = @_; my $c = "${i}la optx_tab $r\n"; while ($o > 2000) { $c .= "${i}addi 2000 $r $r\n"; $o -= 2000 } "$c${i}addi $o $r $r" };

# ---- the variables, the names
once(\$t, "  optc_s:\n    reserve\n      8\n", "  optc_s:\n    reserve\n      8\n  optq_i:\n    reserve\n      8\n  optq_r:\n    reserve\n      8\n", 'optc_s');
my $s12 = sub { join '', map { $_ . ('\x00' x (12 - length)) } @_ };
my %qo;
$qo{optq_ldr} = xtab_add("    ascii\n      " . $s12->(map { "cc_ldr_$_" } @tx) . "\n");
$qo{optq_ldrl} = xtab_add("    ascii\n      " . $s12->(map { "cc_ldrl_$_" } @tx) . "\n");
$qo{optq_pd} = xtab_add("    ascii\n      cc_ptrdiff\\x00\n");
$qo{optq_pd1} = xtab_add("    ascii\n      cc_ptrd1\\x00\n");
$qo{optq_pdp} = xtab_add("    ascii\n      cc_ptrdp\\x00\n");
my $qla = sub { my $c = shift; $c =~ s/^(\s*)la (optq_\w+) (\S+)$/exists $qo{$2} ? $xadds->($1, $qo{$2}, $3) : $&/mge; $c };

# ---- optc: states 70, 71 before optidx's (OXT), which optpush.pl's jumps reach through them
{
    my ($from, $to) = find(\$t, 'optc');
    my $e = substr($t, $from, $to - $from);
    my $n = ($e =~ s/^(\s+)OXT$/$1OLT/mg);
    $n >= 3 or die "optldl: optc's jumps to OXT: $n\n";
    $e =~ s/^        OXT:\n/asm(8, $qla->("
    OLT:
    li 70 t0
    beq rel:OL1 t0 s10
    li 71 t0
    beq rel:OL2 t0 s10
    bnez OXT s10
    la targ_abi t0
    ld 0 t0 t0
    li 3 t1
    bne rel:OXT t1 t0
    li 1 t0
    bne rel:OXT t0 s5
    mv s4 a0
    la optq_ldr a1
    li 12 a2
    li 8 a3
    call orin
    bltz OXT a0
    la optq_i t0
    sd 0 a0 t0
    la optq_r t0
    sd 0 s6 t0
    li 70 s10
    j OCH
    OL1:
    li 1 t0
    bne rel:OLF t0 s5
    beqz OLF s9
    mv s4 a0
    la opt_setreg a2
    call cstreq
    beqz OLF a0
    mv s9 a0
    la opt_l a2
    call cstreq
    beqz OLF a0
    li 71 s10
    j OCH
    OL2:
    li 1 t0
    bne rel:OLF t0 s5
    mv s4 a0
    la optq_ldr a1
    li 12 a2
    li 8 a3
    call orin
    bgez OL3 a0
    mv s4 a0
    la opt_ldfps a1
    li 12 a2
    li 8 a3
    call orin
    bltz OLF a0
    OL3:
    la optc_s t0
    sd 0 zero t0
    la optc_in t0
    li 1 t1
    sd 0 t1 t0
    la optq_i t0
    ld 0 t0 t1
    slli 2 t1 t2
    slli 3 t1 t1
    add t2 t1 t1
    la optq_ldrl a0
    add t1 a0 a0
    li 1 a1
    la optq_r t0
    ld 0 t0 a2
    li 0 a3
    li 0 a5
    call prim0
    la optc_in t0
    sd 0 zero t0
    li 0 s10
    j OPT
    OLF:
    li 71 t0
    bne rel:OLF1 t0 s10
    la optc_s t0
    sd 0 zero t0
    call optqe
    li 0 a2
    li 0 a3
    li 0 a4
    la opt_setreg a0
    li 1 a1
    la opt_l a5
    call optc
    la optc_s t0
    ld 0 t0 s10
    j OPT
    OLF1:
    call optcf
    li 0 s10
    j OPT
")) . "        OXT:\n"/me or die "optldl: optc's OXT\n";
    # (optidx's state 40 and cc_ptrdiff)
    $e =~ s/^(\s+beqz\n\s+)OXA(\n\s+a0\n)/$1OXP$2/m or die "optldl: optc's beqz OXA\n";
    $e =~ s/^        OXA:\n/asm(8, $qla->("
    OXP:
    mv s4 a0
    la optq_pd a2
    call cstreq
    beqz OXA a0
    la optc_s t0
    sd 0 zero t0
    la optx_k t0
    ld 0 t0 t1
    li 1 t0
    bne rel:OXP1 t0 t1
    la optq_pd1 s4
    li 0 s5
    li 0 s9
    j OCE
    OXP1:
    la optq_pdp s4
    li 2 s5
    addi -1 t1 s6
    srli 1 t1 t2
    srli 3 t1 t3
    sub t3 t2 s7
    li 0 s9
    j OCE
")) . "        OXA:\n"/me or die "optldl: optc's OXA\n";
    substr($t, $from, $to - $from) = $e;
}
$t =~ s/^(      optc:\n        comment\n)/$1          70 a cc_ldr_X held, 71 and cc_setreg cc_l: with a load of V after them L = the register (cc_ldrl_X); 40 and cc_ptrdiff: cc_ptrd1, cc_ptrdp (optldl.pl)\n/m or die;

# ---- optcf: states 70, 71 as they were
edit(\$t, 'optcf', "        OF1:\n          sd\n            0\n            zero\n            t0\n", "        OF1:\n          sd\n            0\n            zero\n            t0\n" . asm(10, "
    li 70 t2
    bge rel:OFL t2 t1
"), "        OFI:\n", asm(8, "
    OFL:
    enter2
    mv t1 s4
    call optqe
    li 71 t0
    bne rel:OFL9 t0 s4
    la optc_in t0
    li 1 t1
    sd 0 t1 t0
    la opt_setreg a0
    li 1 a1
    la opt_l a5
    call prim0
    la optc_in t0
    sd 0 zero t0
    OFL9:
    leave2
") . "        OFI:\n");

my $f = fn('optqe', $qla->("
    addi -16 sp sp
    sd 0 ra sp
    la optc_in t0
    li 1 t1
    sd 0 t1 t0
    la optq_i t0
    ld 0 t0 t1
    slli 2 t1 t2
    slli 3 t1 t1
    add t2 t1 t1
    la optq_ldr a0
    add t1 a0 a0
    li 1 a1
    la optq_r t0
    ld 0 t0 a2
    li 0 a3
    li 0 a5
    call prim0
    la optc_in t0
    sd 0 zero t0
    ld 0 sp ra
    addi 16 sp sp
    ret
"), 6);
$f =~ s/^(      optqe:\n)/$1        comment\n          the cc_ldr_X r stage C holds (optq_i, optq_r) emitted as it was (optldl.pl)\n/m;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

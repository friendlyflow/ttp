# optdq.pl: -O, arm's 64-bit division of two 32-bit values by udiv (lane
# S4), after optsh.pl; run with T=macros/arm.ff.txt (then make refresh),
# then on ttpc.ff.
#
#   arm's cc_divu_p, cc_remu_p, cc_div_p and cc_rem_p (a 64-bit / and %,
#   as libgcc's __aeabi_uldivmod computes them) shift N and R left 64
#   times, 13 instructions a round: about 830 for each division, a tenth
#   of what ff2c runs on arm. Most of them divide values of 32 bits. Their
#   twins cc_divu_pq ... cc_rem_pq (group opt) first look at the high
#   words of N and D (the magnitudes, for the signed ones): where both are
#   0 and D is not, udiv gives the quotient (mls the remainder), the high
#   word 0; else the 64 rounds as before. Both ways end where the macro
#   moves its result to V, the signed ones' sign after it. prim0, just
#   before it emits (Z9, after check-Ol's checks: they see the name it
#   was), emits the twin in place of the macro with -O on arm (optdq).
#
# The decisions depend only on the primitives' names, the same in both
# passes; the twins have one size. Not inside compile time. Without -O
# every byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my @p = qw(cc_divu_p cc_remu_p cc_div_p cc_rem_p);

# ---- the macros
if ($tf =~ m{(?:^|/)(x86_64|riscv64|aarch64|arm)\.ff\.txt$}) {
    exit unless $1 eq 'arm';
    my $m = '';
    for my $n (@p) {
        $t =~ /^  \Q$n\E:\n((?:    .*\n)+?)(?=  \S)/m or die "optdq: no $n\n";
        my $b = $1;
        # (the rounds start at movi 0 0 r4; the result moves end them)
        my $at = index($b, "    movi\n      0\n      0\n      r4\n");
        die "optdq: $n: no movi 0 0 r4\n" if $at < 0;
        my $rem = $n =~ /rem/;
        my $mv = $rem ? "    mov\n      r4\n      r0\n    mov\n      r5\n      r1\n" : "    mov\n      r2\n      r0\n    mov\n      r3\n      r1\n";
        my $end = index($b, $mv, $at);
        die "optdq: $n: no result moves\n" if $end < 0;
        $end += length $mv;
        my $slow = () = substr($b, $at, $end - $at) =~ /^    \S/mg;
        die "optdq: $n: $slow instructions in the rounds\n" unless $slow == 18;
        my $fast = asm(4, "
    orrs r3 r1 r4
    bne 20
    cmpi 0 0 r0
    beq 12
    udiv r0 r2 r4
" . ($rem ? "    mls r2 r0 r4 r0\n" : "    mov r4 r0\n") . "
    movi 0 0 r1
    b " . (($slow - 1) * 4) . "
");
        $m .= "  ${n}q:\n" . substr($b, 0, $at) . $fast . substr($b, $at);
    }
    my $line = "    cc_divu_pq, cc_remu_pq, cc_div_pq, cc_rem_pq (optdq.pl): cc_divu_p ... cc_rem_p, but where the high words of N and D (their magnitudes) are 0 and D is not, udiv (and mls) in place of the 64 rounds.\n";
    $t =~ s/^(opt:\n  comment\n(?:    .*\n)+)/$1$line/m or die "optdq: no opt: group in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$m/m or die "optdq: no opt: group in $tf\n";
    save();
    exit;
}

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
my $s12 = sub { join '', map { $_ . ('\x00' x (12 - length)) } @_ };
my %ro;
$ro{p} = xtab_add("    ascii\n      " . $s12->(@p) . "\n");
$ro{q} = xtab_add("    ascii\n      " . $s12->(map { "${_}q" } @p) . "\n");
my $qla = sub { my $c = shift; $c =~ s{^(\s*)la optq:(\w+) (\S+)$}{$xadds->($1, $ro{$2} // die("optdq: $2\n"), $3)}mge; $c };

# ---- prim0: the name emitted, its twin's on arm
edit(\$t, 'prim0', "        Z9:\n", "        Z9:\n" . asm(8, "
    addi -64 sp sp
    sd 0 ra sp
    sd 16 a1 sp
    sd 24 a2 sp
    sd 32 a3 sp
    sd 40 a4 sp
    sd 48 a5 sp
    call optdq
    ld 0 sp ra
    ld 16 sp a1
    ld 24 sp a2
    ld 32 sp a3
    ld 40 sp a4
    ld 48 sp a5
    addi 64 sp sp
"));
$t =~ s/^(      prim0:\n        comment\n)/$1          with -O on arm it emits cc_divu_p ... cc_rem_p as their twins cc_divu_pq ... (optdq, optdq.pl)\n/m or die "optdq: prim0's comment\n";

my $f = fn('optdq', $qla->("
    enter2
    mv a0 s4
    la opt_on t0
    ld 0 t0 t0
    beqz Q8 t0
    la targ_abi t0
    ld 0 t0 t0
    li 1 t1
    bne rel:Q8 t1 t0
    la ccs t0
    ld CC_jit t0 t0
    bnez Q8 t0
    bnez Q8 a5
    la optq:p a1
    li 12 a2
    li 4 a3
    call orin
    bltz Q8 a0
    slli 2 a0 t1
    slli 3 a0 t2
    add t1 t2 t1
    la optq:q a0
    add t1 a0 a0
    leave2
    Q8:
    mv s4 a0
    leave2
"), 6);
$f =~ s/^(      optdq:\n)/$1        comment\n          prim0's a0..a5 the primitive it emits: a0 its name, or with -O on arm cc_divu_p ... cc_rem_p's twin, cc_divu_pq ... (optdq.pl); a1..a5 not kept\n/m;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

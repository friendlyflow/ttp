# optd.pl: -O, stage D (lane S4, item 1a), after optpinc.pl and optcjl.pl;
# run on ttpc.ff.
#
#   Stage C's optpush.pl holds a push and what comes after it up to its
#   pop, but it runs before optimm.pl: in x >> 7 ^ x << 25 the operand x <<
#   25 is ldr, push, li 25, pop, shl when stage C sees it, the inner push
#   ends the outer one's hold, and what optimm makes of it (ldr, shli 25,
#   ext) comes out after it: push, ldr, shli, ext, pop (sha256's rounds,
#   any expression of a constant operand). Stage D is a stage after stage
#   C: prim0's ZQ (what stage C emits, optc_in) goes to optd first, which
#   sees what stage C made:
#     a cc_push (a value: sp before it, opt_spv, in optd_v, 2^62 where it is
#       not known), then up to 8 primitives that neither read nor write L
#       nor push, as optpush.pl's optpok has them for a value (optp_okv,
#       optp_fpv: a load or store at fp + off at or above sp before the
#       push), then its pop: cc_setreg cc_l (L = V, what the pop would give
#       it) and the primitives held, without the push and the pop;
#     anything else, or a ninth, emits the push and the primitives held as
#       they were (optdf), then goes through stage D again.
#   What stage D emits goes on to ZQ's own part (optd_in): what sp is is
#   then as the code has it (optspk). What it holds is flushed by optflush
#   after stage C's (optcf, then optdf); opt_held is set while it holds. The
#   pass and generic's compile drop it (with optc_s). optcjl.pl's owjc
#   takes what sp is at a jump as not known while stage D holds a push.
#
# The decisions depend only on the primitives' names and arguments and what
# sp is (opt_spv), the same in both passes. Not inside compile time (prim0
# runs no stage there). Without -O every byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# ---- the variables
once(\$t, "  optc_s:\n    reserve\n      8\n", "  optc_s:\n    reserve\n      8\n" . join('', map { "  $_->[0]:\n    reserve\n      $_->[1]\n" }
    [optd_s => 8], [optd_n => 8], [optd_v => 8], [optd_in => 8], [optd_buf => 48 * 8]), 'optc_s');

# ---- optpush.pl's lists of a value (okv, fpv), where optpok finds them in optx_tab
my %off;
{
    my ($from, $to) = find(\$t, 'optpok');
    my $c = join ' ', split ' ', substr($t, $from, $to - $from);
    for my $k (['okv', 'PKV:', 'PK1:'], ['fpv', 'PKW:', 'PK2:']) {
        $c =~ /\Q$k->[1]\E (.*?) \Q$k->[2]\E/ or die "optd: optpok's $k->[0] lists\n";
        my $s = $1;
        my @o;
        while ($s =~ /li (\d) t1 bne rel \S+ t1 t0 la optx_tab a1 ((?:addi \d+ a1 a1 ?)+)/g) {
            my ($abi, $a) = ($1, $2);
            my $sum = 0; $sum += $1 while $a =~ /addi (\d+) a1 a1/g;
            $o[$abi] = $sum;
        }
        die "optd: optpok's $k->[0] lists: not 4\n" unless 4 == grep { defined } @o[1 .. 4];
        $off{$k->[0]} = \@o;
    }
}
my $sel = sub { my ($l, $lab) = @_; join '', map { my $o = $off{$l}[$_]; my $c = "    la optx_tab a1\n"; while ($o > 2000) { $c .= "    addi 2000 a1 a1\n"; $o -= 2000 } "    li $_ t1\n    bne rel:${lab}$_ t1 t0\n$c    addi $o a1 a1\n    ${lab}$_:\n" } 1 .. 4 };

# ---- prim0's ZQ: stage D first (what stage C emits)
edit(\$t, 'prim0', "        ZQ:\n", asm(8, "
    ZQ:
    la optd_in t0
    ld 0 t0 t0
    bnez ZD t0
    j optd
    ZD:
"));
$t =~ s/^(      prim0:\n        comment\n)/$1          with -O what stage C emits goes through stage D first (optd): a push and its pop around what needs neither L nor the slot is L = V (optd.pl)\n/m or die;

# ---- F0 (optflush): stage D's after stage C's
edit(\$t, 'opt', "          call\n            optcf\n", "          call\n            optcf\n          call\n            optdf\n");

# ---- optcjl.pl's owjc: a push stage D holds moves sp before a jump goes out (what sp is there not known)
edit(\$t, 'owjc', asm(10, "
    la optc_s t3
    ld 0 t3 t3
    li 60 t4
    "), asm(10, "
    la optd_s t3
    ld 0 t3 t3
    bnez JX t3
    la optc_s t3
    ld 0 t3 t3
    li 60 t4
    "));

# ---- each pass and generic's compile: none held
my $n = ($t =~ s/^( +)(la\n\1  opt_insync\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n\1la\n\1  optc_s\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n)/$1 . $2 . "$1la\n$1  optd_s\n$1  t0\n$1sd\n$1  0\n$1  zero\n$1  t0\n"/mge);
$n == 2 or die "optd: the resets: $n\n";

my $f = '';
$f .= fn('optd', "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    mv a4 s8
    mv a5 s9
    la optd_s t0
    ld 0 t0 t0
    bnez DH t0
    DT:
    bnez DE s5
    mv s4 a0
    la opt_push a2
    call cstreq
    beqz DE a0
    li 1 t1
    slli 62 t1 t1
    la opt_spk t0
    ld 0 t0 t0
    beqz DV t0
    la opt_spv t0
    ld 0 t0 t1
    DV:
    la optd_v t0
    sd 0 t1 t0
    la optd_n t0
    sd 0 zero t0
    li 1 t1
    la optd_s t0
    sd 0 t1 t0
    la opt_held t0
    sd 0 t1 t0
    leave8
    DE:
    mv s4 a0
    mv s5 a1
    mv s6 a2
    mv s7 a3
    mv s8 a4
    mv s9 a5
    call optdem
    leave8
    DH:
    bnez DH2 s5
    mv s4 a0
    la opt_pop a2
    call cstreq
    beqz DH2 a0
    la optd_s t0
    sd 0 zero t0
    la opt_setreg a0
    li 1 a1
    li 0 a2
    li 0 a3
    li 0 a4
    la opt_l a5
    call optdem
    call optdre
    leave8
    DH2:
    la optd_n t0
    ld 0 t0 t1
    li 8 t2
    bge rel:DF t2 t1
    call optdok
    beqz DF a0
    la optd_n t0
    ld 0 t0 t1
    addi 1 t1 t2
    sd 0 t2 t0
    li 48 t2
    mul t2 t1 t1
    la optd_buf t0
    add t1 t0 t0
    sd 0 s4 t0
    sd 8 s5 t0
    sd 16 s6 t0
    sd 24 s7 t0
    sd 32 s8 t0
    sd 40 s9 t0
    leave8
    DF:
    call optdf
    j DT
", 6);
# a0 1 where stage D may hold s4..s9 after a push: optpok's test of a value's push, off against optd_v
$f .= fn('optdok', "
    enter2
    la targ_abi t0
    ld 0 t0 t0
" . $sel->('okv', 'DKA') . "
    mv s4 a0
    li 0 a2
    li 0 a3
    call orin
    bgez DK8 a0
    la targ_abi t0
    ld 0 t0 t0
" . $sel->('fpv', 'DKB') . "
    mv s4 a0
    li 0 a2
    li 0 a3
    call orin
    bltz DK9 a0
    la optd_v t0
    ld 0 t0 t0
    blt rel:DK9 t0 s6
    DK8:
    li 1 a0
    leave2
    DK9:
    li 0 a0
    leave2
", 6);
# a0..a5 emitted past stage D (optd_in; optc_in set: not through stage C)
$f .= fn('optdem', "
    addi -16 sp sp
    sd 0 ra sp
    la optc_in t0
    ld 0 t0 t1
    sd 8 t1 sp
    li 1 t1
    sd 0 t1 t0
    la optd_in t0
    sd 0 t1 t0
    call prim0
    la optd_in t0
    sd 0 zero t0
    ld 8 sp t1
    la optc_in t0
    sd 0 t1 t0
    ld 0 sp ra
    addi 16 sp sp
    ret
", 6);
# the primitives held (optd_buf, optd_n), copied onto the stack, emitted
$f .= fn('optdre', "
    enter3
    la optd_n t0
    ld 0 t0 s4
    sd 0 zero t0
    li 48 t0
    mul t0 s4 s5
    sub s5 sp sp
    li 0 s6
    DR1:
    bge rel:DR2 s5 s6
    la optd_buf t0
    add s6 t0 t0
    ld 0 t0 t1
    add s6 sp t2
    sd 0 t1 t2
    addi 8 s6 s6
    j DR1
    DR2:
    li 0 s6
    DR3:
    bge rel:DR9 s5 s6
    add s6 sp t0
    ld 0 t0 a0
    ld 8 t0 a1
    ld 16 t0 a2
    ld 24 t0 a3
    ld 32 t0 a4
    ld 40 t0 a5
    call optdem
    addi 48 s6 s6
    j DR3
    DR9:
    add s5 sp sp
    leave3
", 6);
# what stage D holds emitted as it was: the push, then the primitives held
$f .= fn('optdf', "
    la optd_s t0
    ld 0 t0 t1
    bnez DFA t1
    ret
    DFA:
    sd 0 zero t0
    addi -16 sp sp
    sd 0 ra sp
    la opt_push a0
    li 0 a1
    li 0 a2
    li 0 a3
    li 0 a4
    li 0 a5
    call optdem
    call optdre
    ld 0 sp ra
    addi 16 sp sp
    ret
", 6);
my %cmt = (optd => 'stage D of -O (optd.pl), prim0\'s a0..a5 as stage C emits them: optd_s 1 a cc_push held with what came after it (optd_buf), up to its pop: L = V before them, without the push and the pop',
    optdok => 'a0 1 where stage D may hold s4..s9 after a push (optd.pl): optpok\'s test of a value\'s push (optp_okv, optp_fpv), off at or above optd_v',
    optdem => 'a0..a5 emitted past stage D: prim0 with optd_in and optc_in set (optc_in as it was after it)',
    optdre => 'the primitives stage D holds (optd_buf, optd_n), copied onto the stack, emitted (optdem)',
    optdf => 'what stage D holds emitted as it was: the push, then the primitives held (optflush\'s, after optcf)');
$f =~ s/^(      (\w+):\n)/$1 . ($cmt{$2} ? "        comment\n          $cmt{$2}\n" : '')/mge;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

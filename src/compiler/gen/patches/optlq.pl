# optlq.pl: -O, arm's left operand of a pair loaded into L (lane S4),
# after optcp.pl; run with T=macros/arm.ff.txt (then make refresh), then on
# ttpc.ff.
#
#   On arm i < n of pairs (i64, u64) is cc_ldfp_p i (optlp.pl), cc_push_p,
#   cc_ldfp_p n, cc_pop_p (L), the compare: ldr, ldr, push {r0, r1}, ldr,
#   ldr, pop {ip}, pop {lr}; and the push moved sp, so the next statement
#   set it again. Stage Q, on arm (targ_abi 1) in front of stage D (optd,
#   what stage C emits; optq_v +16 while stage Q emits into it), holds a
#   cc_ldfp_p off (state 1), then a cc_push_p (2), then a primitive that
#   writes V without reading V, L or sp (3: cc_ldfp_p, cc_ldfx_p, a scalar
#   cc_ldfp_X, cc_global, cc_li_* into cc_v), then up to 5 more that read
#   or write only V (as those, and cc_ext_p, cc_ext_pu, cc_load_p, cc_load_X,
#   cc_addfp: their arm macros name neither r12, lr nor sp, checked here);
#   at the cc_pop_p it emits cc_ldfpl_p off (L = the pair at FP + off: ldr
#   r12, ldr lr) and the primitives held, without the push and the pop:
#   what the pop would give L, and V as it was. Anything else, a flush
#   (optflush, after stage C's), or a cc_ldfp_p where a cc_push_p would
#   come, emits what it holds as it was (optqf), then goes on. optcjl.pl's
#   owjc takes what sp is at a jump as not known while stage Q holds a push.
#   optq_v: +0 state, +8 how many held, +16 stage Q emits; optq_buf their
#   a0..a5.
#
# The decisions depend only on the primitives' names and the target, the
# same in both passes. Not inside compile time (prim0 runs no stage there).
# Without -O every byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# ---- the macro (T=macros/arm.ff.txt; the other targets have no pairs)
if ($tf =~ m{macros/} && $tf =~ m{(?:^|/)(\w+)\.ff\.txt$}) {
    exit unless $1 eq 'arm';
    die "optlq: $tf has cc_ldfpl_p already\n" if $t =~ /^  cc_ldfpl_p:$/m;
    $t =~ /^  cc_ldfp_p:\n    off\n    ldr\n      addi\n        4\n        off\n        a0\n      r11\n      r1\n    ldr\n      off\n      r11\n      r0\n/m
        or die "optlq: cc_ldfp_p is not optlp.pl's (optlp.pl first)\n";
    my $m = "  cc_ldfpl_p:\n    off\n    ldr\n      off\n      r11\n      r12\n    ldr\n      addi\n        4\n        off\n        a0\n      r11\n      lr\n";
    my $c = "    cc_ldfpl_p off (optlq.pl): L = the pair at FP + off (off in -4091..4091), as cc_ldfp_p off, cc_push_p and later cc_pop_p give it.\n";
    $t =~ s{^(opt:\n  comment\n(?:    .*\n)+)}{$1$c}m or die "optlq: no opt group comment in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$m/m or die "optlq: no opt: group in $tf\n";
    save();
    exit;
}

# ---- the names: the first held after the push (writes V, reads neither V, L nor sp), then the others; arm's macros checked
my @w1 = (qw(cc_ldfp_p cc_ldfx_p cc_global), map { "cc_ldfp_$_" } qw(i8 i16 i32 i64 u8 u16 u32 u64));
my @w2 = (@w1, qw(cc_ext_p cc_ext_pu cc_load_p cc_addfp), map { "cc_load_$_" } qw(i8 i16 i32 i64 u8 u16 u32 u64));
my @li = qw(cc_li_pos cc_li_neg cc_li_big);
{
    open my $h, '<', 'macros/arm.ff.txt' or die "optlq: macros/arm.ff.txt: $!\n";
    my (%body, $g, $m);
    while (<$h>) {
        chomp;
        if (/^(\S+):$/) { $g = $1; $m = undef; next }
        if (/^  (\S+):$/) { $m = ($g eq 'c' || $g eq 'opt') ? $1 : undef; $body{$m} = [] if defined $m; next }
        push @{ $body{$m} }, $1 if defined $m && /^ {4,}(\S+)$/;
    }
    for my $n (@w2, @li) {
        die "optlq: arm has no $n\n" unless $body{$n};
        for (@{ $body{$n} }) { die "optlq: arm's $n names $_\n" if /^(r12|ip|lr|r14|sp|r13|pc|r15|push|pop|bl|blx|bx|b|svc|ldm\S*|stm\S*)$/ || /\.post$|\.pre$/ }
    }
    # (the first: none reads r0 or r1 before it writes it; li into V writes rd)
    for my $n (@w1) {
        my @b = @{ $body{$n} };
        die "optlq: arm's $n is not loads, movw, movt and add into r0 or r1\n" unless join(' ', @b) =~ /^(?:off |target )?(?:(?:ldr\w*|movw|movt|add|addi|lo16|hi16|off|target|a0|r11|r0|r1|\d+) ?)+$/;
    }
    die "optlq: cc_ldfx_p reads r0 first\n" unless join(' ', @{ $body{cc_ldfx_p} }) =~ /^off movw lo16 off r0 /;
    die "optlq: cc_global reads r0 first\n" unless join(' ', @{ $body{cc_global} }) =~ /^target movw lo16 target r0 /;
}

# (optidx.pl's table optx_tab, the last room of layer 2: what a later patch adds is appended there, at its offset)
sub xtab_add {
    my ($asc) = @_;
    $t =~ /^  optx_tab:\n((?:    ascii\n      .*\n)+)/m or die "no optx_tab (optidx.pl first)\n";
    my ($end, $body) = ($+[1], $1);
    my $off = 0;
    for my $l ($body =~ /^      (.*)$/mg) { next if $l eq '\e'; (my $b = $l) =~ s/\\(?:\\|n|x[0-9a-fA-F]{2})/X/g; $off += length $b }
    substr($t, $end, 0) = $asc;
    $off;
}
my @one = qw(cc_ldfp_p cc_push_p cc_pop_p cc_ldfpl_p);
my $s = join('', map { "$_\0" } @one);
my %o; { my $p = 0; for (@one) { $o{$_} = $p; $p += length($_) + 1 } $o{w1} = $p; $p += length(join '', map { "$_\0" } @w1) + 1; $o{w2} = $p }
$s .= join('', map { "$_\0" } @w1) . "\0" . join('', map { "$_\0" } @w2) . "\0";
# (up to 240 bytes a node, after a 0 byte)
my @l; while (length $s > 240) { $s =~ s/^(.{1,240}\0)//s or die; push @l, $1 } push @l, $s;
my $base = xtab_add(join '', map { "    ascii\n      " . s/\0/\\x00/gr . "\n" } @l);
my $la = sub { my ($k, $r) = @_; "la optx_tab $r\nli32 " . ($base + $o{$k}) . " t0\nadd t0 $r $r" };

# ---- the variables: after optd_buf
once(\$t, "  optd_buf:\n    reserve\n      384\n", "  optd_buf:\n    reserve\n      384\n  optq_v:\n    reserve\n      24\n  optq_buf:\n    reserve\n      384\n", 'optd_buf');

# ---- each pass and generic's compile: none held
my $n = ($t =~ s/^( +)(la\n\1  optc_s\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n\1la\n\1  optd_s\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n)/$1 . $2 . "$1la\n$1  optq_v\n$1  t0\n$1sd\n$1  0\n$1  zero\n$1  t0\n$1sd\n$1  8\n$1  zero\n$1  t0\n$1sd\n$1  16\n$1  zero\n$1  t0\n"/mge);
$n == 2 or die "optlq: the resets: $n\n";

# ---- F0 (optflush): stage Q's after stage C's, before stage D's
edit(\$t, 'opt', "          call\n            optcf\n          call\n            optdf\n", "          call\n            optcf\n          call\n            optqf\n          call\n            optdf\n");

# ---- optcjl.pl's owjc: a push stage Q holds moves sp before a jump goes out
edit(\$t, 'owjc', asm(10, "
    la optd_s t3
    ld 0 t3 t3
    bnez JX t3
"), asm(10, "
    la optd_s t3
    ld 0 t3 t3
    bnez JX t3
    la optq_v t3
    ld 0 t3 t3
    li 2 t4
    bge rel:JX t4 t3
"));

# ---- optd: on arm what comes from stage C goes to stage Q first
edit(\$t, 'optd', asm(8, "
    mv a5 s9
    call optgh
"), asm(8, "
    mv a5 s9
    la optq_v t0
    ld 16 t0 t0
    bnez DQ0 t0
    la targ_abi t0
    ld 0 t0 t0
    li 1 t1
    bne rel:DQ0 t1 t0
    mv s4 a0
    mv s5 a1
    mv s6 a2
    mv s7 a3
    mv s8 a4
    mv s9 a5
    call optq
    leave8
") . "        DQ0:\n" . asm(8, "
    call optgh
"));
$t =~ s/^(      optd:\n        comment\n)/$1          on arm stage Q first (optq, optlq.pl): a pair's cc_ldfp_p, cc_push_p, what writes only V, cc_pop_p is cc_ldfpl_p and those\n/m or die "optlq: optd's comment\n";

my $f = '';
# optq: stage Q, a0..a5 a primitive (from stage C, on arm)
$f .= fn('optq', "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    mv a4 s8
    mv a5 s9
    QT:
    la optq_v t0
    ld 0 t0 t1
    bnez Q1 t1
    mv s4 a0
    @{[ $la->('cc_ldfp_p', 'a2') ]}
    call cstreq
    beqz QE a0
    j QH
    Q1:
    li 1 t2
    bne rel:Q2 t2 t1
    bnez QF s5
    mv s4 a0
    @{[ $la->('cc_push_p', 'a2') ]}
    call cstreq
    beqz QF a0
    j QH
    Q2:
    li 2 t2
    bne rel:Q3 t2 t1
    @{[ $la->('w1', 'a1') ]}
    j QW
    Q3:
    bnez QW0 s5
    mv s4 a0
    @{[ $la->('cc_pop_p', 'a2') ]}
    call cstreq
    bnez QP a0
    QW0:
    la optq_v t0
    ld 8 t0 t1
    li 8 t2
    bge rel:QF t2 t1
    @{[ $la->('w2', 'a1') ]}
    QW:
    mv s4 a0
    li 0 a2
    li 0 a3
    call orin
    bgez QH a0
    beqz QF s9
    mv s4 a0
    la opt_lipos a2
    call cstreq
    bnez QL a0
    mv s4 a0
    la opt_lineg a2
    call cstreq
    bnez QL a0
    mv s4 a0
    la opt_libig a2
    call cstreq
    beqz QF a0
    QL:
    mv s9 a0
    la opt_v a2
    call cstreq
    beqz QF a0
    QH:
    la optq_v t0
    ld 8 t0 t1
    addi 1 t1 t2
    sd 8 t2 t0
    ld 0 t0 t3
    li 3 t4
    bge rel:QH1 t4 t3
    addi 1 t3 t3
    sd 0 t3 t0
    QH1:
    li 48 t2
    mul t2 t1 t1
    la optq_buf t0
    add t1 t0 t0
    sd 0 s4 t0
    sd 8 s5 t0
    sd 16 s6 t0
    sd 24 s7 t0
    sd 32 s8 t0
    sd 40 s9 t0
    la opt_held t0
    li 1 t1
    sd 0 t1 t0
    leave8
    QP:
    la optq_buf t0
    ld 16 t0 s6
    la optq_v t0
    sd 0 zero t0
    @{[ $la->('cc_ldfpl_p', 'a0') ]}
    li 1 a1
    mv s6 a2
    li 0 a3
    li 0 a4
    li 0 a5
    call optqem
    li 2 a0
    call optqre
    leave8
    QF:
    call optqf
    j QT
    QE:
    mv s4 a0
    mv s5 a1
    mv s6 a2
    mv s7 a3
    mv s8 a4
    mv s9 a5
    call optqem
    leave8
", 6);
# optqem: a0..a5 into stage D (optq_v +16 set while it runs)
$f .= fn('optqem', "
    addi -16 sp sp
    sd 0 ra sp
    la optq_v t0
    li 1 t1
    sd 16 t1 t0
    call optd
    la optq_v t0
    sd 16 zero t0
    ld 0 sp ra
    addi 16 sp sp
    ret
", 6);
# optqre: the primitives held from the a0th on, copied onto the stack (none held then), emitted (optqem)
$f .= fn('optqre', "
    enter8
    la optq_v t0
    ld 8 t0 s4
    sd 8 zero t0
    sd 0 zero t0
    li 48 t0
    mul t0 s4 s5
    mul t0 a0 s7
    sub s5 sp sp
    li 0 s6
    QR1:
    bge rel:QR2 s5 s6
    la optq_buf t0
    add s6 t0 t0
    ld 0 t0 t1
    add s6 sp t2
    sd 0 t1 t2
    addi 8 s6 s6
    j QR1
    QR2:
    mv s7 s6
    QR3:
    bge rel:QR9 s5 s6
    add s6 sp t0
    ld 0 t0 a0
    ld 8 t0 a1
    ld 16 t0 a2
    ld 24 t0 a3
    ld 32 t0 a4
    ld 40 t0 a5
    call optqem
    addi 48 s6 s6
    j QR3
    QR9:
    add s5 sp sp
    leave8
", 6);
# optqf: what stage Q holds emitted as it was (optflush's, after optcf)
$f .= fn('optqf', "
    la optq_v t0
    ld 0 t0 t1
    bnez QFA t1
    ret
    QFA:
    addi -16 sp sp
    sd 0 ra sp
    li 0 a0
    call optqre
    ld 0 sp ra
    addi 16 sp sp
    ret
", 6);
$f =~ s/^(      optq:\n)/$1        comment\n          stage Q of -O on arm (optlq.pl), a0..a5 from stage C: optq_v 1 a cc_ldfp_p held, 2 and a cc_push_p, 3 and what writes only V (optq_buf), up to the cc_pop_p: cc_ldfpl_p and those\n/m;
$f =~ s/^(      optqem:\n)/$1        comment\n          a0..a5 into stage D (optd), optq_v +16 set while it runs\n/m;
$f =~ s/^(      optqre:\n)/$1        comment\n          what stage Q holds from the a0th on emitted (optqem), none held then\n/m;
$f =~ s/^(      optqf:\n)/$1        comment\n          what stage Q holds emitted as it was (optflush's, after optcf)\n/m;
once(\$t, "      optdem:\n", "$f      optdem:\n", 'optdem');
save();

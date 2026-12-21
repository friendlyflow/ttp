# optqi.pl: -O, arm's ++ and -- of a pair local in place (lane S4), after
# optlq.pl; run on ttpc.ff.
#
#   On arm i++ of an i64 or u64 local is cc_li off (into V), cc_addfp,
#   cc_push, cc_load_p, cc_li k into X, cc_addx_p, cc_pop, cc_store_p:
#   movw, movt, add, push, ldr, ldr, movw lr, adds, adc, pop, str, str (the
#   address pushed, as for any lvalue). Stage Q (optlq.pl) now holds the li
#   into V of an off in -4091..4091 (state 10) and the seven after it
#   (11..16); at the cc_store_p it emits cc_ldfp_p off, the li into X and
#   the cc_addx_p held, cc_stfp_p off: ldr, ldr, movw lr, adds, adc, str,
#   str. L is not set (the pop gave it the address): the C layer sets L
#   before it reads it after a ++ (pop, cc_setreg, li into L), as after any
#   operator; check-Ol marks L after the cc_stfp_p (optlcheck.pl: lck_pend
#   at QI9). Anything else emits what is held as it was (optqf) and goes
#   on. optcjl.pl's owjc takes what sp is at a jump as not known where stage
#   Q holds a push (states 2, 3, 12 and up).
#
# The decisions depend only on the primitives' names and li's values (frame
# offsets, known in both passes), the same in both passes. Not inside
# compile time. Without -O every byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
exit if $tf =~ m{macros/};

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
my @nm = qw(cc_load_p cc_addx_p cc_store_p cc_stfp_p cc_ldfp_p cc_x);
my %o; { my $p = 0; for (@nm) { $o{$_} = $p; $p += length($_) + 1 } }
my $base = xtab_add("    ascii\n      " . join('', map { "$_\\x00" } @nm) . "\n");
my $la = sub { my ($k, $r) = @_; "la optx_tab $r\nli32 " . ($base + $o{$k}) . " t0\nadd t0 $r $r" };
my $is = sub { my ($k) = @_; "mv s4 a0\n" . $la->($k, 'a2') . "\ncall cstreq" };
my $li = "mv s4 a0\nla opt_lipos a2\ncall cstreq\nbnez QIL a0\nmv s4 a0\nla opt_lineg a2\ncall cstreq\nbnez QIL a0\nmv s4 a0\nla opt_libig a2\ncall cstreq";

# ---- optq: states 10..16 (QI), an li into V starts them (QI00)
die "optqi: optq has QI labels\n" if $t =~ /^ +QI\w*:$/m;
edit(\$t, 'optq', asm(8, "
    QT:
    la optq_v t0
    ld 0 t0 t1
    bnez Q1 t1
"), asm(8, "
    QT:
    la optq_v t0
    ld 0 t0 t1
    li 10 t2
    bge rel:QI t2 t1
    bnez Q1 t1
"), asm(10, "
    call cstreq
    beqz QE a0
    j QH
"), asm(10, "
    call cstreq
    beqz QI00 a0
    j QH
"), asm(8, "
    QE:
"), asm(8, "
    QI00:
    beqz QE s9
    mv s9 a0
    la opt_v a2
    call cstreq
    beqz QE a0
    @{[ $li =~ s/QIL/QI01/gr ]}
    beqz QE a0
    QI01:
    li32 4091 t0
    blt rel:QE s6 t0
    add t0 s6 t1
    blt rel:QE zero t1
    la optq_v t0
    li 1 t1
    sd 8 t1 t0
    li 10 t1
    sd 0 t1 t0
    li 0 t1
    j QH1
    QI:
    li 10 t2
    bne rel:QI1 t2 t1
    bnez QF s5
    mv s4 a0
    la opt_addfp a2
    call cstreq
    beqz QF a0
    j QIH
    QI1:
    li 11 t2
    bne rel:QI2 t2 t1
    bnez QF s5
    mv s4 a0
    la opt_push a2
    call cstreq
    beqz QF a0
    j QIH
    QI2:
    li 12 t2
    bne rel:QI3 t2 t1
    @{[ $is->('cc_load_p') ]}
    beqz QF a0
    j QIH
    QI3:
    li 13 t2
    bne rel:QI4 t2 t1
    beqz QF s9
    mv s9 a0
    @{[ $la->('cc_x', 'a2') ]}
    call cstreq
    beqz QF a0
    @{[ $li =~ s/QIL/QIH/gr ]}
    bnez QIH a0
    j QF
    QI4:
    li 14 t2
    bne rel:QI5 t2 t1
    @{[ $is->('cc_addx_p') ]}
    beqz QF a0
    j QIH
    QI5:
    li 15 t2
    bne rel:QI6 t2 t1
    bnez QF s5
    mv s4 a0
    la opt_pop a2
    call cstreq
    beqz QF a0
    j QIH
    QI6:
    @{[ $is->('cc_store_p') ]}
    beqz QF a0
    la optq_buf t0
    ld 16 t0 s6
    la optq_v t0
    sd 0 zero t0
    li 6 t1
    sd 8 t1 t0
    @{[ $la->('cc_ldfp_p', 'a0') ]}
    li 1 a1
    mv s6 a2
    li 0 a3
    li 0 a4
    li 0 a5
    call optqem
    li 4 a0
    call optqre
    QI9:
    @{[ $la->('cc_stfp_p', 'a0') ]}
    li 1 a1
    mv s6 a2
    li 0 a3
    li 0 a4
    li 0 a5
    call optqem
    leave8
    QIH:
    la optq_v t0
    ld 8 t0 t1
    addi 1 t1 t2
    sd 8 t2 t0
    ld 0 t0 t3
    addi 1 t3 t3
    sd 0 t3 t0
    j QH1
    QE:
"));

# ---- owjc: a push held in states 2, 3 and 12..16 (10 and 11 hold none)
edit(\$t, 'owjc', asm(10, "
    la optq_v t3
    ld 0 t3 t3
    li 2 t4
    bge rel:JX t4 t3
"), asm(10, "
    la optq_v t3
    ld 0 t3 t3
    li 12 t4
    bge rel:JX t4 t3
    li 10 t4
    bge rel:JQ9 t4 t3
    li 2 t4
    bge rel:JX t4 t3
") . "        JQ9:\n");
$t =~ s/^(          stage Q of -O on arm \(optlq\.pl\).*)\n/$1\n          stage Q's 10: an li into V of an off in -4091..4091, 11..16 and cc_addfp, cc_push, cc_load_p, li into X, cc_addx_p, cc_pop: at the cc_store_p cc_ldfp_p, those two, cc_stfp_p (optqi.pl)\n/m or die "optqi: optq's comment\n";
save();

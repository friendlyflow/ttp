# optcjl.pl: -O, what sp is kept at a condition's true label (lane S3),
# after optloop.pl and optpush.pl; run on ttpc.ff.
#
#   while (p < e && (*p == ' ' || *p == '\n')) p++: the || chain jumps to
#   its true label (optcmp.pl's cjlt), which, as any label, forgot what sp
#   is, so the statement after it set sp again (mov, lea) each round. Such a
#   label is the chain's own: made by cjlt alone, reached only by the
#   chain's jumps (jcond) and by falling in, its address never taken, all
#   its jumps before it. It is watched (optw_s by the label's number: 1
#   watched, 2 its jumps had sp at optw_v, 3 not known, 4 kept): owjc, at
#   jcond, records what sp is at each jump to it, where nothing held moves
#   sp before the jump goes out (no push held by stage A, opt_a, opt_c, by
#   optpush.pl's state 60, no pop by optidx.pl's 41..43), else not known;
#   owpre, before the label, takes the way that falls in (dead after a jump,
#   opt_dead or a held jump elsewhere; else what sp is after what is held
#   is emitted, optflush kept from forgetting it), and keeps the label where
#   every way has sp at one value; owpost, after it, makes that what sp is.
#   A jump to a watched label already placed stops ttpc (there is none).
#
# The decisions depend only on the primitives' names and arguments and the
# labels' numbers, the same in both passes. Not inside compile time.
# Without -O every byte is as before (no label is watched).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

once(\$t, "  opt_insync:\n    reserve\n      8\n", "  opt_insync:\n    reserve\n      8\n  optw_s:\n    reserve\n      524288\n  optw_v:\n    reserve\n      4194304\n", 'opt_insync');
my $msg = 'ttpc: -O: a jump to a condition\'s true label after it (optcjl.pl)';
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
my $moff = xtab_add("    ascii\n      " . ($msg =~ s/ /\\x20/gr) . "\\x0a\n");

# ---- newlabel: not watched (after optloop.pl's clearing of its mark)
edit(\$t, 'newlabel', "        sd\n          0\n          zero\n          t2\n        ret\n", "        sd\n          0\n          zero\n          t2\n" . asm(8, "
    la optw_s t2
    add a0 t2 t2
    sb 0 zero t2
    ret
"));
# ---- cjlt: its new true label watched
edit(\$t, 'cjlt', "        call\n          newlabel\n", "        call\n          newlabel\n" . asm(8, "
    call owmark
"));
# ---- jcond: what sp is at a jump to a watched label
edit(\$t, 'jcond', "        call\n          osjc\n", "        call\n          osjc\n" . asm(8, "
    call owjc
"));
# ---- label: the decision before it, what sp is after it
edit(\$t, 'label', "        call\n          ospre\n", "        call\n          ospre\n" . asm(8, "
    call owpre
"), "          call\n            ospost\n", "          call\n            ospost\n" . asm(10, "
    ld 8 sp a0
    call owpost
"));
$t =~ s/^(      label:\n        comment\n)/$1          with -O a condition's true label (watched, optcjl.pl): what sp is kept where every way into it has one (owpre, owpost)\n/m or die "optcjl: label\n";

# (t1 the state of label a0 where -O is on outside compile time, else 0; t2 its slot)
my $st = "
    li 0 t1
    la opt_on t2
    ld 0 t2 t2
    beqz WS9 t2
    la ccs t2
    ld CC_jit t2 t2
    bnez WS9 t2
    la optw_s t2
    add a0 t2 t2
    lbu 0 t2 t1
    WS9:
";
my $f = '';
$f .= fn('owmark', "
    la opt_on t1
    ld 0 t1 t1
    beqz M9 t1
    la ccs t1
    ld CC_jit t1 t1
    bnez M9 t1
    la optw_s t1
    add a0 t1 t1
    li 1 t2
    sb 0 t2 t1
    M9:
    ret
", 6);
$f .= fn('owjc', "
    addi -32 sp sp
    sd 0 t3 sp
    sd 8 t4 sp
$st
    beqz J9 t1
    li 3 t3
    beq rel:J9 t3 t1
    li 4 t3
    beq rel:JD t3 t1
    la opt_spk t3
    ld 0 t3 t3
    beqz JX t3
    la opt_a t3
    ld 0 t3 t3
    bnez JX t3
    la opt_c t3
    ld 0 t3 t3
    bnez JX t3
    la optc_s t3
    ld 0 t3 t3
    li 60 t4
    beq rel:JX t4 t3
    li 41 t4
    blt rel:J1 t4 t3
    li 43 t4
    blt rel:J1 t3 t4
    la optx_p t4
    ld 0 t4 t4
    bnez JX t4
    J1:
    la opt_spv t3
    ld 0 t3 t3
    slli 3 a0 t4
    la optw_v t1
    add t4 t1 t4
    lbu 0 t2 t1
    li 1 t1
    lbu 0 t2 t0
    bne rel:J2 t1 t0
    sd 0 t3 t4
    li 2 t1
    sb 0 t1 t2
    j J9
    J2:
    ld 0 t4 t1
    beq rel:J9 t1 t3
    JX:
    li 3 t1
    sb 0 t1 t2
    J9:
    ld 0 sp t3
    ld 8 sp t4
    addi 32 sp sp
    ret
    JD:
" . $xadds->('    ', $moff, 'a1') . "
    li " . (length($msg) + 1) . " a2
    j die
", 6);
$f .= fn('owpre', "
    addi -144 sp sp
    sd 0 ra sp
    sd 8 a0 sp
    sd 16 a1 sp
    sd 24 a2 sp
    sd 32 a3 sp
    sd 40 a4 sp
    sd 48 a5 sp
    sd 56 t0 sp
    sd 64 t1 sp
    sd 72 t2 sp
    sd 80 t3 sp
    sd 88 t4 sp
    sd 96 t5 sp
    sd 104 t6 sp
    sd 112 s4 sp
    sd 120 s5 sp
$st
    li 1 t3
    beq rel:P1 t3 t1
    li 2 t3
    bne rel:P9 t3 t1
    P1:
    mv t1 s4
    la opt_dead t0
    ld 0 t0 s5
    la opt_jheld t0
    ld 0 t0 t0
    or t0 s5 s5
    la opt_inprim t0
    ld 0 t0 t1
    sd 128 t1 sp
    li 1 t1
    sd 0 t1 t0
    call optflush
    la opt_inprim t0
    ld 128 sp t1
    sd 0 t1 t0
    ld 8 sp a0
    la optw_s t2
    add a0 t2 t2
    slli 3 a0 t4
    la optw_v t3
    add t4 t3 t4
    bnez P5 s5
    la opt_spk t0
    ld 0 t0 t0
    beqz PX t0
    la opt_spv t0
    ld 0 t0 t0
    li 1 t1
    bne rel:P3 t1 s4
    sd 0 t0 t4
    j PK
    P3:
    ld 0 t4 t1
    bne rel:PX t1 t0
    j PK
    P5:
    li 1 t1
    beq rel:PX t1 s4
    PK:
    li 4 t1
    sb 0 t1 t2
    j P9
    PX:
    li 3 t1
    sb 0 t1 t2
    P9:
    ld 0 sp ra
    ld 8 sp a0
    ld 16 sp a1
    ld 24 sp a2
    ld 32 sp a3
    ld 40 sp a4
    ld 48 sp a5
    ld 56 sp t0
    ld 64 sp t1
    ld 72 sp t2
    ld 80 sp t3
    ld 88 sp t4
    ld 96 sp t5
    ld 104 sp t6
    ld 112 sp s4
    ld 120 sp s5
    addi 144 sp sp
    ret
", 6);
$f .= fn('owpost', "
$st
    li 4 t3
    bne rel:Q9 t3 t1
    slli 3 a0 t1
    la optw_v t2
    add t1 t2 t2
    ld 0 t2 t1
    la opt_spv t2
    sd 0 t1 t2
    li 1 t1
    la opt_spk t2
    sd 0 t1 t2
    la opt_spset t2
    sd 0 zero t2
    la opt_spdrop t2
    sd 0 zero t2
    Q9:
    ret
", 6);
my %cmt = (owmark => 'a0 a condition\'s true label just made (cjlt): watched (optw_s 1), with -O outside compile time (optcjl.pl); all kept but t1 t2',
    owjc => 'jcond\'s a0 label: where it is watched, what sp is at the jump (optw_v) where nothing held moves it first, else not known; a jump to one placed stops ttpc; all kept but t1 t2 (and t0: jcond keeps it)',
    owpre => 'a0 a label about to be placed: where it is watched, the way that falls in taken (dead, or what sp is once what is held is emitted): kept (4) where every way has sp at one value, else not (3); every register kept',
    owpost => 'a0 a label just placed: where it is kept, sp is optw_v\'s (opt_spk, opt_spv); a0 kept, t1 t2 t3 not');
$f =~ s/^(      (\w+):\n)/$1 . ($cmt{$2} ? "        comment\n          $cmt{$2}\n" : '')/mge;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

# optloop.pl: -O, no sp set again at the head of a loop (lane S3, item 6),
# after optspk.pl; run on ttpc.ff.
#
#   A label forgets what sp is (any way may come into it with another sp),
#   so the C layer sets it again after each (syncsp: x86_64 mov, lea; at
#   the head of a loop, each time round). The labels of a loop are another
#   case: while's and do while's continue label, for's top, continue and
#   body labels, do while's body label are reached only by the way that
#   falls into them, by the loop's own unconditional jumps (jump: the jump
#   back, do while's and for's jump into the body) and by continue (sejump,
#   after its cleanups). With -O such a label is marked with the loop's
#   depth (osmark, opt_ld by the label's number; newlabel clears it), and
#   every way into it sets sp = fp - depth first: label, before the label,
#   and jcond, before a cc_jmp to it, emit syncsp's li and cc_spfp of that
#   depth (ospre; label calls optjl first, as it did: a held jump to this
#   label is dropped before them, not one before a jump to it),
#   which optsync.pl leaves out where sp is that already, as it mostly is.
#   After the label sp is fp - depth, kept (ospost: opt_spk, opt_spv), so
#   the syncsp after it is left out. A conditional jump to a marked label
#   (jcond's other names) stops ttpc: the loops make none, and nothing
#   would set sp before it.
#
# The decisions depend only on the tree (the loops) and CC_depth, the same
# in both passes. Not inside compile time (CC_jit). Without -O every byte is
# as before (no label is marked; jcond and label do as before).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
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

# ---- the marks (8 bytes a label, as glabels) and the message
once(\$t, "  opt_insync:\n    reserve\n      8\n", "  opt_insync:\n    reserve\n      8\n  opt_ld:\n    reserve\n      4194304\n", 'opt_insync');
my $msg = 'ttpc: -O: a conditional jump to a loop\'s label (optloop.pl)';
my $moff = xtab_add("    ascii\n      " . ($msg =~ s/ /\\x20/gr) . "\\x0a\n");

# ---- newlabel: the new label unmarked
edit(\$t, 'newlabel', "        sb\n          0\n          t1\n          t2\n        ret\n", "        sb\n          0\n          t1\n          t2\n" . asm(8, "
    slli 3 a0 t1
    la opt_ld t2
    add t1 t2 t2
    sd 0 zero t2
    ret
"));

# ---- the loops mark their labels
edit(\$t, 'while', "        sd\n          CC_cont\n          s7\n          t0\n", "        sd\n          CC_cont\n          s7\n          t0\n" . asm(8, "
    mv s7 a0
    call osmark
"));
edit(\$t, 'forloop', "        call\n          newlabel\n        mv\n          a0\n          s7\n", "        call\n          newlabel\n        mv\n          a0\n          s7\n" . asm(8, "
    call osmark
"), "        sd\n          CC_cont\n          a0\n          t0\n", "        sd\n          CC_cont\n          a0\n          t0\n" . asm(8, "
    call osmark
"), "          call\n            newlabel\n          mv\n            a0\n            s8\n", "          call\n            newlabel\n          mv\n            a0\n            s8\n" . asm(10, "
    call osmark
"));
edit(\$t, 'dowhile', "        sd\n          CC_cont\n          s11\n          t0\n", "        sd\n          CC_cont\n          s11\n          t0\n" . asm(8, "
    mv s11 a0
    call osmark
    mv s7 a0
    call osmark
"));

# ---- label: sp set before a marked label, kept after it
edit(\$t, 'label', "      label:\n        addi\n", "      label:\n" . asm(8, "
    addi -32 sp sp
    sd 0 ra sp
    sd 8 a0 sp
    call optjl
    call ospre
    ld 0 sp ra
") . "        addi\n", "        L1:\n          ret\n", "        L1:\n" . asm(10, "
    sd 16 a0 sp
    sd 24 t2 sp
    ld 8 sp a0
    sd 0 ra sp
    call ospost
    ld 0 sp ra
    ld 16 sp a0
    ld 24 sp t2
    addi 32 sp sp
    ret
"));
$t =~ s/^(      label:\n)/$1        comment\n          with -O a loop's label (marked, optloop.pl): sp set before it (ospre), what sp is kept after it (ospost)\n/m or die "optloop: label\n";

# ---- jcond: sp set before a cc_jmp to a marked label; a conditional jump to one stops
edit(\$t, 'jcond', "      jcond:\n", "      jcond:\n" . asm(8, "
    addi -16 sp sp
    sd 0 ra sp
    sd 8 t0 sp
    call osjc
    ld 0 sp ra
    ld 8 sp t0
    addi 16 sp sp
"));

my $f = '';
# (a0 a label: its depth + 1 where it is marked and -O is on outside compile time, else 0; t1 t2)
my $marked = "
    la opt_on t1
    ld 0 t1 t1
    beqz MK0 t1
    la ccs t1
    ld CC_jit t1 t1
    bnez MK0 t1
    slli 3 a0 t1
    la opt_ld t2
    add t1 t2 t2
    ld 0 t2 t1
    j MK9
    MK0:
    li 0 t1
    MK9:
";
$f .= fn('osmark', "
    la opt_on t1
    ld 0 t1 t1
    beqz M9 t1
    la ccs t1
    ld CC_jit t1 t1
    bnez M9 t1
    la ccs t1
    ld CC_depth t1 t1
    addi 1 t1 t1
    slli 3 a0 t2
    la opt_ld t0
    add t2 t0 t0
    sd 0 t1 t0
    M9:
    ret
", 6);
$f .= fn('ospre', "
    addi -128 sp sp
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
$marked
    beqz P9 t1
    ld 8 sp a0
    slli 3 a0 t1
    la opt_ld t2
    add t1 t2 t2
    ld 0 t2 t1
    addi -1 t1 a0
    sub a0 zero a0
    li R_t0 a1
    la opt_insync t1
    li 1 t2
    sd 0 t2 t1
    call li
    la cc_sp_s0_t0 a0
    call seq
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
    addi 128 sp sp
    ret
", 6);
$f .= fn('ospost', "
$marked
    beqz Q9 t1
    addi -1 t1 t1
    sub t1 zero t1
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
$f .= fn('osjc', "
    addi -16 sp sp
    sd 0 ra sp
    sd 8 t2 sp
    la cc_j t1
    bne rel:J1 t1 t0
    call ospre
    j J9
    J1:
$marked
    beqz J9 t1
" . $xadds->('', $moff, 'a1') . "
    li " . (length($msg) + 1) . " a2
    j die
    J9:
    ld 0 sp ra
    ld 8 sp t2
    addi 16 sp sp
    ret
", 6);
my %cmt = (osmark => 'a0 a loop\'s label (with -O, outside compile time): marked with CC_depth + 1 (opt_ld), the depth every way into it has sp at (optloop.pl); a0 kept, t0 t1 t2 not',
    ospre => 'a0 a label: where it is marked, syncsp\'s li and cc_spfp of its depth (optsync.pl leaves them out where sp is that already), every register kept',
    ospost => 'a0 a label just placed: where it is marked, sp is fp - its depth (opt_spk, opt_spv); a0 kept, t1 t2 not',
    osjc => 'jcond\'s a0 label and t0 name: a cc_jmp to a marked label has sp set first (ospre); a conditional jump to one stops ttpc; all kept but t1');
$f =~ s/^(      (\w+):\n)/$1 . ($cmt{$2} ? "        comment\n          $cmt{$2}\n" : '')/mge;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

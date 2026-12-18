# optrot.pl: -O, loops tested at their bottom (lane S4, loop rotation),
# after optbj.pl; run on ttpc.ff.
#
#   A loop was compiled in the tree's order: while tested at its top and
#   jumped back from its bottom (each round a jump out not taken and a jump
#   back), for tested, jumped over its step into the body, jumped back to
#   the step and from there to the test (three jumps a round), do while
#   jumped over its test into the body and back to the test. With -O,
#   outside compile time, the body comes first and the test after it:
#     while c b:     jump T; B: b; C(continue): T: c, false to E; jump B; E:
#     do while c b:  B: b; C: c, false to E; jump B; E:
#     for i c s b:   i; jump T; B: b; C: s; T: c, false to E; jump B; E:
#   (for without a condition: i; B: b; C: s; jump B; E:), and stage E
#   (optbj.pl) makes the test's last jump and the jump back one: the other
#   condition's jump to B, one jump a round. The parts after them in the
#   tree are found first by item1, the extent of an item, as items has it
#   (a for's empty part is its one node); each, compiled where it goes, must
#   end there, else ttpc stops (optrchk). B, C and T are marked (osmark,
#   optloop.pl: every way into them sets sp first, sp kept after them), E
#   is watched (owmark, optif.pl) as before.
#
# The decisions depend only on the tree, the same in both passes. Without
# -O, and inside compile time, the loops are compiled as before.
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
my $msg = 'ttpc: -O: a loop\'s part does not end where item1 found it (optrot.pl)';
my $moff = xtab_add("    ascii\n      " . ($msg =~ s/ /\\x20/gr) . "\\x0a\n");

# ---- while, do while, for: with -O outside compile time, rotated
for my $k (['while', 'rwhile', 'WR0'], ['dowhile', 'rdowhile', 'DR0'], ['forloop', 'rforloop', 'FR0']) {
    my ($name, $to, $lab) = @$k;
    edit(\$t, $name, "      $name:\n        enter8\n", "      $name:\n" . asm(8, "
    la opt_on t0
    ld 0 t0 t0
    beqz $lab t0
    la ccs t0
    ld CC_jit t0 t0
    bnez $lab t0
    j $to
") . "        $lab:\n        enter8\n");
}

my $f = '';
# the body: CC_cur at a0, to CC_end (sp + $e: the group's end)
my $body = sub { my ($e) = @_; "
    la ccs t0
    sd CC_cur a0 t0
    ld $e sp t1
    sd CC_end t1 t0
    ld CC_cur t0 a0
    ld CC_end t0 a1
    li 0 a2
    call cjvpush
    call scoped
    call cjvpop
" };
# the condition at a0 (sp + $e the group's end), false to label s4: as while's
my $cond = sub { my ($p, $e) = @_; "
    la ccs t0
    sd CC_cur a0 t0
    ld $e sp t1
    sd CC_end t1 t0
    call cjok
    beqz ${p}X a0
    la cj_on t0
    li 1 t1
    sd 0 t1 t0
    li 1 a0
    call expr
    mv s4 a1
    call cjalias
    j ${p}Y
    ${p}X:
    li 1 a0
    call expr
    mv s4 a0
    call jzv
    ${p}Y:
" };

# rwhile: a0 the while's node (s7 the test's label, s8 the break label, s11 the body's;
# sp +0 the condition, +8 its end, +16 the group's end)
$f .= fn('rwhile', "
    enter8
    addi -32 sp sp
    mv a0 s4
    la ccs t0
    ld CC_brk t0 s5
    ld CC_cont t0 s6
    call newlabel
    mv a0 s7
    call newlabel
    call owmark
    mv a0 s8
    call newlabel
    mv a0 s11
    la ccs t0
    sd CC_brk s8 t0
    sd CC_cont s7 t0
    mv s7 a0
    call osmark
    mv s11 a0
    call osmark
    mv s4 a0
    call open
    mv a0 s9
    mv a1 s10
    la ccs t0
    ld CC_cur t0 a0
    sd 0 a0 sp
    ld CC_end t0 a1
    sd 16 a1 sp
    call item1
    sd 8 a0 sp
    mv s7 a0
    call jump
    mv s11 a0
    call label
    call syncsp
    ld 8 sp a0
" . $body->(16) . "
    mv s7 a0
    call label
    call syncsp
    mv s8 s4
    ld 0 sp a0
" . $cond->('WC', 16) . "
    ld 8 sp a0
    call optrchk
    mv s11 a0
    call jump
    mv s8 a0
    call label
    call syncsp
    mv s9 a0
    mv s10 a1
    call close
    la ccs t0
    sd CC_brk s5 t0
    sd CC_cont s6 t0
    addi 32 sp sp
    leave8
", 6);
# rdowhile: a0 the do while's node (s7 the body's label, s8 the break label, s11 the test's;
# sp +0 the condition, +8 its end, +16 the group's end)
$f .= fn('rdowhile', "
    enter8
    addi -32 sp sp
    mv a0 s4
    la ccs t0
    ld CC_brk t0 s5
    ld CC_cont t0 s6
    call newlabel
    mv a0 s7
    call newlabel
    call owmark
    mv a0 s8
    call newlabel
    mv a0 s11
    la ccs t0
    sd CC_brk s8 t0
    sd CC_cont s11 t0
    mv s11 a0
    call osmark
    mv s7 a0
    call osmark
    mv s4 a0
    call open
    mv a0 s9
    mv a1 s10
    la ccs t0
    ld CC_cur t0 a0
    sd 0 a0 sp
    ld CC_end t0 a1
    sd 16 a1 sp
    call item1
    sd 8 a0 sp
    mv s7 a0
    call label
    call syncsp
    ld 8 sp a0
" . $body->(16) . "
    mv s11 a0
    call label
    call syncsp
    mv s8 s4
    ld 0 sp a0
" . $cond->('DC', 16) . "
    ld 8 sp a0
    call optrchk
    mv s7 a0
    call jump
    mv s8 a0
    call label
    call syncsp
    mv s9 a0
    mv s10 a1
    call close
    la ccs t0
    sd CC_brk s5 t0
    sd CC_cont s6 t0
    addi 32 sp sp
    leave8
", 6);
# rforloop: a0 the for's node (s7 the test's label, s8 the body's, s11 1 where the condition is empty;
# sp +0 the condition, +8 the step, +16 the body, +24 the group's end)
$f .= fn('rforloop', "
    enter8
    addi -32 sp sp
    mv a0 s4
    la ccs t0
    ld CC_brk t0 s5
    ld CC_cont t0 s6
    mv s4 a0
    call open
    mv a0 s9
    mv a1 s10
    call peek
    beqz FB a0
    call stmt
    call newlabel
    mv a0 s7
    call osmark
    call newlabel
    call owmark
    la ccs t0
    sd CC_brk a0 t0
    call newlabel
    la ccs t0
    sd CC_cont a0 t0
    call osmark
    call newlabel
    mv a0 s8
    call osmark
    la ccs t0
    ld CC_cur t0 a0
    sd 0 a0 sp
    ld CC_end t0 a1
    sd 24 a1 sp
    call peek
    beqz FB a0
    call optremp
    mv a0 s11
    la ccs t0
    ld CC_cur t0 a0
    addi 8 a0 t1
    bnez F1 s11
    ld CC_end t0 a1
    call item1
    mv a0 t1
    F1:
    sd 8 t1 sp
    la ccs t0
    sd CC_cur t1 t0
    call peek
    beqz FB a0
    call optremp
    la ccs t0
    ld CC_cur t0 t1
    addi 8 t1 t1
    bnez F2 a0
    ld CC_cur t0 a0
    ld CC_end t0 a1
    call item1
    mv a0 t1
    F2:
    sd 16 t1 sp
    bnez F3 s11
    mv s7 a0
    call jump
    F3:
    mv s8 a0
    call label
    call syncsp
    ld 16 sp a0
" . $body->(24) . "
    la ccs t0
    ld CC_cont t0 a0
    call label
    call syncsp
    la ccs t0
    ld 8 sp t1
    sd CC_cur t1 t0
    ld 24 sp t1
    sd CC_end t1 t0
    call stmt
    ld 16 sp a0
    call optrchk
    mv s7 a0
    call label
    call syncsp
    bnez F4 s11
    la ccs t0
    ld CC_brk t0 s4
    ld 0 sp a0
" . $cond->('FC', 24) . "
    ld 8 sp a0
    call optrchk
    F4:
    mv s8 a0
    call jump
    la ccs t0
    ld CC_brk t0 a0
    call label
    call syncsp
    mv s9 a0
    mv s10 a1
    call close
    la ccs t0
    sd CC_brk s5 t0
    sd CC_cont s6 t0
    addi 32 sp sp
    leave8
    FB:
    mv s4 a0
    call bad
", 6);
# optremp: a0 a node: a0 1 when it is an empty part (no children, nothing or a lone :), as forloop's test
$f .= fn('optremp', "
    lbu NODE_children_len a0 t0
    bnez E0 t0
    lbu NODE_content_len a0 t0
    beqz E1 t0
    li 1 t1
    bne rel:E0 t1 t0
    ld NODE_content a0 t0
    lbu 0 t0 t0
    li 58 t1
    bne rel:E0 t1 t0
    E1:
    li 1 a0
    ret
    E0:
    li 0 a0
    ret
", 6);
# optrchk: a0 where the part just compiled must have ended (item1's): else ttpc stops; every register kept but t0 t1
$f .= fn('optrchk', "
    la ccs t0
    ld CC_cur t0 t0
    bne rel:K1 t0 a0
    ret
    K1:
" . $xadds->('    ', $moff, 'a1') . "
    li " . (length($msg) + 1) . " a2
    j die
", 6);
my %cmt = (rwhile => 'while with -O outside compile time (optrot.pl), a0 its node: jump to the test, the body, the test (continue\'s label), false to the break label, a jump to the body (stage E: one jump)',
    rdowhile => 'do while with -O outside compile time (optrot.pl), a0 its node: the body, the test (continue\'s label), false to the break label, a jump to the body (stage E: one jump)',
    rforloop => 'for with -O outside compile time (optrot.pl), a0 its node: the first part, a jump to the test (none without a condition), the body, the step (continue\'s label), the test, false to the break label, a jump to the body',
    optremp => 'a0 a node: a0 1 when it is an empty part of for (no children, and no text or a lone :), else 0',
    optrchk => 'a0 where the part of a loop just compiled must end (item1\'s extent, optrot.pl): else ttpc stops; every register kept but t0 t1');
$f =~ s/^(      (\w+):\n)/$1 . ($cmt{$2} ? "        comment\n          $cmt{$2}\n" : '')/mge;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

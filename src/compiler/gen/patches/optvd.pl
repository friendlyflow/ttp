# optvd.pl: -O, a register local's r = r + n in one instruction where V
# is not read after it (lane S4, V liveness), after optspt.pl; run with
# T=macros/<target>.ff.txt for riscv64, x86_64 and aarch64 (before
# optsh.pl's, which gives the new macro x86_64's short forms; then make
# refresh), then on ttpc.ff.
#
#   An expression statement's value is not read (i++; p += 8; the step of
#   a for), yet a local in a register went through V: cc_raddpi r n (V =
#   r + n; cc_raddxd r n the same), then cc_setreg r or cc_str_64 r (r =
#   V): x86_64 leaq 1(%rbx), %rax; movq %rax, %rbx, riscv64 addi a0, s1,
#   1; mv s1, a0 (2% of what roundtrip runs). The new macro cc_rincpi r
#   value is r = r + value: leaq value(r), r, addi r, r, value. Stage E
#   (optbj.pl) holds a cc_raddpi (state 4), then the cc_setreg or
#   cc_str_64 of its register (state 5; prim0's a2 the register, a1 the
#   count of arguments); stmt, after an expression statement, calls
#   optevd: where E holds the cc_raddpi, the stages before E emit what
#   they hold (opt_fn, stage E's part skipped: opte_v +400), then where E
#   holds the two they are cc_rincpi. Anything else, and a flush, emits
#   what it holds as it was. The value of a statement expression is its
#   declaration's, loaded after its statements (vgroup), so V is read
#   after no expression statement.
#
#   opte_v (now 512 bytes): +304 the cc_raddpi held, +352 the cc_setreg,
#   +400 1 while optevd flushes the stages before E.
#
# The decisions depend only on the primitives' names and arguments, the
# same in both passes. Not inside compile time. Without -O every byte is
# as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# ---- the macro (T=macros/<target>.ff.txt)
my %inc = (riscv64 => "    addi\n      value\n      r\n      r\n", x86_64 => "    leaq.m\n      value\n      r\n      r\n",
    aarch64 => "    addi\n      value\n      r\n      r\n");
if ($tf =~ m{macros/} && $tf =~ m{(?:^|/)(\w+)\.ff\.txt$}) {
    my $k = $1;
    if ($inc{$k}) {
        $t =~ s/^(  cc_raddpi:\n(?:    .*\n)+)/$1  cc_rincpi:\n    r\n    value\n$inc{$k}/m or die "optvd: no cc_raddpi in $tf\n";
        save();
    }
    exit;
}

sub xtab_add {
    my ($asc) = @_;
    $t =~ /^  optx_tab:\n((?:    ascii\n      .*\n)+)/m or die "no optx_tab (optidx.pl first)\n";
    my ($end, $body) = ($+[1], $1);
    my $off = 0;
    for my $l ($body =~ /^      (.*)$/mg) { next if $l eq '\e'; (my $b = $l) =~ s/\\(?:\\|n|x[0-9a-fA-F]{2})/X/g; $off += length $b }
    substr($t, $end, 0) = $asc;
    $off;
}
my $xadds = sub { my ($i, $o, $r) = @_; my $c = "${i}la optx_tab $r\n"; while ($o > 2000) { $c .= "${i}addi 2000 $r $r\n"; $o -= 2000 } "$c${i}addi $o $r $r" };
my $rinc = xtab_add("    ascii\n      cc_rincpi\\x00\n");

once(\$t, "  opte_v:\n    reserve\n      256\n", "  opte_v:\n    reserve\n      512\n", 'opte_v');

my $st = sub { my ($o) = @_; join '', map { "    sd " . ($o + 8 * $_) . " s" . (4 + $_) . " t0\n" } 0 .. 5 };
my $ld = sub { my ($o) = @_; join '', map { "    ld " . ($o + 8 * $_) . " t0 a$_\n" } 0 .. 5 };

# ---- opte: state 4 (a cc_raddpi held), 5 (and its register's cc_setreg)
edit(\$t, 'opte', asm(8, "E3:") . asm(8, "
    li 1 t2
    bne rel:E2 t2 t1
"), asm(8, "
    E3:
    li 4 t2
    bne rel:EV5 t2 t1
    mv s4 a0
    call optvdsr
    beqz E2 a0
    la opte_v t0
    ld 320 t0 t1
    bne rel:E2 t1 s6
" . $st->(352) . "
    li 5 t1
    sd 0 t1 t0
    li 1 t0
    leave8
    EV5:
    li 1 t2
    bne rel:E2 t2 t1
"), asm(8, "
    ES3:
    la opte_v t0
    ld 8 t0 t1
    beqz E9 t1
"), asm(8, "
    ES3:
    mv s4 a0
    call optvdra
    beqz EV0 a0
    la opte_v t0
" . $st->(304) . "
    li 4 t1
    sd 0 t1 t0
    li 1 t1
    la opt_held t0
    sd 0 t1 t0
    li 1 t0
    leave8
    EV0:
    la opte_v t0
    ld 8 t0 t1
    beqz E9 t1
"));
# ---- optefx: what states 4 and 5 hold emitted as it was
edit(\$t, 'optefx', asm(8, "
    sd 0 zero t0
    li 3 t1
    bne rel:FS t1 s4
"), asm(8, "
    sd 0 zero t0
    li 4 t1
    bne rel:FV t1 s4
" . $ld->(304) . "
    call opteem
    leave2
    FV:
    li 5 t1
    bne rel:FV9 t1 s4
" . $ld->(304) . "
    call opteem
    la opte_v t0
" . $ld->(352) . "
    call opteem
    leave2
    FV9:
    li 3 t1
    bne rel:FS t1 s4
"));
# ---- optef: nothing while optevd flushes the stages before E
edit(\$t, 'optef', asm(8, "
    li 1 a0
    j optefx
"), asm(8, "
    la opte_v t0
    ld 400 t0 t0
    beqz OF0 t0
    ret
    OF0:
    li 1 a0
    j optefx
"));
# ---- stmt: after an expression statement, V is not read
edit(\$t, 'stmt', asm(8, "
    L8:
    li 1 a0
    call expr
    j L9
"), asm(8, "
    L8:
    li 1 a0
    call expr
    call optevd
    j L9
"));

my $f = '';
$f .= fn('optevd', "
    la opte_v t0
    ld 0 t0 t1
    li 4 t2
    blt rel:VD9 t2 t1
    addi -16 sp sp
    sd 0 ra sp
    li 1 t1
    sd 400 t1 t0
    la opt_fn t1
    ld 0 t1 t1
    jalr 0 t1 ra
    la opte_v t0
    sd 400 zero t0
    ld 0 t0 t1
    beqz VD8 t1
    li 1 t2
    la opt_held t3
    sd 0 t2 t3
    li 5 t2
    bne rel:VD8 t2 t1
    sd 0 zero t0
    ld 312 t0 a1
    ld 320 t0 a2
    ld 328 t0 a3
    ld 336 t0 a4
    ld 344 t0 a5
" . $xadds->('    ', $rinc, 'a0') . "
    call opteem
    VD8:
    ld 0 sp ra
    addi 16 sp sp
    VD9:
    ret
", 6);
my $name = sub {
    my ($fn, $lab, @names) = @_;
    my $s = '';
    my $i = 0;
    for my $p (@names) {
        my $next = "$lab" . ++$i;
        $s .= join('', map { my $c = ord(substr("$p\0", $_, 1)); $c ? "    lbu $_ a0 t0\n    li $c t1\n    bne rel:$next t1 t0\n" : "    lbu $_ a0 t0\n    bnez $next t0\n" } 0 .. length($p));
        $s .= "    j ${lab}0\n    $next:\n";
    }
    $s .= "    li 0 a0\n    ret\n    ${lab}0:\n    li 1 a0\n    ret\n";
    fn($fn, $s, 6);
};
$f .= $name->('optvdra', 'R', 'cc_raddpi', 'cc_raddxd');
$f .= $name->('optvdsr', 'W', 'cc_setreg', 'cc_str_64');
my %cmt = (optevd => 'after an expression statement (stmt): V is not read; where stage E holds a cc_raddpi r n (opte_v state 4, 5), the stages before it emit what they hold, then where E holds it and the cc_setreg r after it (state 5) they are cc_rincpi r n (optvd.pl)',
    optvdra => 'a0 a name: a0 1 when it is cc_raddpi or cc_raddxd (V = r + n: optvd.pl), else 0',
    optvdsr => 'a0 a name: a0 1 when it is cc_setreg or cc_str_64 (optvd.pl), else 0');
$f =~ s/^(      (\w+):\n)/$1 . ($cmt{$2} ? "        comment\n          $cmt{$2}\n" : '')/mge;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

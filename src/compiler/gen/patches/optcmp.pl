# optcmp.pl: -O, a branch on the compare itself (lane S3), after opt.pl,
# setopt.pl, optdead.pl, optli.pl, optfold.pl, optsync.pl and optwide.pl;
# run on ttpc.ff (in src/compiler: it reads macros/<target>.ff.txt), then
# with T=macros/<target>.ff.txt (each target, then make refresh).
#
#   A condition was a value tested again at each level: x < y is cc_lt (on
#   x86_64 cmp, setl, movzbl), then cc_jz (test, je); && and || made each
#   operand 0 or 1 (cc_bool) and jumped on it, and the 0/1 of the whole was
#   tested once more. With -O:
#
#   stage C (optc, at the head of prim0, after opt's stages): a compare of
#   integers (cc_eq ... cc_geu) is held; cc_not after it makes it the
#   inverse compare, cc_bool leaves it (it is 0 or 1 already); a cc_jz or
#   cc_jnz after it that is a condition's (its name is optc_jzd's or
#   optc_jnzd's, by address: V is dead after it, on both ways) is one
#   cc_j<cond> target, the branch of the target on L <cond> V (x86_64 cmp,
#   jl; riscv64 the inverse branch over a jal; aarch64 cmp, the inverse
#   b.cond over a b; arm cmp, b<cond>); cc_not and cc_bool alone are held
#   too, before such a jump cc_not makes a cc_jz a cc_jnz and the reverse,
#   cc_bool goes; anything else emits what is held first, unchanged;
#
#   conditions as jumps (expr's cond mode): the condition of an if (as a
#   statement), while, do while and for is compiled with cj_on set: expr
#   at its top level (a record of cj_st) jumps on each operand of && and
#   ||: && to the false label of its chain of &&s, || to the true label
#   (placed after the last test), after which a new chain starts; the right operand
#   is what binds tighter than && (expr 4). An operand that is a : of one
#   expression (oneexpr), the whole operand (then &&, the end, or a node that
#   starts a new item), is compiled in cond mode itself (cjlam): it falls
#   through when true and jumps to its own false label, which becomes the
#   chain's (or is placed with it, cjalias) (the record's 2: tested, no
#   jump on it).
#   At the end expr tests the last operand (jzvd), places the true label and
#   returns the false label: if's own; while, do while and for place it with
#   their break label (cjalias: label places the labels waiting on it, in
#   both passes). A ? : after such jumps first makes them the value 0 or 1.
#   A case's test (case, casehi) jumps by jzd, a condition's too.
#
#   An if without else that is the last item of a group whose value can be
#   used (cj_vs: a function's not void, a value's group, an if's body when
#   that if is used so) keeps its condition as a value (no cond mode): its
#   value, when the condition is false, is the condition's 0 as without -O.
# The decisions depend only on the primitives' names and the tree: pass 1
# and pass 2 make the same. Not inside compile time (opt_on and not CC_jit,
# cjok). Without -O every byte is as before (jzvd and jnzvd emit cc_jz and
# cc_jnz as jzv and jnzv do).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my @cond = qw(eq ne lt ltu gt gtu le leu ge geu);
my @inv = (1, 0, 8, 9, 6, 7, 4, 5, 2, 3);

# ---- the macros of each target (T=macros/<target>.ff.txt)
if ($tf =~ m{(?:^|/)(riscv64|x86_64|aarch64|arm)\.ff\.txt$}) {
    my $k = $1;
    my %x86 = (eq => 'je', ne => 'jne', lt => 'jl', ltu => 'jb', gt => 'jg', gtu => 'ja', le => 'jle', leu => 'jbe', ge => 'jge', geu => 'jae');
    # riscv64: the branch over the jal where L <cond> V is false (rs2 rs1: rs1 <op> rs2)
    my %rv = (eq => 'bne a0 t0', ne => 'beq a0 t0', lt => 'bge a0 t0', ltu => 'bgeu a0 t0', gt => 'bge t0 a0',
        gtu => 'bgeu t0 a0', le => 'blt t0 a0', leu => 'bltu t0 a0', ge => 'blt a0 t0', geu => 'bltu a0 t0');
    my %a64 = (eq => 'ne', ne => 'eq', lt => 'ge', ltu => 'hs', gt => 'le', gtu => 'ls', le => 'gt', leu => 'hi', ge => 'lt', geu => 'lo');
    my %arm = (eq => 'beq', ne => 'bne', lt => 'blt', ltu => 'blo', gt => 'bgt', gtu => 'bhi', le => 'ble', leu => 'bls', ge => 'bge', geu => 'bhs');
    my $m = '';
    for my $c (@cond) {
        my $body = $k eq 'x86_64' ? "cmpq rax r10\n$x86{$c} target"
            : $k eq 'riscv64' ? do { my ($op, @r) = split ' ', $rv{$c}; "$op 8 @r\njal rel:target zero" }
            : $k eq 'aarch64' ? "subs x0 x9 xzr\nb.$a64{$c} 8\nb rel:target"
            : "cmp r0 r12\n$arm{$c} arel:target";
        my $f = fn("cc_j$c", "target\n$body");
        $f =~ s/^(\s+)arel:target$/$1arel\n$1  target/m;
        $m .= $f;
    }
    my $line = "    cc_jeq ... cc_jgeu target (optcmp.pl): to target if L <cond> V, as cc_eq ... cc_geu and a cc_jnz do (with -O stage C makes a compare and a condition's jump one of them).\n";
    $t =~ s/^(opt:\n  comment\n(?:    .*\n)+)/$1$line/m or die "optcmp: no opt: group in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$m/m or die "optcmp: no opt: group in $tf\n";
    save();
    exit;
}

# ---- the variables (bss): after opt_jbuf
once(\$t, "  opt_jbuf:\n    reserve\n      48\n", "  opt_jbuf:\n    reserve\n      48\n" . join('', map { "  $_->[0]:\n    reserve\n      $_->[1]\n" }
    [optc_s => 8], [optc_in => 8], [cj_on => 8], [cj_aln => 8], [cj_al => 16 * 1024], [cj_n => 8], [cj_st => 32 * 256], [cj_vn => 8], [cj_vs => 2048]), 'opt_jbuf');

# ---- the names, in the variables of layer 2, before pair_args (layer 1, cc_loads', is full)
my $cmp = join '', map { "cc_$_" . ('\x00' x (8 - length "cc_$_")) } @cond;
my $br = join '', map { "cc_j$_" . ('\x00' x (8 - length "cc_j$_")) } @cond;
my $inv = join '', map { sprintf '\x%02x', $_ } @inv;
once(\$t, "  pair_args:\n", join('', map { "  $_->[0]:\n    ascii\n      $_->[1]\n" }
    [optc_cmp => $cmp], [optc_br => $br], [optc_inv => $inv], [optc_nm => 'cc_not\x00'], [optc_bl => 'cc_bool\x00'],
    [optc_jzd => '\x01cc_jz\x00'], [optc_jnzd => '\x01cc_jnz\x00']) . "  align\n    8\n  pair_args:\n", 'pair_args');

# ---- optsync's list of what leaves sp alone: again, with the new macros
{
    my (%all, %kill, %body);
    for my $k (qw(riscv64 x86_64 aarch64 arm)) {
        open my $h, '<', "macros/$k.ff.txt" or die "optcmp: macros/$k.ff.txt: $!\n";
        my ($g, $m, $op, $last);
        my $done = sub {
            $kill{$m}++ if defined $op && $op =~ /^(jal|jalr)$/ && ($last // '') ne 'zero';
            $op = $last = undef;
        };
        while (<$h>) {
            if (/^(\S+):$/) { $done->() if defined $m; $g = $1; $m = undef; next }
            if (/^  (\S+):$/) { $done->() if defined $m; $m = "$k $1"; $all{$1}++ if $g eq 'c' || $g eq 'opt'; next }
            next unless defined $m;
            if (/^( +)(\S+)$/) {
                my ($i, $w) = (length $1, $2);
                if ($i == 4) { $done->(); $op = $w } elsif ($i == 6) { $last = $w }
                $kill{$m}++ if $w =~ /^(sp|rsp|esp|wsp)$/
                    || ($i == 4 && $w =~ /^(push\S*|pop\S*|call\S*|leave|enter|ret|retr|bl|blr|blx|svc|ecall|syscall|stm\S*|ldm\S*)$/);
                push @{ $body{$m} }, $w;
            }
        }
        $done->() if defined $m;
    }
    for (my $more = 1; $more;) {
        $more = 0;
        for my $m (keys %body) {
            next if $kill{$m};
            my ($k) = split ' ', $m;
            if (grep { $kill{"$k $_"} } @{ $body{$m} }) { $kill{$m}++; $more = 1 }
        }
    }
    my %dead = map { (split ' ')[1] => 1 } keys %kill;
    my @keep = sort grep { !$dead{$_} } keys %all;
    die "optcmp: cc_jlt not in the macros (T=macros/<target>.ff.txt first)\n" unless grep { $_ eq 'cc_jlt' } @keep;
    sub h { my $h = 0; $h = ($h * 31 + ord) & 0xffffffff for split //, $_[0]; $h & 511 }
    my (@slot, $blob, $off) = ((0) x 512);
    $blob = "\\x00"; $off = 1;
    for my $n (@keep) {
        my $i = h($n);
        $i = ($i + 1) & 511 while $slot[$i];
        $slot[$i] = $off;
        $blob .= "$n\\x00"; $off += length($n) + 1;
    }
    die "optcmp: the names are past 32 KiB\n" if $off > 32767;
    my $tab = '';
    for my $d (0 .. 127) {
        my $v = join "", map { sprintf "%04x", $slot[4 * $d + 3 - $_] } 0 .. 3;
        $tab .= "    dword\n      0x$v\n";
    }
    my @nm;
    while (length $blob > 200) { $blob =~ s/^(.{180,200}?\\x00)//s or $blob =~ s/^(.{200})//s; push @nm, $1 }
    push @nm, $blob if length $blob;
    my $nm = join '', map { "    ascii\n      $_\n" } @nm;
    $t =~ s/^  opt_spnm:\n.*?^  opt_spht:\n(?:    dword\n      0x[0-9a-f]+\n){128}/  opt_spnm:\n$nm  align\n    8\n  opt_spht:\n$tab/ms or die "optcmp: optsync's table\n";
}

# ---- prim0: stage C first (with -O, outside compile time, not its own)
edit(\$t, 'prim0', "        bnez\n          Z9\n          t0\n        la\n          opt_syn\n          t0\n", "        bnez\n          Z9\n          t0\n" . asm(8, "
    la optc_in t0
    ld 0 t0 t0
    bnez ZQ t0
    j optc
    ZQ:
") . "        la\n          opt_syn\n          t0\n");
$t =~ s/^(      prim0:\n        comment\n)/$1          with -O stage C first (optc): a compare held, made one branch with a condition's cc_jz or cc_jnz after it (optcmp.pl)\n/m or die;

# ---- F0 (optflush): stage C's last
edit(\$t, 'opt', "          call\n            EJ\n          la\n            opt_held\n", "          call\n            EJ\n          call\n            optcf\n          la\n            opt_held\n");

# ---- each pass and generic's compile: none
# (generic's, at 8, only what is held: it compiles inside an expression,
# whose condition records and labels waiting go on)
my $n = ($t =~ s/^( +)(la\n\1  opt_insync\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n)/$1 . $2 . join('', map { "$1la\n$1  $_\n$1  t0\n$1sd\n$1  0\n$1  zero\n$1  t0\n" } (length $1 == 8 ? qw(optc_s) : qw(optc_s optc_in cj_on cj_aln cj_n cj_vn)))/mge);
$n == 2 or die "optcmp: the resets: $n\n";

# ---- label: the labels that wait on this one (cjalias) too
edit(\$t, 'label', "        la\n          pass\n          t0\n", asm(8, "
    la cj_aln t0
    ld 0 t0 t0
    beqz LA9 t0
    addi -128 sp sp
    sd 0 ra sp
    sd 8 a0 sp
    sd 16 a1 sp
    sd 24 a2 sp
    sd 32 a3 sp
    sd 40 a4 sp
    sd 48 a5 sp
    sd 72 t3 sp
    sd 80 t4 sp
    sd 88 t5 sp
    sd 96 t6 sp
    call cjplace
    ld 0 sp ra
    ld 8 sp a0
    ld 16 sp a1
    ld 24 sp a2
    ld 32 sp a3
    ld 40 sp a4
    ld 48 sp a5
    ld 72 sp t3
    ld 80 sp t4
    ld 88 sp t5
    ld 96 sp t6
    addi 128 sp sp
    LA9:
") . "        la\n          pass\n          t0\n");

# ---- jzvd, jnzvd: jzv and jnzv by the condition's names (with the functions below: cc's layer 3 is full)
my $jz = '';
for my $p (['jzv', 'jzvd', 'cc_bnez8', 'optc_jzd'], ['jnzv', 'jnzvd', 'cc_beqz8', 'optc_jnzd']) {
    my ($from, $to) = find(\$t, $p->[0]);
    my $f = substr($t, $from, $to - $from);
    $f =~ s/^(      )$p->[0]:\n/$1$p->[1]:\n        comment\n          as $p->[0], the jump a condition's (optcmp.pl: V is dead after it, stage C may make it one branch with a compare)\n/ or die;
    once(\$f, "        la\n          $p->[2]\n          t0\n", "        la\n          $p->[3]\n          t0\n", $p->[1]);
    $jz .= $f;
}

# ---- jzd: jz by the condition's name, for a case's test (switch): at the
# next case's test V is the case's value again, after the test the body
$jz .= fn('jzd', "
    la optc_jzd t0
    j jcond
", 6);
$jz =~ s/^(      jzd:\n)/$1        comment\n          as jz, the jump a condition's (optcmp.pl: V is dead after it)\n/m;
edit(\$t, 'case', "        sd\n          CC_swnext\n          a0\n          t0\n        call\n          jz\n", "        sd\n          CC_swnext\n          a0\n          t0\n        call\n          jzd\n");
edit(\$t, 'casehi', "        ld\n          CC_swnext\n          t0\n          a0\n        call\n          jz\n", "        ld\n          CC_swnext\n          t0\n          a0\n        call\n          jzd\n");

# ---- the callers: if (a statement), while, do while, for
my $cjset = "
    la cj_on t0
    li 1 t1
    sd 0 t1 t0
";
edit(\$t, 'if', asm(8, "
    li 1 a0
    call expr
    call newlabel
    mv a0 s7
    call jzv
"), asm(8, "
    bnez IFX s9
    mv s5 a0
    mv s6 a1
    call cjif
    beqz IFX a0
    $cjset
    li 1 a0
    call expr
    mv a0 s7
    j IFY
    IFX:
    li 1 a0
    call expr
    call newlabel
    mv a0 s7
    call jzv
    IFY:
"));
for my $w ('while', 'dowhile') {
    edit(\$t, $w, asm(8, "
        li 1 a0
        call expr
        mv s8 a0
        call jzv
    "), asm(8, "
        call cjok
        beqz WHX a0
        $cjset
        li 1 a0
        call expr
        mv s8 a1
        call cjalias
        j WHY
        WHX:
        li 1 a0
        call expr
        mv s8 a0
        call jzv
        WHY:
    "));
}
edit(\$t, 'forloop', asm(8, "
    L1:
    li 1 a0
    call expr
    la ccs t0
    ld CC_brk t0 a0
    call jzv
"), asm(8, "
    L1:
    call cjok
    beqz FX a0
    $cjset
    li 1 a0
    call expr
    la ccs t0
    ld CC_brk t0 a1
    call cjalias
    j L2
    FX:
    li 1 a0
    call expr
    la ccs t0
    ld CC_brk t0 a0
    call jzv
"));

# ---- whether the value of a group's last item can be used (cj_vs, a byte a
# group, 1 when it can, none: 1): an if without else that is the last item
# of such a group keeps its condition's value (no cond mode), as without
# -O; a loop's and a switch's bodies and a case's are not, a void
# function's body is not, a value's group is, an if's bodies are when the
# if is (its value used and it the last item)
my $sc = "        call\n          scoped\n";
for my $w ('while', 'dowhile', 'forloop', 'switch') {
    my ($from, $to) = find(\$t, $w);
    my $e = substr($t, $from, $to - $from);
    my $n = ($e =~ s/^( +)call\n\1  scoped\n/$1li\n$1  0\n$1  a2\n$1call\n$1  cjvpush\n$1call\n$1  scoped\n$1call\n$1  cjvpop\n/mg);
    $n == 1 or die "optcmp: $w: scoped $n\n";
    substr($t, $from, $to - $from) = $e;
}
for my $w (['decl', 'scoped', 1], ['fnbody', 'stmts', -1], ['vgroup', 'stmts', 1], ['case', 'stmts', 0], ['default', 'stmts', 0],
        ['seemit', 'stmts', 1], ['ehlp', 'stmts', 1], ['segoto', 'stmts', 1]) {
    my ($f, $c, $v) = @$w;
    my ($from, $to) = find(\$t, $f);
    my $e = substr($t, $from, $to - $from);
    my $n = ($e =~ s/^( +)call\n\1  \Q$c\E\n/($v < 0 ? "$1call\n$1  cjvfn\n" : "$1li\n$1  $v\n$1  a2\n$1call\n$1  cjvpush\n") . "$1call\n$1  $c\n$1call\n$1  cjvpop\n"/mge);
    $n == 1 or die "optcmp: $f: $c $n\n";
    substr($t, $from, $to - $from) = $e;
}
{
    my $body = asm(8, "
    mv s5 a0
    mv s6 a1
    mv s9 a2
    call cjbody
    ");
    edit(\$t, 'if', "        la\n          ccs\n          t0\n        ld\n          CC_cur\n          t0\n          a0\n        ld\n          CC_end\n          t0\n          a1\n        call\n          scoped\n",
        $body . "        la\n          ccs\n          t0\n        ld\n          CC_cur\n          t0\n          a0\n        ld\n          CC_end\n          t0\n          a1\n        call\n          scoped\n        call\n          cjvpop\n",
        "        mv\n          s8\n          a0\n        call\n          group\n", $body . "        mv\n          s8\n          a0\n        call\n          group\n        call\n          cjvpop\n");
}

# ---- expr: cond mode. Its state is a record of cj_st (expr's sp, then 1, or
# 2 when the last operand was tested; the true label + 1; the false label of
# the chain + 1), pushed where cj_on is set, found by expr's sp (cjme, sp
# handed over), popped at the end (cjend): the registers expr does not use
# are not kept by all it calls.
edit(\$t, 'expr',
    "      expr:\n        enter8\n        mv\n          a0\n          s4\n",
    "      expr:\n        comment\n          with -O a condition's (cj_on, a record of cj_st): && and || jump on each operand, the false label returned (optcmp.pl)\n        enter8\n        mv\n          a0\n          s4\n" . asm(8, "
    la cj_on t0
    ld 0 t0 t1
    bnez CJE t1
    CJE0:
    "),
    asm(8, "
    L6:
    li OP_and t0
    beq rel:L7 t0 s5
    li OP_or t0
    beq rel:L7 t0 s5
    "), asm(8, "
    L6:
    li OP_and t0
    beq rel:CJ7 t0 s5
    li OP_or t0
    beq rel:CJ7 t0 s5
    "),
    "        L7:\n", asm(8, "
    CJ7:
    mv sp a0
    call cjme
    beqz L7 a0
    li OP_and t0
    bne rel:CJ71 t0 s5
    call cjand
    j CJ73
    CJ71:
    call cjor
    CJ73:
    call cjopnd
    bnez L5 a0
    li OP_and t0
    la cc_prec t1
    add t0 t1 t1
    lbu 0 t1 a0
    addi -47 a0 a0
    call expr
    j L5
    ") . "        L7:\n",
    "        L9:\n          leave8\n", asm(8, "
    L9:
    mv a0 t4
    mv sp a0
    call cjme
    bnez CJ9 a0
    mv t4 a0
    leave8
    CJ9:
    call cjend
    leave8
    CJE:
    sd 0 zero t0
    mv sp a0
    call cjpush
    call cjopnd
    bnez L5 a0
    mv s4 a0
    j CJE0
    "),
    asm(8, "
    W1:
    li 1 t0
    bgt L9 t0 s4
    call next
    "), asm(8, "
    W1:
    li 1 t0
    bgt L9 t0 s4
    mv sp a0
    call cjme
    beqz W1N a0
    call cjmat
    W1N:
    call next
    "));

# ---- the functions, in cc after opt
my $f = $jz;
$f .= fn('cjok', "
    la opt_on t0
    ld 0 t0 a0
    beqz CK9 a0
    la ccs t0
    ld CC_jit t0 t0
    seqz t0 a0
    CK9:
    ret
", 6);
$f .= fn('cjrec', "
    enter1
    call peek
    beqz CR0 a0
    call oneexpr
    beqz CR0 a0
    call post2
    bnez CR0 a0
    call op2
    bltz CR1 a0
    li OP_and t0
    bne rel:CR0 t0 a0
    CR1:
    li 1 a0
    leave1
    CR0:
    li 0 a0
    leave1
", 6);
$f .= fn('cjlam', "
    enter3
    call open
    mv a0 s4
    mv a1 s5
    $cjset
    li 1 a0
    call expr
    mv a0 s6
    call peek
    beqz CL1 a0
    call bad
    CL1:
    mv s4 a0
    mv s5 a1
    call close
    mv s6 a0
    leave3
", 6);
$f .= fn('cjvpush', "
    la cj_vn t0
    ld 0 t0 t1
    li 2000 t2
    bge rel:VU9 t2 t1
    la cj_vs t2
    add t1 t2 t2
    sb 0 a2 t2
    addi 1 t1 t1
    sd 0 t1 t0
    ret
    VU9:
    li 0 a0
    j bad
", 6);
$f .= fn('cjvfn', "
    la ccs t0
    ld CC_rty t0 t1
    sltu t1 zero a2
    j cjvpush
", 6);
$f .= fn('cjvpop', "
    la cj_vn t0
    ld 0 t0 t1
    addi -1 t1 t1
    sd 0 t1 t0
    ret
", 6);
$f .= fn('cjvtop', "
    la cj_vn t0
    ld 0 t0 t1
    li 1 a0
    beqz VT9 t1
    la cj_vs t0
    add t1 t0 t0
    lbu -1 t0 a0
    VT9:
    ret
", 6);
$f .= fn('cjlast', "
    enter3
    mv a0 s4
    mv a1 s5
    li 0 s6
    bgeu rel:LL8 s5 s4
    ld 0 s4 a0
    call kwof
    li KW_else t0
    beq rel:LL0 t0 a0
    li KW_elseif t0
    bne rel:LL1 t0 a0
    LL0:
    li 1 s6
    LL1:
    bgeu rel:LL8 s5 s4
    ld 0 s4 a0
    call kwof
    li KW_else t0
    beq rel:LL2 t0 a0
    li KW_elseif t0
    beq rel:LL2 t0 a0
    mv s6 a0
    leave3
    LL2:
    addi 8 s4 s4
    j LL1
    LL8:
    addi 2 s6 a0
    leave3
", 6);
$f .= fn('cjif', "
    enter2
    mv a0 s4
    mv a1 s5
    call cjok
    beqz CF9 a0
    mv s4 a0
    mv s5 a1
    call cjlast
    andi 1 a0 t1
    bnez CF1 t1
    andi 2 a0 t1
    beqz CF1 t1
    call cjvtop
    seqz a0 a0
    leave2
    CF1:
    li 1 a0
    CF9:
    leave2
", 6);
$f .= fn('cjbody', "
    enter3
    mv a0 s4
    mv a1 s5
    li 1 s6
    bnez CB1 a2
    call cjlast
    andi 2 a0 s6
    beqz CB1 s6
    call cjvtop
    mv a0 s6
    CB1:
    mv s6 a2
    call cjvpush
    mv s4 a0
    mv s5 a1
    leave3
", 6);
$f .= fn('cjpush', "
    la cj_n t0
    ld 0 t0 t1
    li 256 t2
    bge rel:CU9 t2 t1
    addi 1 t1 t2
    sd 0 t2 t0
    slli 5 t1 t1
    la cj_st t0
    add t1 t0 t0
    sd 0 a0 t0
    li 1 t1
    sd 8 t1 t0
    sd 16 zero t0
    sd 24 zero t0
    ret
    CU9:
    li 0 a0
    j bad
", 6);
$f .= fn('cjtop', "
    la cj_n t0
    ld 0 t0 t1
    addi -1 t1 t1
    slli 5 t1 t1
    la cj_st a0
    add t1 a0 a0
    ret
", 6);
$f .= fn('cjme', "
    mv a0 t2
    la cj_n t0
    ld 0 t0 t1
    li 0 a0
    beqz CM9 t1
    addi -1 t1 t1
    slli 5 t1 t1
    la cj_st t0
    add t1 t0 t0
    ld 0 t0 t1
    bne rel:CM9 t1 t2
    mv t0 a0
    CM9:
    ret
", 6);
$f .= fn('cjln', "
    enter1
    call cjtop
    ld 24 a0 t1
    bnez CN1 t1
    mv a0 s4
    call newlabel
    addi 1 a0 t1
    sd 24 t1 s4
    CN1:
    addi -1 t1 a0
    leave1
", 6);
$f .= fn('cjlt', "
    enter1
    call cjtop
    ld 16 a0 t1
    bnez CT1 t1
    mv a0 s4
    call newlabel
    addi 1 a0 t1
    sd 16 t1 s4
    CT1:
    addi -1 t1 a0
    leave1
", 6);
$f .= fn('cjand', "
    enter1
    call cjtop
    ld 8 a0 t1
    li 1 t2
    sd 8 t2 a0
    li 2 t0
    beq rel:CD9 t0 t1
    call cjln
    call jzvd
    CD9:
    leave1
", 6);
$f .= fn('cjor', "
    enter1
    call cjtop
    ld 8 a0 t1
    li 1 t2
    sd 8 t2 a0
    li 2 t0
    bne rel:CO1 t0 t1
    call cjlt
    call jump
    j CO2
    CO1:
    call cjlt
    call jnzvd
    CO2:
    call cjtop
    ld 24 a0 t1
    beqz CO9 t1
    sd 24 zero a0
    addi -1 t1 a0
    call label
    CO9:
    leave1
", 6);
$f .= fn('cjopnd', "
    enter1
    call cjrec
    beqz CP9 a0
    call next
    call cjlam
    mv a0 s4
    call cjtop
    li 2 t1
    sd 8 t1 a0
    ld 24 a0 t1
    bnez CP1 t1
    addi 1 s4 t1
    sd 24 t1 a0
    li 1 a0
    leave1
    CP1:
    mv s4 a0
    addi -1 t1 a1
    call cjalias
    li 1 a0
    CP9:
    leave1
", 6);
$f .= fn('cjend', "
    enter1
    call cjtop
    ld 8 a0 t1
    li 2 t0
    beq rel:CE1 t0 t1
    call cjln
    call jzvd
    CE1:
    call cjtop
    ld 16 a0 t1
    beqz CE2 t1
    addi -1 t1 a0
    call label
    CE2:
    call cjtop
    ld 24 a0 s4
    la cj_n t0
    ld 0 t0 t1
    addi -1 t1 t1
    sd 0 t1 t0
    addi -1 s4 a0
    leave1
", 6);
$f .= fn('cjmat', "
    enter1
    call cjtop
    ld 8 a0 t1
    li 2 t0
    beq rel:MA1 t0 t1
    ld 16 a0 t2
    ld 24 a0 t3
    or t2 t3 t2
    beqz MA9 t2
    call cjln
    call jzvd
    MA1:
    call cjtop
    ld 16 a0 t1
    beqz MA2 t1
    addi -1 t1 a0
    call label
    MA2:
    li 1 a0
    li R_a0 a1
    call li
    call newlabel
    mv a0 s4
    call jump
    call cjtop
    ld 24 a0 a0
    addi -1 a0 a0
    call label
    li 0 a0
    li R_a0 a1
    call li
    mv s4 a0
    call label
    li TY_LONG a0
    call setty
    call cjtop
    sd 16 zero a0
    sd 24 zero a0
    li 1 t1
    sd 8 t1 a0
    MA9:
    leave1
", 6);
$f .= fn('cjalias', "
    la cj_aln t0
    ld 0 t0 t1
    li 1024 t2
    bge rel:CA9 t2 t1
    la cj_al t3
    slli 4 t1 t4
    add t4 t3 t3
    sd 0 a0 t3
    sd 8 a1 t3
    addi 1 t1 t1
    sd 0 t1 t0
    ret
    CA9:
    li 0 a0
    j bad
", 6);
$f .= fn('cjplace', "
    enter3
    mv a0 s4
    CP0:
    la cj_aln t0
    ld 0 t0 s5
    CP1:
    beqz CP9 s5
    addi -1 s5 s5
    la cj_al t0
    slli 4 s5 t1
    add t1 t0 t0
    ld 8 t0 t1
    bne rel:CP1 t1 s4
    ld 0 t0 s6
    la cj_aln t1
    ld 0 t1 t2
    addi -1 t2 t2
    sd 0 t2 t1
    la cj_al t3
    slli 4 t2 t4
    add t4 t3 t3
    ld 0 t3 t4
    sd 0 t4 t0
    ld 8 t3 t4
    sd 8 t4 t0
    mv s6 a0
    call label
    j CP0
    CP9:
    leave3
", 6);
$f .= fn('optc', "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    mv a4 s8
    mv a5 s9
    la optc_s t0
    ld 0 t0 s10
    la optc_jzd t0
    addi 1 t0 t0
    beq rel:OCZ t0 s4
    la optc_jnzd t0
    addi 1 t0 t0
    beq rel:OCN t0 s4
    bnez OCX s5
    mv s4 a0
    la optc_nm a2
    call cstreq
    bnez OCNOT a0
    mv s4 a0
    la optc_bl a2
    call cstreq
    bnez OCBOOL a0
    li 0 s11
    OC1:
    li 10 t0
    bge rel:OCX t0 s11
    slli 3 s11 t1
    la optc_cmp a2
    add t1 a2 a2
    mv s4 a0
    call cstreq
    bnez OCC a0
    addi 1 s11 s11
    j OC1
    OCC:
    call optcf
    addi 1 s11 s10
    j OCH
    OCNOT:
    beqz OCN1 s10
    li 11 t0
    beq rel:OCN2 t0 s10
    li 12 t0
    beq rel:OCN1 t0 s10
    la optc_inv t0
    add s10 t0 t0
    lbu -1 t0 t1
    addi 1 t1 s10
    j OCH
    OCN1:
    li 11 s10
    j OCH
    OCN2:
    li 12 s10
    j OCH
    OCBOOL:
    bnez OCH s10
    li 12 s10
    OCH:
    la optc_s t0
    sd 0 s10 t0
    la opt_held t0
    li 1 t1
    sd 0 t1 t0
    leave8
    OCZ:
    beqz OCX s10
    li 11 t0
    beq rel:OCZ1 t0 s10
    li 12 t0
    beq rel:OCE0 t0 s10
    la optc_inv t0
    add s10 t0 t0
    lbu -1 t0 t1
    j OCB
    OCZ1:
    la optc_jnzd s4
    addi 1 s4 s4
    j OCE0
    OCN:
    beqz OCX s10
    li 11 t0
    beq rel:OCN3 t0 s10
    li 12 t0
    beq rel:OCE0 t0 s10
    addi -1 s10 t1
    j OCB
    OCN3:
    la optc_jzd s4
    addi 1 s4 s4
    j OCE0
    OCB:
    slli 3 t1 t1
    la optc_br s4
    add t1 s4 s4
    OCE0:
    la optc_s t0
    sd 0 zero t0
    j OCE
    OCX:
    call optcf
    OCE:
    la optc_in t0
    li 1 t1
    sd 0 t1 t0
    mv s4 a0
    mv s5 a1
    mv s6 a2
    mv s7 a3
    mv s8 a4
    mv s9 a5
    call prim0
    la optc_in t0
    sd 0 zero t0
    leave8
", 6);
$f .= fn('optcf', "
    la optc_s t0
    ld 0 t0 t1
    bnez OF1 t1
    ret
    OF1:
    sd 0 zero t0
    addi -16 sp sp
    sd 0 ra sp
    li 11 t2
    la optc_nm a0
    beq rel:OF2 t2 t1
    li 12 t2
    la optc_bl a0
    beq rel:OF2 t2 t1
    addi -1 t1 t1
    slli 3 t1 t1
    la optc_cmp a0
    add t1 a0 a0
    OF2:
    li 0 a1
    li 0 a5
    la optc_in t0
    li 1 t1
    sd 0 t1 t0
    call prim0
    la optc_in t0
    sd 0 zero t0
    ld 0 sp ra
    addi 16 sp sp
    ret
", 6);
my $cm = "        comment\n";
$f =~ s/^(      cjok:\n)/$1${cm}          with -O and outside compile time: a0 1, a condition may be compiled in cond mode (optcmp.pl)\n/m;
$f =~ s/^(      cjrec:\n)/$1${cm}          a0 1 when the node at CC_cur is a : of one expression that is a whole operand of && (then &&, the end, or a new item)\n/m;
$f =~ s/^(      cjlam:\n)/$1${cm}          the : a0 as a condition (cond mode): falls through when true, a0 the label it jumps to when false\n/m;
$f =~ s/^(      cjvpush:\n)/$1${cm}          a2 (1 or 0) pushed on cj_vs: whether the value of the last item of the group begun can be used; a0 a1 kept\n/m;
$f =~ s/^(      cjvfn:\n)/$1${cm}          cjvpush of a function's body: 1 unless it is void (CC_rty 0)\n/m;
$f =~ s/^(      cjvpop:\n)/$1${cm}          the last of cj_vs dropped; a0 a1 kept\n/m;
$f =~ s/^(      cjvtop:\n)/$1${cm}          a0 the last of cj_vs, 1 when there is none\n/m;
$f =~ s/^(      cjlast:\n)/$1${cm}          a0..a1 the siblings after an if: a0 1 when an else or else if comes first, + 2 when nothing but those follows (the if is the last item)\n/m;
$f =~ s/^(      cjif:\n)/$1${cm}          a0 1 when the if (a statement) whose siblings after it are a0..a1 may have its condition in cond mode: cjok, and an else, or not the last item, or its group's value unused\n/m;
$f =~ s/^(      cjbody:\n)/$1${cm}          an if's body begun (a0..a1 its siblings after it, a2 1 when its value is used): cjvpush of 1 for a value, else of whether it is the last item of a group whose value can be used; a0 a1 kept\n/m;
$f =~ s/^(      cjpush:\n)/$1${cm}          a record of cj_st for the expr of sp a0, a condition's: 1, no labels\n/m;
$f =~ s/^(      cjtop:\n)/$1${cm}          a0 the last record of cj_st\n/m;
$f =~ s/^(      cjme:\n)/$1${cm}          a0 the last record of cj_st when it is the expr of sp a0's, else 0\n/m;
$f =~ s/^(      cjln:\n)/$1${cm}          a0 the false label of the last record's chain, made if it has none\n/m;
$f =~ s/^(      cjlt:\n)/$1${cm}          a0 the last record's true label, made if it has none\n/m;
$f =~ s/^(      cjand:\n)/$1${cm}          && after an operand: to the chain's false label when it is 0 (not when it was tested)\n/m;
$f =~ s/^(      cjor:\n)/$1${cm}          || after an operand: to the true label when it is not 0 (or when it was tested, it fell through), the chain's false label placed, a new chain\n/m;
$f =~ s/^(      cjopnd:\n)/$1${cm}          an operand that is a : of one expression (cjrec): compiled as a condition, its false label the chain's; a0 1, else 0 (expr compiles it)\n/m;
$f =~ s/^(      cjend:\n)/$1${cm}          the condition's end: the last operand tested, the true label placed, the record dropped; a0 the false label\n/m;
$f =~ s/^(      cjmat:\n)/$1${cm}          before ? : the jumps so far made the value 0 or 1 in V (a long), the record as at its start\n/m;
$f =~ s/^(      cjalias:\n)/$1${cm}          label a0 placed where label a1 is (label calls cjplace), a pair of cj_al\n/m;
$f =~ s/^(      cjplace:\n)/$1${cm}          the labels that wait on label a0 (cjalias) placed, each once\n/m;
$f =~ s/^(      optc:\n)/$1${cm}          stage C of -O (optcmp.pl), prim0's a0..a5: optc_s 1..10 a compare held (optc_cmp), 11 cc_not, 12 cc_bool; a condition's cc_jz or cc_jnz (optc_jzd, optc_jnzd) after it one branch (optc_br), else what is held first\n/m;
$f =~ s/^(      optcf:\n)/$1${cm}          what stage C holds emitted (optflush's last)\n/m;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

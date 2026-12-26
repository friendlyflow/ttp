# cxxtemp.pl: C++'s temporaries (lane A-cxx, the user's choice Q3 c,
# 2026-12-05: ttpc makes them and destroys them at the end of the full
# expression; conditional ones only if made), after cxxctor.pl.
#
# A temporary of a struct with a destructor, a value of the struct built by
# its constructor (F / fd, cxmlit) or a call's result kept in memory (call),
# gets its destructor as an exit action of its scope (cxmtpush, as secl
# does a local's cleanup: S::~S / alias / & address, the alias a local of
# the temporary's place), and a full expression's end compiles and drops
# the actions it pushed (cxmflush): an expression statement's, a
# declaration's (before the local's own destructor is pushed), an if's,
# while's, for's, do while's or switch's (at the statement's end: its
# condition's temporaries live through its body, not yet as C++'s), and a
# return's (seret compiles them all after the value; the value itself, the
# newest temporary of a function returning a struct with a destructor, is
# the caller's and is dropped, cxmretk).
# A temporary made in one operand of ? : (if's value form), && or || is
# destroyed at that operand's end, where it was made (cxmkeep: the value
# kept on the stack meanwhile), so only if made, but before the full
# expression ends (not yet as C++'s); a branch whose value is a struct
# with a destructor stops ttpc, as one in && or || of a condition with -O.
# A : holding a constructor's temporary (csema's F, 7, then a path) is a
# group in place (inplace, cxminpl), so its temporary is the full
# expression's, not ended by the group's scope.
# Test: progs/ctemps (ctest), src/cxx tests/m1/dtors (ff-check).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
my @msgs = (['mval', 'ttpc: not yet: a value of a struct with a destructor from one branch of a conditional:\x20'],
    ['mcj', 'ttpc: not yet: a temporary with a destructor in && or || of a condition with -O\n']);
my ($o, %off, %len, $data) = (0);
$data = "      cxm_tmsg:\n";
for my $m (@msgs) {
    (my $plain = $m->[1]) =~ s/\\x20/ /g; $plain =~ s/\\n/\n/g;
    $off{$m->[0]} = $o; $len{$m->[0]} = length $plain; $o += length $plain;
    $data .= "        ascii\n          $m->[1]\n";
}
$data .= "      align\n        8\n";

my $p = cfn('cxmtpush', "a temporary of the struct type a1 at s0 - a0, made: its destructor (if it has one) pushed as an exit action, on an alias local of its place", "
    enter5
    mv a0 s4
    mv a1 s5
    la cxm_this t0
    ld 0 t0 t0
    beqz TP9 t0
    mv s5 a0
    call isstruct
    beqz TP9 a0
    mv s5 a0
    li 1 a1
    call cxmsfind
    beqz TP9 a0
    mv a0 s6
    la se_top t0
    ld 0 t0 s7
    li 255 t1
    bltu rel:TP1 t1 s7
    mv s6 a0
    call bad
TP1:
    call ehclose
    la se_names t0
    slli 1 s7 t1
    add t1 t0 s8
    li 1 t1
    sb 0 t1 s8
    addi 1 s7 t1
    sb 1 t1 s8
    la ccs t0
    ld CC_nvars t0 t1
    addi 1 t1 t2
    sd CC_nvars t2 t0
    li VAR_sz t2
    mul t2 t1 t1
    la cc_vars t2
    add t1 t2 t2
    sd VAR_name s8 t2
    li 2 t1
    sd VAR_len t1 t2
    sd VAR_off s4 t2
    sd VAR_type s5 t2
    la cc_vars t3
    sub t3 t2 t6
    srli 2 t6 t6
    la wa_tab t5
    add t5 t6 t6
    sd 0 zero t6
    slli 8 s7 t0
    la se_nodes t1
    add t0 t1 t0
    addi NODE_size t0 t1
    addi NODE_size t1 t2
    addi NODE_size t2 t3
    ld NODE_content s6 t4
    sd NODE_content t4 t0
    lbu NODE_content_len s6 t4
    addi -1 t4 t4
    sb NODE_content_len t4 t0
    li 2 t4
    sb NODE_children_len t4 t0
    sd NODE_children t3 t0
    sd NODE_content s8 t1
    li 2 t4
    sb NODE_content_len t4 t1
    sb NODE_children_len zero t1
    la ad_word t4
    sd NODE_content t4 t2
    li 9 t4
    sb NODE_content_len t4 t2
    sb NODE_children_len zero t2
    sd 0 t1 t3
    sd 8 t2 t3
    mv t0 a0
    la ccs t4
    ld CC_cur t4 a1
    ld CC_end t4 a2
    call sepush
    call ehpush1
TP9:
    leave5
", 6)
. cfn('cxmflush', "a full expression's end: the exit actions pushed above height a0 (its temporaries' destructors) compiled and dropped", "
    la cxm_this t0
    ld 0 t0 t0
    beqz FL9 t0
    la se_top t0
    ld 0 t0 t1
    bgeu rel:FL9 t1 a0
    j seclose
FL9:
    ret
", 6)
. cfn('cxmkeep', "a conditional operand's end: the exit actions above height a0 compiled and dropped there, its value (V, of the type CC_ty) kept on the stack meanwhile", "
    la cxm_this t0
    ld 0 t0 t0
    beqz KP0 t0
    la se_top t0
    ld 0 t0 t1
    bgeu rel:KP0 t1 a0
    enter3
    mv a0 s6
    call getty
    mv a0 s4
    call isstruct
    beqz KP1 a0
    mv s4 a0
    li 1 a1
    call cxmsfind
    beqz KP1 a0
    la cxm_tmsg a1
    addi $off{mval} a1 a1
    li $len{mval} a2
    ld NODE_content a0 a3
    lbu NODE_content_len a0 a4
    j die_name
KP1:
    mv s4 a0
    call pushv
    la ccs t0
    ld CC_depth t0 s5
    mv s6 a0
    call seclose
    neg s5 a0
    li R_a0 a1
    call li
    la cc_add_s0 a0
    call seq
    mv s4 a0
    call inmem
    mv a0 t0
    mv s4 a0
    beqz KP2 t0
    li TY_LONG a0
KP2:
    call load
    mv s4 a0
    call setty
    mv s4 a0
    call popv
    leave3
KP0:
    ret
", 6)
. cfn('cxmnocj', "a condition's && or || operand with -O: a temporary with a destructor pushed above height a0 stops ttpc", "
    la se_top t0
    ld 0 t0 t1
    bgeu rel:NC9 t1 a0
    la cxm_tmsg a1
    addi $off{mcj} a1 a1
    li $len{mcj} a2
    j die
NC9:
    ret
", 6)
. cfn('cxmretk', "a return's value worked out, the exit actions above height a0 its temporaries: in a function returning a struct with a destructor the newest is the value, the caller's: dropped", "
    enter2
    mv a0 s4
    la cxm_this t0
    ld 0 t0 t0
    beqz RK9 t0
    la se_top t0
    ld 0 t0 t1
    bgeu rel:RK9 t1 s4
    la ccs t0
    ld CC_rty t0 s5
    mv s5 a0
    call isstruct
    beqz RK9 a0
    mv s5 a0
    li 1 a1
    call cxmsfind
    beqz RK9 a0
    la se_top t0
    ld 0 t0 t1
    addi -1 t1 t1
    sd 0 t1 t0
RK9:
    leave2
", 6)
. cfn('cxminpl', "1 if the : a0 holds a struct value its constructor builds (its first child a leaf naming a struct P1 noted with one): a group in place, so the temporary lives to its full expression's end, not to the group's", "
    enter3
    mv a0 s4
    la cxm_nst t0
    ld 0 t0 s5
    beqz IP9 s5
    lbu NODE_children_len s4 t0
    beqz IP9 t0
    ld NODE_children s4 t0
    ld 0 t0 s4
    lbu NODE_children_len s4 t0
    bnez IP9 t0
    la cxm_st s6
IP1:
    beqz IP9 s5
    ld 8 s6 t0
    andi 1 t0 t0
    beqz IP3 t0
    ld 0 s6 t1
    lbu NODE_content_len t1 a1
    addi -1 a1 a1
    ld NODE_content t1 a0
    ld NODE_content s4 a2
    lbu NODE_content_len s4 a3
    call streq
    bnez IP8 a0
IP3:
    addi 16 s6 s6
    addi -1 s5 s5
    j IP1
IP8:
    li 1 a0
    leave3
IP9:
    li 0 a0
    leave3
", 6)
. $data;
{
    my ($f, $e) = find(\$t, 'cc/cxmlit');
    substr($t, $e, 0) = $p;
}

# made: cxmlit's (a constructor's temporary) and call's (a result in memory)
edit(\$t, 'cc/cxmlit', "          call\n            cxmcall\n          li\n            1\n            a0\n          leave8\n" => asm(10, "
    call cxmcall
    mv s5 a0
    mv s4 a1
    call cxmtpush
    li 1 a0
    leave8
"));
edit(\$t, 'cc/call', "        L7:\n" => asm(8, "
L7:
    beqz L7A s7
    mv s8 a0
    mv s6 a1
    call cxmtpush
L7A:
"));
# a : holding a constructor's temporary is in place (no scope that would end it)
edit(\$t, 'cc/inplace',
    "        enter5\n        mv\n          a0\n          s4\n" => "        enter5\n        mv\n          a0\n          s4\n" . asm(8, "
    call cxminpl
    bnez IX a0
    mv s4 a0
"),
    "        I0:\n" => asm(8, "
IX:
    li 1 a0
    leave5
") . "        I0:\n");
# the full expressions' ends (an expression statement's optevd, -O's
# optvd.pl, kept right after its expr where ttpc has it)
my ($sf, $st) = find(\$t, 'cc/stmt');
my $evd = substr($t, $sf, $st - $sf) =~ /^        L8:\n          li\n            1\n            a0\n          call\n            expr\n          call\n            optevd\n/m
    ? "          call\n            optevd\n" : '';
edit(\$t, 'cc/stmt',
    "        L8:\n          li\n            1\n            a0\n          call\n            expr\n${evd}          j\n            L9\n" => asm(8, "
L8:
    la se_top t0
    ld 0 t0 s5
    li 1 a0
    call expr
" . ($evd ? "    call optevd\n" : '') . "
    mv s5 a0
    call cxmflush
    j L9
"),
    "        L2:\n          call\n            next\n          call\n            decl\n" => asm(8, "
L2:
    call next
    la se_top t0
    ld 0 t0 s5
    call decl
    mv s5 a0
    call cxmflush
"),
    "          call\n            exprof\n          call\n            seret\n" => asm(10, "
    la se_top t0
    ld 0 t0 s5
    call exprof
    mv s5 a0
    call cxmretk
    call seret
"),
    (map { my ($l, $w, $pre) = @$_; ("        $l:\n          call\n            next\n$pre          call\n            $w\n          j\n            L9\n" => asm(8, "
$l:
    call next
    la se_top t0
    ld 0 t0 s5
" . ($pre ? "    li 0 a1\n" : '') . "
    call $w
    mv s5 a0
    call cxmflush
    j L9
")) } (['L10', 'if', "          li\n            0\n            a1\n"], ['L11', 'while', ''], ['L30', 'for', ''], ['L31', 'dowhile', ''], ['L32', 'switch', ''])));
# a return as a value (primary's): its value kept as stmt's is
edit(\$t, 'cc/primary', "        L45:\n          mv\n            s4\n            a0\n          call\n            exprof\n          call\n            seret\n" => asm(8, "
L45:
    la se_top t0
    ld 0 t0 s5
    mv s4 a0
    call exprof
    mv s5 a0
    call cxmretk
    call seret
"));
# ? :'s operands (if's value form), && and ||'s right operand
my $push = asm(10, "
    la se_top t0
    ld 0 t0 t1
    addi -16 sp sp
    sd 0 t1 sp
");
my $keep = asm(10, "
    ld 0 sp a0
    addi 16 sp sp
    call cxmkeep
");
edit(\$t, 'cc/if',
    "          call\n            jzv\n          li\n            1\n            a0\n          call\n            expr\n" =>
    "          call\n            jzv\n" . $push . "          li\n            1\n            a0\n          call\n            expr\n" . $keep,
    "        W3:\n          li\n            1\n            a0\n          call\n            expr\n" =>
    "        W3:\n" . $push . "          li\n            1\n            a0\n          call\n            expr\n" . $keep);
edit(\$t, 'cc/expr',
    "        L10:\n          addi\n            1\n            s6\n            a0\n          call\n            expr\n" =>
    "        L10:\n" . $push . "          addi\n            1\n            s6\n            a0\n          call\n            expr\n" . $keep,
    "        CJ73:\n          call\n            cjopnd\n          bnez\n            L5\n            a0\n" =>
    "        CJ73:\n          call\n            cjopnd\n          bnez\n            L5\n            a0\n" . $push);
{
    # CJ73's operand: its expr, then the check
    my ($f, $e) = find(\$t, 'cc/expr');
    my $b = substr($t, $f, $e - $f);
    my $old = "            -47\n            a0\n            a0\n          call\n            expr\n";
    my $n = () = $b =~ /\Q$old\E/g;
    die "cxxtemp: CJ73's expr $n times\n" unless $n == 1;
    $b =~ s/\Q$old\E/$old . asm(10, "
    ld 0 sp a0
    addi 16 sp sp
    call cxmnocj
")/e;
    substr($t, $f, $e - $f) = $b;
}
save();

# s5win.pl: ttpc -O2 (lane S5, M1): what ffopt needs for a whole function
# and for answers of its own; run on ttpc.ff after s5rec.pl, with
# s5sys2.pl's SYS_rt_sigaction on the shared page (make refresh).
#
# - Windows: jcond's jump and newtype's bound no longer flush (s5rec.pl
#   put a flush before every read of glabels in the C layer: jcond's jump
#   is recorded with its label's number, and newtype only compares the
#   types' end with glabels as a bound), so a body is one message unless
#   it holds what still reads cur_pc (C's asm, a switch's table, a label's
#   address, eh's marks, compile time): those still flush, and ffopt takes
#   each message as a region whose state goes back where the code without
#   -O2 has it at both ends.
# - Facts for ffopt (kind 8, never made: 8, then 4 words): the first record
#   of each message is 1 (2 where the body starts), the C layer's depth
#   below FP (CC_depth), the epilogue's label (CC_epi), targ_abi; a local
#   declared: 3, its depth below FP (VAR_off), its size, 0; the body's end:
#   4, 0, 0, 0.
# - Answers of ffopt's own (kind 7): an instruction or a macro of the
#   target by name: 7, the name (ttpc's pointer as a hint, else 0), its
#   count of operands (up to 6), the 6 operands, their tags (byte i of the
#   word: 0 a number, 1 a label's number, its address there, 2 a string,
#   the operand its length), the name's length; then the name and each
#   string operand in their order, each with a NUL and NULs to 8. ttpc
#   makes it as prim0 makes a primitive: the node built, code_call.
# - Names and strings of an answer that are not ttpc's own (the hint's
#   string differs) are interned (s5intern: one copy each, kept for the
#   whole run), so that what keeps a name past the flush keeps a good one.
# - The optimiser failing: SIGPIPE ignored once it runs, a write or a read
#   that fails, or its end of the pipe closed, waits for it (wait4) and
#   stops ttpc with its exit status or its signal.
#
# s5_w: 0 the next record opens the body, 8 the interned bytes, 16 the
# interned names, 64 rt_sigaction's struct, 96 wait4's status, 128 the
# message made there.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# ---- the messages (s5_msg2), their offsets
my @msgs = (
    [DEAD => "ttpc -O2: the optimiser failed: "], [EXIT => "exit "], [SIG => "signal "],
    [FULL => "ttpc -O2: too many names in the optimiser's answers\\n"],
    [OPS => "ttpc -O2: an instruction of the optimiser's answer with more than 6 operands\\n"],
    [KIND => "ttpc -O2: a record of an unknown kind in the optimiser's answer\\n"],
    [MOVED => "ttpc -O2: code made past the recorder (cur_pc moved while recording)\\n"],
    [LONG => "ttpc -O2: the optimiser's answer is too long or not whole records\\n"],
    [NOPATH => "ttpc -O2: no optimiser: --optimiser PATH\\n"],
    [START => "ttpc -O2: the optimiser cannot be started (pipe2, clone, dup3 or execve)\\n"],
);
my (%off, %len, $blob);
$blob = '';
{
    my $at = 0;
    for (@msgs) {
        my ($k, $s) = @$_;
        my $n = length($s =~ s/\\x[0-9a-f]{2}|\\n/x/gr);
        ($off{$k}, $len{$k}) = ($at, $n);
        $blob .= "      ascii\n        " . ($s =~ s/ $/\\x20/r) . "\n"; $at += $n;
    }
    $blob .= "      ascii\n        " . ('\\x00' x ((8 - $at % 8) % 8)) . "\n" if $at % 8;
    die "s5win: messages past addi's reach\n" if $at > 2000;
}
my $die = sub { my $k = shift; "la s5_msg2 a1\naddi $off{$k} a1 a1\nli $len{$k} a2\nj die" };
my $flcall = "addi -16 sp sp\nsd 0 ra sp\ncall s5fl\nld 0 sp ra\naddi 16 sp sp";
my $LIMIT = 3145728; my $RMAX = 8388600; my $IA = 4194304; my $ILIM = $IA - 70000;
# a copy of message $k's bytes to s4 (s4 past them; t0 t1 t2 used), labels $l
my $cpy = sub { my ($k, $l) = @_; "la s5_msg2 t0\naddi $off{$k} t0 t0\nli $len{$k} t1\n${l}1:\nbeqz ${l}2 t1\nlbu 0 t0 t2\nsb 0 t2 s4\naddi 1 t0 t0\naddi 1 s4 s4\naddi -1 t1 t1\nj ${l}1\n${l}2:" };

# replaces the one function $name (its comment kept) by $src at its own level
sub refn {
    my ($name, $src) = @_;
    my ($from, $end) = find(\$t, $name);
    my $e = substr($t, $from, $end - $from);
    $e =~ /^( *)\Q$name\E:\n/ or die "s5win: $name\n";
    my $ind = length $1;
    my $head = $&;
    my $cm = substr($e, length $head) =~ /^( {${\($ind + 2)}}comment\n(?: {${\($ind + 4)}}.*\n)*)/ ? $1 : '';
    substr($t, $from, $end - $from) = $head . $cm . asm($ind + 2, $src);
}
# drops the flushes right before the read of $what in $name (exactly one such place)
sub noflush {
    my ($name, $what) = @_;
    my ($from, $end) = find(\$t, $name);
    my $e = substr($t, $from, $end - $from);
    my $fl = qr/^( +)addi\n\1  -16\n\1  sp\n\1  sp\n\1sd\n\1  0\n\1  ra\n\1  sp\n\1call\n\1  s5fl\n\1ld\n\1  0\n\1  sp\n\1  ra\n\1addi\n\1  16\n\1  sp\n\1  sp\n(\1la\n\1  \Q$what\E\n)/m;
    my $n = 0; $n++ while $e =~ /$fl/g;
    die "s5win: $name: $n places with a flush before its read of $what, not 1\n" unless $n == 1;
    1 while $e =~ s/$fl/$2/;
    substr($t, $from, $end - $from) = $e;
}

# ---- whole windows: jcond and newtype read glabels without a flush
noflush('jcond', 'glabels');
noflush('newtype', 'glabels');
# golabel: a goto's new label cleared in glabels (pass 1), no read: a flush there would cut pass 1's window only
noflush('golabel', 'glabels');

# ---- s5at: the first record of a message is the region's facts
refn('s5at', "
    la s5_v t0
    ld 24 t0 t1
    li32 $LIMIT t2
    bltu rel:A1 t2 t1
    $flcall
    la s5_v t0
    ld 24 t0 t1
    A1:
    bnez A2 t1
    la cur_pc t2
    ld 0 t2 t2
    sd 32 t2 t0
    la s5_sb t1
    li 8 t2
    sd 8 t2 t1
    la s5_w t2
    ld 0 t2 t3
    addi 1 t3 t3
    sd 16 t3 t1
    sd 0 zero t2
    la ccs t2
    ld CC_depth t2 t3
    sd 24 t3 t1
    ld CC_epi t2 t3
    sd 32 t3 t1
    la targ_abi t2
    ld 0 t2 t3
    la dbg_on t2
    ld 0 t2 t2
    sltu t2 zero t2
    slli 8 t2 t2
    or t2 t3 t3
    la eh_rec t2
    ld 0 t2 t2
    sltu t2 zero t2
    slli 9 t2 t2
    or t2 t3 t3
    la ccs t2
    ld CC_rty t2 t2
    seqz t2 t2
    slli 10 t2 t2
    or t2 t3 t3
    sd 40 t3 t1
    li 40 t1
    sd 24 t1 t0
    A2:
    la s5_sb t3
    addi 8 t3 t3
    add t1 t3 t3
    ret
");
$t =~ s/^(        t3 where the next record goes \(s5_sb past its 8 bytes and s5_v 24's\), after a flush where little room is left; at the first record cur_pc noted \(s5_v 32\); t0 t1 t2 used)$/$1\n        before the first record the region's facts (kind 8: 1, or 2 where s5_w 0 says the body opens, CC_depth, CC_epi, targ_abi + 256 with -g + 512 where frames are recorded + 1024 where CC_rty is void; s5win.pl)/m
    or die "s5win: s5at's comment\n";

# ---- the new functions (in the top's nested layer 0:, after s5rec's)
my $f = '';
$f .= fn('s5info', "
    addi -48 sp sp
    sd 0 ra sp
    sd 8 t0 sp
    sd 16 t1 sp
    sd 24 t2 sp
    sd 32 t3 sp
    la s5_v t0
    ld 16 t0 t0
    blez I9 t0
    la ccs t0
    ld CC_jit t0 t0
    bnez I9 t0
    call s5at
    li 8 t0
    sd 0 t0 t3
    sd 8 a0 t3
    sd 16 a1 t3
    sd 24 a2 t3
    sd 32 a3 t3
    addi 40 t3 t3
    call s5end
    I9:
    ld 0 sp ra
    ld 8 sp t0
    ld 16 sp t1
    ld 24 sp t2
    ld 32 sp t3
    addi 48 sp sp
    ret
", 4);
$f .= fn('s5decl', "
    addi -48 sp sp
    sd 0 ra sp
    sd 8 a0 sp
    sd 16 a1 sp
    sd 24 a2 sp
    sd 32 a3 sp
    ld VAR_off a0 a1
    mv s6 a2
    li 0 a3
    li 3 a0
    call s5info
    ld 0 sp ra
    ld 8 sp a0
    ld 16 sp a1
    ld 24 sp a2
    ld 32 sp a3
    addi 48 sp sp
    ret
", 4);
$f .= fn('s5intern', "
    mv a0 t0
    li 0 t6
    H1:
    lbu 0 t0 t1
    beqz H2 t1
    li 31 t2
    mul t2 t6 t6
    add t1 t6 t6
    addi 1 t0 t0
    j H1
    H2:
    li32 65535 t1
    and t1 t6 t6
    H3:
    slli 3 t6 t5
    la s5_it t1
    add t1 t5 t5
    ld 0 t5 t4
    beqz H6 t4
    mv a0 t0
    mv t4 t1
    H4:
    lbu 0 t0 t2
    lbu 0 t1 t3
    bne rel:H5 t2 t3
    beqz H7 t2
    addi 1 t0 t0
    addi 1 t1 t1
    j H4
    H5:
    addi 1 t6 t6
    li32 65535 t1
    and t1 t6 t6
    j H3
    H7:
    mv t4 a0
    ret
    H6:
    la s5_w t1
    ld 16 t1 t2
    addi 1 t2 t2
    sd 16 t2 t1
    li32 60000 t3
    bltu rel:H8 t2 t3
    ld 8 t1 t2
    li32 $ILIM t3
    bltu rel:H8 t2 t3
    la s5_ia t3
    add t2 t3 t3
    sd 0 t3 t5
    mv t3 t4
    mv a0 t0
    H10:
    lbu 0 t0 t2
    sb 0 t2 t3
    addi 1 t0 t0
    addi 1 t3 t3
    bnez H10 t2
    la s5_ia t0
    sub t0 t3 t3
    sd 8 t3 t1
    mv t4 a0
    ret
    H8:
    @{[ $die->('FULL') ]}
", 4);
$f .= fn('s5insn', "
    addi -64 sp sp
    sd 0 ra sp
    sd 8 s4 sp
    sd 16 s5 sp
    sd 24 s6 sp
    sd 32 s7 sp
    mv a0 s4
    ld 16 s4 t0
    li 7 t1
    bltu rel:N0 t1 t0
    @{[ $die->('OPS') ]}
    N0:
    addi 88 s4 a0
    ld 8 s4 t2
    beqz N1 t2
    mv a0 t3
    call s5str
    beqz N1 t4
    ld 8 s4 a0
    j N2
    N1:
    call s5intern
    N2:
    mv a0 s6
    ld 80 s4 t0
    addi 8 t0 t0
    andi -8 t0 t0
    addi 88 t0 t0
    add s4 t0 s7
    la s5_nd t5
    sd NODE_content s6 t5
    ld 80 s4 t0
    sb NODE_content_len t0 t5
    ld 16 s4 t0
    sb NODE_children_len t0 t5
    la s5_np t1
    sd NODE_children t1 t5
    li 0 s5
    N3:
    ld 16 s4 t0
    bgeu rel:N9 t0 s5
    li NODE_size t0
    mul t0 s5 t0
    la s5_na t1
    add t0 t1 t1
    la s5_np t2
    slli 3 s5 t3
    add t3 t2 t2
    sd 0 t1 t2
    sb NODE_children_len zero t1
    ld 72 s4 t2
    slli 3 s5 t3
    srl t3 t2 t2
    andi 255 t2 t2
    slli 3 s5 t3
    add t3 s4 t3
    ld 24 t3 a0
    li 2 t3
    beq rel:NS t2 t3
    li 1 t3
    bne rel:NN t2 t3
    slli 3 a0 a0
    la glabels t3
    add a0 t3 t3
    ld 0 t3 a0
    NN:
    li 24 t0
    mul t0 s5 t0
    la s5_nt t2
    add t0 t2 a1
    sd 40 t1 sp
    sd 48 a1 sp
    call s5itoa
    ld 40 sp t1
    ld 48 sp a1
    sd NODE_content a1 t1
    sb NODE_content_len a0 t1
    j N8
    NS:
    sd 40 t1 sp
    sd 48 a0 sp
    mv s7 a0
    call s5intern
    ld 40 sp t1
    ld 48 sp t2
    sd NODE_content a0 t1
    sb NODE_content_len t2 t1
    addi 8 t2 t2
    andi -8 t2 t2
    add t2 s7 s7
    N8:
    addi 1 s5 s5
    j N3
    N9:
    la s5_nd a0
    li 0 a1
    la opt_inprim t0
    li 1 t1
    sd 0 t1 t0
    call code_call
    la opt_inprim t0
    sd 0 zero t0
    mv s7 a0
    ld 0 sp ra
    ld 8 sp s4
    ld 16 sp s5
    ld 24 sp s6
    ld 32 sp s7
    addi 64 sp sp
    ret
", 4);
$f .= fn('s5itoa', "
    mv a1 t6
    bgez T1 a0
    li 45 t0
    sb 0 t0 t6
    addi 1 t6 t6
    neg a0 a0
    T1:
    mv t6 t5
    T2:
    li 10 t0
    remu t0 a0 t1
    addi 48 t1 t1
    sb 0 t1 t6
    addi 1 t6 t6
    divu t0 a0 a0
    bnez T2 a0
    addi -1 t6 t2
    T3:
    bgeu rel:T4 t2 t5
    lbu 0 t5 t3
    lbu 0 t2 t4
    sb 0 t4 t5
    sb 0 t3 t2
    addi 1 t5 t5
    addi -1 t2 t2
    j T3
    T4:
    sub a1 t6 a0
    ret
", 4);
$f .= fn('s5dead', "
    la s5_w a1
    addi 96 a1 a1
    sd 0 zero a1
    la s5_v t0
    ld 40 t0 a0
    li 0 a2
    li 0 a3
    li SYS_wait4 a7
    ecall
    la s5_w s4
    addi 128 s4 s4
    @{[ $cpy->('DEAD', 'C') ]}
    la s5_w t0
    ld 96 t0 s5
    andi 127 s5 t3
    beqz DX t3
    @{[ $cpy->('SIG', 'S') ]}
    andi 127 s5 a0
    j DN
    DX:
    @{[ $cpy->('EXIT', 'E') ]}
    srli 8 s5 a0
    andi 255 a0 a0
    DN:
    mv s4 a1
    call s5itoa
    add a0 s4 s4
    li 10 t0
    sb 0 t0 s4
    addi 1 s4 s4
    la s5_w a1
    addi 128 a1 a1
    sub a1 s4 a2
    j die
", 4);
my %cm = (
    s5info => "with -O2 inside a window (not in the JIT), facts for ffopt recorded (kind 8: a0, a1, a2, a3); every register kept",
    s5decl => "declare's local (a0 its VAR, s6 declare's size of it) for ffopt: kind 8, 3, its depth below FP, its size; every register kept",
    s5intern => "a0 the string at a0 (to its NUL) kept for the whole run, one copy for each (s5_it, s5_ia), so that a name the optimiser made outlives the flush; t0 .. t6 used",
    s5insn => "a0 an instruction of the optimiser's (kind 7: its name, count, 6 operands, their tags, the name's length, the name and the strings): made as prim0 makes a primitive (its node, code_call); a0 past the record",
    s5itoa => "a0 the length of a0 in decimal at a1 (a - first where it is below 0); t0 .. t6 used, as prim0's itoa",
    s5dead => "the optimiser stopped, or the pipe to it or from it failed: its status (wait4) in ttpc's message, and ttpc stops",
);
$f =~ s/^(    (\w+):\n)/$1 . ($cm{$2} ? "      comment\n        $cm{$2}\n" : '')/mge;
$f .= "    s5_msg2:\n$blob    align\n      8\n";
{
    my ($from, $end) = find(\$t, 's5skip');
    substr($t, $end, 0) = $f;
}

# ---- s5wr, s5rd: a failure is s5dead's
refn('s5wr', "
    mv a1 t6
    mv a2 t5
    W1:
    beqz W9 t5
    la s5_v t0
    ld 48 t0 a0
    mv t6 a1
    mv t5 a2
    li SYS_write a7
    ecall
    blez WE a0
    add a0 t6 t6
    sub a0 t5 t5
    j W1
    W9:
    ret
    WE:
    j s5dead
");
refn('s5rd', "
    mv a1 t6
    mv a2 t5
    D1:
    beqz D9 t5
    la s5_v t0
    ld 56 t0 a0
    mv t6 a1
    mv t5 a2
    li SYS_read a7
    ecall
    blez DE a0
    add a0 t6 t6
    sub a0 t5 t5
    j D1
    D9:
    ret
    DE:
    j s5dead
");

# ---- s5spawn: the parent ignores SIGPIPE (s5dead says why the optimiser stopped)
refn('s5spawn', "
    la s5_v t0
    ld 8 t0 t1
    bnez P1 t1
    @{[ $die->('NOPATH') ]}
    P1:
    sd 96 t1 t0
    sd 104 zero t0
    sd 112 zero t0
    addi 64 t0 a0
    li32 524288 a1
    li SYS_pipe2 a7
    ecall
    bltz PE a0
    la s5_v t0
    addi 72 t0 a0
    li32 524288 a1
    li SYS_pipe2 a7
    ecall
    bltz PE a0
    li 17 a0
    li 0 a1
    li 0 a2
    li 0 a3
    li 0 a4
    li SYS_clone a7
    ecall
    bltz PE a0
    beqz PC a0
    la s5_v t0
    sd 40 a0 t0
    ld 64 t0 t1
    srli 32 t1 t2
    sd 48 t2 t0
    ld 72 t0 t1
    slli 32 t1 t2
    srli 32 t2 t2
    sd 56 t2 t0
    ld 64 t0 t1
    slli 32 t1 a0
    srli 32 a0 a0
    li SYS_close a7
    ecall
    la s5_v t0
    ld 72 t0 t1
    srli 32 t1 a0
    li SYS_close a7
    ecall
    la s5_w a1
    addi 64 a1 a1
    li 1 t0
    sd 0 t0 a1
    sd 8 zero a1
    sd 16 zero a1
    sd 24 zero a1
    li 13 a0
    li 0 a2
    li 8 a3
    li SYS_rt_sigaction a7
    ecall
    ret
    PC:
    la s5_v t0
    ld 64 t0 t1
    slli 32 t1 a0
    srli 32 a0 a0
    li 0 a1
    li 0 a2
    li SYS_dup3 a7
    ecall
    bltz PE a0
    la s5_v t0
    ld 72 t0 t1
    srli 32 t1 a0
    li 1 a1
    li 0 a2
    li SYS_dup3 a7
    ecall
    bltz PE a0
    la s5_v t0
    ld 8 t0 a0
    addi 96 t0 a1
    addi 112 t0 a2
    li SYS_execve a7
    ecall
    PE:
    @{[ $die->('START') ]}
");

# ---- s5flush: kinds 7 and 8, interned names, s5_msg2's messages
refn('s5flush', "
    addi -32 sp sp
    sd 0 ra sp
    sd 8 s4 sp
    sd 16 s5 sp
    la s5_v t0
    ld 32 t0 t1
    la cur_pc t2
    ld 0 t2 t2
    beq rel:F1 t1 t2
    @{[ $die->('MOVED') ]}
    F1:
    ld 40 t0 t1
    bnez F2 t1
    call s5spawn
    F2:
    la s5_v t0
    ld 24 t0 t1
    la s5_sb a1
    sd 0 t1 a1
    addi 8 t1 a2
    call s5wr
    la s5_v t0
    sd 24 zero t0
    ld 16 t0 t1
    addi -16 t1 t1
    sd 16 t1 t0
    la dbg_cst t1
    ld 0 t1 t2
    sd 80 t2 t0
    ld 8 t1 t2
    sd 88 t2 t0
    la s5_rb a1
    li 8 a2
    call s5rd
    la s5_rb s4
    ld 0 s4 a2
    li32 $RMAX t1
    bltu rel:FL a2 t1
    andi 7 a2 t1
    bnez FL t1
    addi 8 s4 a1
    call s5rd
    la s5_rb s4
    ld 0 s4 s5
    addi 8 s4 s4
    add s4 s5 s5
    R1:
    bgeu rel:R9 s5 s4
    ld 0 s4 t0
    li 1 t1
    beq rel:RP t0 t1
    li 4 t1
    beq rel:RP t0 t1
    li 7 t1
    beq rel:RI t0 t1
    li 2 t1
    beq rel:RL t0 t1
    li 3 t1
    beq rel:RD t0 t1
    li 5 t1
    beq rel:RR t0 t1
    li 6 t1
    beq rel:RS t0 t1
    li 8 t1
    beq rel:RX t0 t1
    @{[ $die->('KIND') ]}
    RI:
    mv s4 a0
    call s5insn
    mv a0 s4
    j R1
    RX:
    addi 40 s4 s4
    j R1
    RP:
    li 0 a5
    ld 64 s4 t0
    beqz RP1 t0
    ld 56 s4 t1
    addi 8 t1 t1
    andi -8 t1 t1
    addi 72 t1 t1
    add s4 t1 a5
    ld 48 s4 t2
    beqz RQ1 t2
    mv a5 t3
    call s5str
    beqz RQ1 t4
    ld 48 s4 a5
    j RP1
    RQ1:
    mv a5 a0
    call s5intern
    mv a0 a5
    RP1:
    addi 72 s4 a0
    ld 8 s4 t2
    beqz RQ2 t2
    mv a0 t3
    call s5str
    beqz RQ2 t4
    ld 8 s4 a0
    j RP2
    RQ2:
    call s5intern
    RP2:
    ld 16 s4 a1
    ld 24 s4 a2
    ld 32 s4 a3
    ld 40 s4 a4
    ld 0 s4 t0
    li 4 t1
    bne rel:RP3 t0 t1
    slli 3 a2 a2
    la glabels t1
    add a2 t1 t1
    ld 0 t1 a2
    RP3:
    ld 56 s4 t0
    addi 8 t0 t0
    andi -8 t0 t0
    addi 72 t0 t0
    ld 64 s4 t1
    beqz RP4 t1
    addi 7 t1 t1
    andi -8 t1 t1
    add t1 t0 t0
    RP4:
    add t0 s4 s4
    la s5_v t0
    ld 136 t0 t0
    jalr 0 t0 ra
    j R1
    RL:
    ld 8 s4 a0
    addi 16 s4 s4
    la s5_v t0
    ld 144 t0 t0
    jalr 0 t0 ra
    j R1
    RD:
    la dbg_cst t0
    ld 24 s4 t1
    sd 0 t1 t0
    ld 32 s4 t1
    sd 8 t1 t0
    ld 8 s4 a0
    ld 16 s4 t5
    addi 40 s4 s4
    call dbgrowx
    j R1
    RR:
    ld 8 s4 a1
    addi 16 s4 a0
    addi 7 a1 t0
    andi -8 t0 t0
    addi 16 t0 t0
    add t0 s4 s4
    call emit_raw
    j R1
    RS:
    ld 8 s4 a0
    addi 16 s4 s4
    call skip
    j R1
    R9:
    la s5_v t0
    la dbg_cst t2
    ld 80 t0 t1
    sd 0 t1 t2
    ld 88 t0 t1
    sd 8 t1 t2
    ld 16 t0 t1
    addi 16 t1 t1
    sd 16 t1 t0
    ld 0 sp ra
    ld 8 sp s4
    ld 16 sp s5
    addi 32 sp sp
    ret
    FL:
    @{[ $die->('LONG') ]}
");
$t =~ s/^(        s5fl's work: .*?, its answer read whole into s5_rb and made, each record by the call it stands for, nothing recorded meanwhile)$/$1\n        kind 7, an instruction of ffopt's own, by s5insn; kind 8, facts, skipped; a name or a string not ttpc's own interned (s5intern; s5win.pl)/m
    or die "s5win: s5flush's comment\n";

# ---- -O2 turns -O off (-O's stages hold primitives across the recorder's windows): opt_on, and opt_cli, which each
# workspace's WS_opt is or-ed with, cleared where s5_v 0 is set: in allflags past the switches, and in the merge
{
    my ($from, $end) = find(\$t, 'allflags');
    my $e = substr($t, $from, $end - $from);
    my $tail = "      ld\n        0\n        sp\n        ra\n      ld\n        8\n        sp\n        s4\n";
    my $k = index($e, $tail);
    die "s5win: allflags' end\n" if $k < 0 || index($e, $tail, $k + 1) >= 0;
    substr($e, $k, 0) = asm(6, "la s5_v t0\nld 0 t0 t0\nsltu t0 zero t0\naddi -1 t0 t0\nla opt_cli t1\nld 0 t1 t2\nand t0 t2 t2\nsd 0 t2 t1\nla opt_on t1\nld 0 t1 t2\nand t0 t2 t2\nsd 0 t2 t1");
    substr($t, $from, $end - $from) = $e;
    my $ws = "      ld\n        WS_opt\n        s4\n        t2\n      or\n        t2\n        t1\n        t1\n      la\n        opt_on\n        t0\n";
    $k = index($t, $ws);
    die "s5win: the merge of WS_opt\n" if $k < 0 || index($t, $ws, $k + 1) >= 0;
    substr($t, $k + length($ws) - length("      la\n        opt_on\n        t0\n"), 0) = asm(6, "la s5_v t2\nld 0 t2 t2\nsltu t2 zero t2\naddi -1 t2 t2\nand t2 t1 t1");
}

# ---- gaddr: cc_global's record names its global (seq's a3 the global's node, a4 5614165: prim0's numbers 2 and 3;
# count 1: the C layer reads neither), so that ffopt knows two of them the same in pass 1 too, where the address is 0
{
    my $at = index($t, "\n      gaddr:\n");
    die "s5win: no gaddr\n" if $at < 0;
    my $old = "          add\n            a0\n            a1\n            a1\n          la\n            cc_auipc_a0\n            a0\n          call\n            seq\n";
    my $k = index($t, $old, $at);
    my $end = index($t, "\n      convert:\n", $at);
    die "s5win: gaddr's call of seq\n" if $k < 0 || $end < 0 || $k > $end || index($t, $old, $k + 1) >= 0 && index($t, $old, $k + 1) < $end;
    substr($t, $k, length $old) = "          add\n            a0\n            a1\n            a1\n          mv\n            s4\n            a3\n          li32\n            5614165\n            a4\n          la\n            cc_auipc_a0\n            a0\n          call\n            seq\n";
}

# ---- s5body: s5_w 0 = 1 (the next record opens the body), the body's end recorded (kind 8: 4)
refn('s5body', "
    addi -16 sp sp
    sd 0 ra sp
    la s5_v t0
    ld 0 t0 t1
    beqz B1 t1
    ld 16 t0 t1
    bnez B1 t1
    la ccs t1
    ld CC_jit t1 t1
    bnez B1 t1
    li 1 t1
    sd 16 t1 t0
    la prim0 t1
    sd 136 t1 t0
    la label t1
    sd 144 t1 t0
    la s5_w t1
    li 1 t2
    sd 0 t2 t1
    jalr 0 s5 ra
    li 4 a0
    la se_top a1
    ld 0 a1 a1
    li 0 a2
    li 0 a3
    call s5info
    call s5fl
    la s5_v t0
    sd 16 zero t0
    la s5_w t1
    sd 0 zero t1
    ld 0 sp ra
    addi 16 sp sp
    ret
    B1:
    jalr 0 s5 ra
    ld 0 sp ra
    addi 16 sp sp
    ret
");
$t =~ s/^(          frame's body \(s5, a0 its node\): with -O2, outside the JIT and any window, the body's code recorded and made at its end \(s5fl\).*)$/$1\n          its first record the body's facts, its last its end (kind 8: s5_w 0, s5info; 4 and se_top, the cleanups the epilogue's code still calls with their locals' addresses; s5win.pl)/m
    or die "s5win: s5body's comment\n";

# ---- declare: each local for ffopt
edit(\$t, 'declare', "          call\n            orbind\n          leave3\n", "          call\n            s5decl\n          call\n            orbind\n          leave3\n");

# ---- the bss: before mem_end
once(\$t, "\n  mem_end:\n", "\n  s5_w:\n    reserve\n      256\n  s5_nd:\n    reserve\n      64\n  s5_np:\n    reserve\n      64\n  s5_na:\n    reserve\n      512\n  s5_nt:\n    reserve\n      192\n  s5_it:\n    reserve\n      524288\n  s5_ia:\n    reserve\n      $IA\n  mem_end:\n", 'mem_end');

# ---- the layers stay within 255 children
{
    my $s = index($t, "\n0:\n");
    my $e = index($t, "\n1:\n", $s);
    my $l = index($t, "\n  0:\n", $s);
    my $k = () = substr($t, $l + 1, $e - $l) =~ /^    \S/mg;
    my $b = index($t, "\n4:\n");
    my $m = () = substr($t, $b + 1) =~ /^  \S/mg;
    die "s5win: the top's new layer 0: has $k children, the layer 4: $m\n" if $k > 255 || $m > 255;
    print "s5win: the top's new layer 0: $k children, layer 4: $m\n";
}
save();

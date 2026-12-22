# s5rec.pl: ttpc -O2 (lane S5, M0): the code of each C function's body
# recorded, sent to the optimiser ffopt (a child: tools/ffopt.ff, dev
# source tools/dev/opt) and made from its answer; run on ttpc.ff, after
# s5sys.pl's SYS_pipe2 and SYS_dup3 (make refresh).
#
#   ttpc -O2 --optimiser PATH ...: -O2 (s5flag) turns it on; PATH is
#   ffopt, run by execve (the host's own build: no binfmt runs a target's).
#   Without -O2 ttpc is as before, byte for byte: every hook below is a
#   test of s5_v 16 (or s5_v 24) and nothing else.
#
# The recorder: while frame's body runs (s5body, outside the JIT, not
# within another window) prim0's calls (kind 1; 4 where jcond's label is
# the first number: its number, not its address), label's (2), dbgrowx's
# rows of -g (3), emit_raw's bytes (5: text's literals) and skip's (6) are
# records in s5_sb instead of code; each copies what the call needs again
# (the strings too: a pointer of ttpc's is kept beside its string, and
# taken back where its string is still the one sent). What reads cur_pc,
# out_end or glabels (other than these) flushes first (s5fl): ffopt gets
# the records (a message: its length, them), its answer is read whole and
# made, each record as the call it stands for, in its order, with nothing
# recorded meanwhile (s5_v 16 below 1). So the code, the labels of both
# passes, the rows and the listing come as without -O2; a flush is always
# right, only the window is smaller. A flush also comes when s5_sb has
# little room, and at the body's end. cur_pc must be where the first record
# found it when a flush comes (code made past the recorder stops ttpc).
# generic's compile of x only for its type (made and taken back) is never
# recorded (s5_v 16 - 16 meanwhile). Each -j child (parstart) starts its own
# ffopt when it first needs one (s5kid: the parent's pipes closed).
#
# s5_v: 0 -O2, 8 ffopt's path, 16 the window (1 open, below 1 none or not
# recording), 24 the bytes recorded, 32 cur_pc at the first, 40 ffopt's
# pid (0 none yet), 48 the pipe to it, 56 the pipe from it, 64 and 72
# pipe2's pairs, 80 dbg_cst kept while a flush makes rows, 96 execve's argv
# (path, 0) and 112 its envp (0), 128 jcond's label + 1 (0 none), 136 and
# 144 prim0's and label's addresses (s5body's: s5flush cannot name them).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# ---- the messages and the switches' words, one block (an ascii each), their offsets in it
my @msgs = (
    [O2 => "-O2\\x00"], [OPT => "--optimiser\\x00"],
    [NOPATH => "ttpc -O2: no optimiser: --optimiser PATH\\n"],
    [START => "ttpc -O2: the optimiser cannot be started (pipe2, clone, dup3 or execve)\\n"],
    [PIPE => "ttpc -O2: the pipe to the optimiser or from it failed\\n"],
    [EOF => "ttpc -O2: the optimiser stopped without an answer\\n"],
    [LONG => "ttpc -O2: the optimiser's answer is too long or not whole records\\n"],
    [KIND => "ttpc -O2: a record of an unknown kind in the optimiser's answer\\n"],
    [MOVED => "ttpc -O2: code made past the recorder (cur_pc moved while recording)\\n"],
    [BIG => "ttpc -O2: bytes too many for a record\\n"],
);
my (%off, %len, $blob);
$blob = '';
{
    my $at = 0;
    for (@msgs) {
        my ($k, $s) = @$_;
        my $n = length($s =~ s/\\x[0-9a-f]{2}|\\n/x/gr);
        ($off{$k}, $len{$k}) = ($at, $n);
        $blob .= "      ascii\n        $s\n"; $at += $n;
    }
    $blob .= "      ascii\n        " . ('\\x00' x ((8 - $at % 8) % 8)) . "\n" if $at % 8;
    die "s5rec: messages past addi's reach\n" if $at > 2000;
}
# NOPATH .. BIG end in \n: die writes them as they are; O2 and OPT are words (with their NUL)
my $die = sub { my $k = shift; "la s5_msg a1\naddi $off{$k} a1 a1\nli " . ($len{$k}) . " a2\nj die" };
my $flcall = "addi -16 sp sp\nsd 0 ra sp\ncall s5fl\nld 0 sp ra\naddi 16 sp sp";
# the test of a hook: t0 used; a window open and outside the JIT goes to $to, else on past S5H
my $rectest = sub { my $to = shift; "la s5_v t0\nld 16 t0 t0\nblez S5H t0\nla ccs t0\nld CC_jit t0 t0\nbnez S5H t0\nj $to" };
my $SB = 4194312; my $RB = 8388616; my $LIMIT = 3145728; my $RMAX = 8388600;

# ---- the functions
my $f = '';
$f .= fn('s5flag', "
    li 2 t1
    blt rel:F9 t1 a0
    ld 8 a1 t2
    la s5_msg t3
    addi $off{O2} t3 t3
    addi -16 sp sp
    sd 0 ra sp
    call s5str
    ld 0 sp ra
    addi 16 sp sp
    beqz F2 t4
    la s5_v t0
    li 1 t1
    sd 0 t1 t0
    addi 8 a1 a1
    addi -1 a0 a0
    ret
    F2:
    li 3 t1
    blt rel:F9 t1 a0
    ld 8 a1 t2
    la s5_msg t3
    addi $off{OPT} t3 t3
    addi -16 sp sp
    sd 0 ra sp
    call s5str
    ld 0 sp ra
    addi 16 sp sp
    beqz F9 t4
    ld 16 a1 t2
    la s5_v t0
    sd 8 t2 t0
    addi 16 a1 a1
    addi -2 a0 a0
    F9:
    ret
", 4);
$f .= fn('s5str', "
    S1:
    lbu 0 t2 t5
    lbu 0 t3 t6
    bne rel:S8 t5 t6
    beqz S7 t5
    addi 1 t2 t2
    addi 1 t3 t3
    j S1
    S7:
    li 1 t4
    ret
    S8:
    li 0 t4
    ret
", 4);
$f .= fn('s5fl', "
    addi -16 sp sp
    sd 0 t0 sp
    la s5_v t0
    ld 24 t0 t0
    bnez F1 t0
    ld 0 sp t0
    addi 16 sp sp
    ret
    F1:
    ld 0 sp t0
    addi 16 sp sp
    addi -128 sp sp
    sd 0 ra sp
    sd 8 t0 sp
    sd 16 t1 sp
    sd 24 t2 sp
    sd 32 t3 sp
    sd 40 t4 sp
    sd 48 t5 sp
    sd 56 t6 sp
    sd 64 a0 sp
    sd 72 a1 sp
    sd 80 a2 sp
    sd 88 a3 sp
    sd 96 a4 sp
    sd 104 a5 sp
    sd 112 a7 sp
    call s5flush
    ld 0 sp ra
    ld 8 sp t0
    ld 16 sp t1
    ld 24 sp t2
    ld 32 sp t3
    ld 40 sp t4
    ld 48 sp t5
    ld 56 sp t6
    ld 64 sp a0
    ld 72 sp a1
    ld 80 sp a2
    ld 88 sp a3
    ld 96 sp a4
    ld 104 sp a5
    ld 112 sp a7
    addi 128 sp sp
    ret
", 4);
$f .= fn('s5flush', "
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
    li 2 t1
    beq rel:RL t0 t1
    li 3 t1
    beq rel:RD t0 t1
    li 5 t1
    beq rel:RR t0 t1
    li 6 t1
    beq rel:RS t0 t1
    @{[ $die->('KIND') ]}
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
    beqz RP1 t2
    mv a5 t3
    call s5str
    beqz RP1 t4
    ld 48 s4 a5
    RP1:
    addi 72 s4 a0
    ld 8 s4 t2
    beqz RP2 t2
    mv a0 t3
    call s5str
    beqz RP2 t4
    ld 8 s4 a0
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
", 4);
$f .= fn('s5wr', "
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
    @{[ $die->('PIPE') ]}
", 4);
$f .= fn('s5rd', "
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
    bltz DE a0
    beqz DZ a0
    add a0 t6 t6
    sub a0 t5 t5
    j D1
    D9:
    ret
    DE:
    @{[ $die->('PIPE') ]}
    DZ:
    @{[ $die->('EOF') ]}
", 4);
$f .= fn('s5spawn', "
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
", 4);
$f .= fn('s5kid', "
    addi -32 sp sp
    sd 0 t0 sp
    sd 8 t1 sp
    sd 16 a0 sp
    sd 24 a7 sp
    la s5_v t0
    ld 40 t0 t1
    beqz K9 t1
    sd 40 zero t0
    ld 48 t0 a0
    li SYS_close a7
    ecall
    la s5_v t0
    ld 56 t0 a0
    li SYS_close a7
    ecall
    K9:
    ld 0 sp t0
    ld 8 sp t1
    ld 16 sp a0
    ld 24 sp a7
    addi 32 sp sp
    ret
", 4);
$f .= fn('s5at', "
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
    A2:
    la s5_sb t3
    addi 8 t3 t3
    add t1 t3 t3
    ret
", 4);
$f .= fn('s5end', "
    la s5_sb t0
    addi 8 t0 t0
    sub t0 t3 t1
    la s5_v t0
    sd 24 t1 t0
    ret
", 4);
$f .= fn('s5put', "
    li 0 t4
    P1:
    add t4 a0 t5
    lbu 0 t5 t5
    beqz P2 t5
    add t4 t3 t6
    sb 0 t5 t6
    addi 1 t4 t4
    j P1
    P2:
    add t4 t3 t6
    addi 8 t4 t5
    andi -8 t5 t5
    add t5 t3 t5
    P3:
    sb 0 zero t6
    addi 1 t6 t6
    bltu rel:P3 t5 t6
    mv t5 t3
    ret
", 4);
$f .= fn('s5prim', "
    addi -64 sp sp
    sd 0 ra sp
    sd 8 a0 sp
    sd 16 a1 sp
    sd 24 a2 sp
    sd 32 a3 sp
    sd 40 a4 sp
    sd 48 a5 sp
    call s5at
    li 1 t0
    la s5_v t1
    ld 128 t1 t2
    beqz M1 t2
    addi -1 t2 t2
    slli 3 t2 t4
    la glabels t5
    add t4 t5 t5
    ld 0 t5 t5
    bne rel:M1 t5 a2
    sd 128 zero t1
    li 4 t0
    mv t2 a2
    M1:
    sd 0 t0 t3
    sd 8 a0 t3
    sd 16 a1 t3
    sd 24 a2 t3
    sd 32 a3 t3
    sd 40 a4 t3
    sd 48 a5 t3
    mv t3 a1
    addi 72 t3 t3
    call s5put
    sd 56 t4 a1
    sd 64 zero a1
    beqz M9 a5
    mv a5 a0
    call s5put
    addi 1 t4 t4
    sd 64 t4 a1
    M9:
    call s5end
    ld 0 sp ra
    ld 8 sp a0
    ld 16 sp a1
    ld 24 sp a2
    ld 32 sp a3
    ld 40 sp a4
    ld 48 sp a5
    addi 64 sp sp
    ret
", 4);
$f .= fn('s5label', "
    addi -16 sp sp
    sd 0 ra sp
    sd 8 t3 sp
    call s5at
    li 2 t0
    sd 0 t0 t3
    sd 8 a0 t3
    addi 16 t3 t3
    call s5end
    ld 0 sp ra
    ld 8 sp t3
    addi 16 sp sp
    ret
", 4);
$f .= fn('s5dbg', "
    addi -16 sp sp
    sd 0 ra sp
    call s5at
    li 3 t0
    sd 0 t0 t3
    sd 8 a0 t3
    sd 16 t5 t3
    la dbg_cst t0
    ld 0 t0 t1
    sd 24 t1 t3
    ld 8 t0 t1
    sd 32 t1 t3
    addi 40 t3 t3
    call s5end
    ld 0 sp ra
    addi 16 sp sp
    ret
", 4);
$f .= fn('s5raw', "
    li32 1000000 t0
    bltu rel:W0 t0 a1
    @{[ $die->('BIG') ]}
    W0:
    addi -16 sp sp
    sd 0 ra sp
    call s5at
    li 5 t0
    sd 0 t0 t3
    sd 8 a1 t3
    addi 16 t3 t3
    li 0 t4
    W1:
    bgeu rel:W2 a1 t4
    add t4 a0 t5
    lbu 0 t5 t5
    add t4 t3 t6
    sb 0 t5 t6
    addi 1 t4 t4
    j W1
    W2:
    addi 7 a1 t5
    andi -8 t5 t5
    add t5 t3 t5
    add a1 t3 t6
    W3:
    bgeu rel:W4 t5 t6
    sb 0 zero t6
    addi 1 t6 t6
    j W3
    W4:
    mv t5 t3
    call s5end
    ld 0 sp ra
    addi 16 sp sp
    ret
", 4);
$f .= fn('s5skip', "
    addi -16 sp sp
    sd 0 ra sp
    call s5at
    li 6 t0
    sd 0 t0 t3
    sd 8 a0 t3
    addi 16 t3 t3
    call s5end
    ld 0 sp ra
    addi 16 sp sp
    ret
", 4);

my $fc = fn('s5body', "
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
    jalr 0 s5 ra
    call s5fl
    la s5_v t0
    sd 16 zero t0
    ld 0 sp ra
    addi 16 sp sp
    ret
    B1:
    jalr 0 s5 ra
    ld 0 sp ra
    addi 16 sp sp
    ret
", 6);
$f .= fn('s5cc', "$flcall\nj code_call", 4);
# the comments of the functions (after each name:)
my %cm = (
    s5flag => "a0 a1: _start's count of arguments and pointer; past a first -O2 (s5_v 0: the recorder on, s5rec.pl) or --optimiser PATH (s5_v 8: ffopt's path)",
    s5str => "t4 1 if the strings at t2 and t3 are the same (to their NULs), else 0; t2 t3 t5 t6 used",
    s5fl => "with -O2, what is recorded (s5_v 24 bytes) goes to ffopt and its answer is made (s5flush); every register kept",
    s5flush => "s5fl's work: cur_pc where the first record found it, ffopt started if it is not (s5spawn), the records to it (s5_sb: their length, them), its answer read whole into s5_rb and made, each record by the call it stands for, nothing recorded meanwhile",
    s5wr => "a2 bytes at a1 to ffopt (s5_v 48)",
    s5rd => "a2 bytes from ffopt (s5_v 56) to a1, all of them",
    s5spawn => "ffopt (s5_v 8) as a child: pipe2 to it and from it (close-on-exec), on its 0 and 1 by dup3, execve with no environment; the parent's ends in s5_v 48 and 56, the child's pid in 40",
    s5kid => "a -j child (parstart): the parent's ffopt is not its own: its pipes closed, its own started when it first needs one; every register kept",
    s5at => "t3 where the next record goes (s5_sb past its 8 bytes and s5_v 24's), after a flush where little room is left; at the first record cur_pc noted (s5_v 32); t0 t1 t2 used",
    s5end => "t3 past the record written: s5_v 24 to it; t0 t1 used",
    s5put => "a0's string (to its NUL) at t3, then NULs to the next 8 past its NUL; t3 past them, t4 its length; t5 t6 used",
    s5prim => "prim0's call (a0 its name, a1 its count, a2 a3 a4, a5 a string or 0) recorded: kind 1, or 4 where a2 is the address of jcond's label (s5_v 128), its number then; the name and string copied, their pointers beside them",
    s5label => "label's a0 recorded (kind 2); a0 .. a5 and t3 .. t6 kept",
    s5dbg => "dbgrowx's row recorded (kind 3: a0, t5 and dbg_cst as it is); a0 a1 kept",
    s5raw => "emit_raw's a1 bytes at a0 recorded (kind 5), copied",
    s5skip => "skip's a0 bytes recorded (kind 6)",
    s5body => "frame's body (s5, a0 its node): with -O2, outside the JIT and any window, the body's code recorded and made at its end (s5fl); s5_v 136 and 144 prim0's and label's addresses, for s5flush",
    s5cc => "code_call after a flush: C's asm, which reads cur_pc (primary, stmt, asmalign)",
);
$f =~ s/^(    (\w+):\n)/$1 . ($cm{$2} ? "      comment\n        $cm{$2}\n" : '')/mge;
$fc =~ s/^(      (\w+):\n)/$1 . ($cm{$2} ? "        comment\n          $cm{$2}\n" : '')/mge;
$f .= "    s5_msg:\n$blob    align\n      8\n";
# (page 0's emit_raw, skip, dbgrowx, place ... call them: at the top, in a layer of their own, the overflow of the top's layer 0:, its 255th child)
# (s5body, in the cc group: prim0's and label's addresses for s5flush, which cannot name them, where it opens a window: s5_v 136 and 144)
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${fc}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
once(\$t, "\n1:\n  comment\n    the C layer, then the constant data", "\n  0:\n${f}1:\n  comment\n    the C layer, then the constant data", 'the top layer 1:');

# ---- the bss: before mem_end (layer 4:)
once(\$t, "\n  mem_end:\n", "\n  s5_v:\n    reserve\n      192\n  s5_sb:\n    reserve\n      $SB\n  s5_rb:\n    reserve\n      $RB\n  mem_end:\n", 'mem_end');

# ---- the switches: s5flag in allflags' loop
edit(\$t, 'allflags', "      call\n        dbgflag\n", "      call\n        dbgflag\n      call\n        s5flag\n");
$t =~ s/^(      a0 a1: _start's count of arguments and pointer; past the switches -j N, -O)( and -g, in any order)$/$1, -O2 (with --optimiser PATH)$2/m or die "s5rec: allflags' comment\n";

# ---- the hooks that record: at the start of prim0, label (after their comments), emit_raw and skip, dbgrowx past its dbg_on
my $hook = sub {
    my ($name, $to, $at) = @_;
    my ($from, $end) = find(\$t, $name);
    my $e = substr($t, $from, $end - $from);
    $e =~ /^( *)\Q$name\E:\n/ or die "s5rec: $name\n";
    my $ind = length($1) + 2;
    my $pos = $+[0];
    if (defined $at) { my $i = index($e, $at); die "s5rec: $name: no place for its hook\n" if $i < 0 || index($e, $at, $i + 1) >= 0; $pos = $i + length $at }
    elsif (substr($e, $pos) =~ /^ {$ind}comment\n((?: {${\($ind + 2)}}.*\n)*)/) { $pos += $+[0] }
    substr($e, $pos, 0) = asm($ind, $rectest->($to)) . ' ' x $ind . "S5H:\n";
    substr($t, $from, $end - $from) = $e;
};
$hook->('prim0', 's5prim');
$hook->('label', 's5label');
$hook->('emit_raw', 's5raw');
$hook->('skip', 's5skip');
$hook->('dbgrowx', 's5dbg', "    la\n      dbg_on\n      t0\n    ld\n      0\n      t0\n      t0\n    beqz\n      R9\n      t0\n");

# ---- what reads cur_pc, out_end or glabels: a flush first (frame at its start, after its comment)
my $flush = sub {
    my ($name, $more) = @_;
    my ($from, $end) = find(\$t, $name);
    my $e = substr($t, $from, $end - $from);
    $e =~ /^( *)\Q$name\E:\n/ or die "s5rec: $name\n";
    my $ind = length($1) + 2;
    my $pos = $+[0];
    $pos += $+[0] if substr($e, $pos) =~ /^ {$ind}comment\n((?: {${\($ind + 2)}}.*\n)*)/;
    substr($e, $pos, 0) = asm($ind, $flcall . ($more // ''));
    substr($t, $from, $end - $from) = $e;
};
$flush->('frame');
# and right before each read of them, past what the function itself recorded (ltab's jump, ehmark's label, segto's pad):
# in every function of the C layer's and the page's that reads them, but those that make the code (code_call, emit_raw,
# skip, label, dbgrowx, ehcfi, eval_arg: at a flush's replay or outside a window), compile_page (outside every body),
# jcond (its label's number, s5prim), newtype (glabels its bound) and -O's opteemj
my %reads;
{
    my ($fn, $prev, @up);
    for (split /\n/, $t) {
        my ($i, $w) = /^( *)(.*)$/;
        my $d = length($i) / 2;
        $#up = $d - 1; push @up, $w;
        # a function: a label whose parent is a layer (0: 1: ..., the top's or the cc group's)
        $fn = $w =~ s/:$//r if $d > 0 && $w =~ /^\w+:$/ && $w !~ /^[0-9]+:$/ && $up[$d - 1] =~ /^[0-9]+:$/;
        $reads{$fn}++ if defined $prev && $prev eq 'la' && $w =~ /^(cur_pc|out_end|glabels)$/;
        $prev = $w;
    }
}
delete @reads{qw(code_call emit_raw skip label dbgrowx ehcfi eval_arg compile_page jcond newtype opteemj), grep { /^s5/ } keys %reads};
my @rd = sort keys %reads;
my $want = 'addr cc ctplace dbgarea dbgdata0 dbgdata1 dbgfn0 dbgfn1 dhead dtail ehlp ehmark generic global gocheck golabel jit ltab pagepad place rpend secplace segto write_output';
die "s5rec: what reads cur_pc, out_end or glabels: @rd, not $want\n" unless "@rd" eq $want;
for my $name (@rd) {
    my ($from, $end) = find(\$t, $name);
    my $e = substr($t, $from, $end - $from);
    my $n = $e =~ s/^( +)(la\n\1  (?:cur_pc|out_end|glabels)\n)/asm(length $1, $flcall) . "$1$2"/mge;
    substr($t, $from, $end - $from) = $e;
}
# generic: x's compile only for its type is not recorded (made and taken back as before)
$flush->('generic', "\nla s5_v t0\nld 16 t0 t1\naddi -16 t1 t1\nsd 16 t1 t0");
edit(\$t, 'generic', "        la\n          in_bss\n          t0\n        sd\n          0\n          t1\n          t0\n        addi\n          288\n          sp\n          sp\n",
    "        la\n          in_bss\n          t0\n        sd\n          0\n          t1\n          t0\n        addi\n          288\n          sp\n          sp\n" . asm(8, "la s5_v t0\nld 16 t0 t1\naddi 16 t1 t1\nsd 16 t1 t0"));
# C's asm (code_call) from the C layer: through s5cc (its constants of asm, eval_arg from constval, leafval
# and tconst, read no cur_pc C can name: a flush there broke chello, what the C layer had set for eval_arg)
for my $fn (qw(primary stmt asmalign)) {
    my ($from, $end) = find(\$t, $fn);
    my $e = substr($t, $from, $end - $from);
    my $n = $e =~ s/^( +)call\n(\1  )code_call\n/$1call\n$2s5cc\n/mg;
    die "s5rec: $fn calls code_call $n times\n" unless $n == 1;
    substr($t, $from, $end - $from) = $e;
}
# jcond: its label's number for s5prim (s5_v 128: label + 1) while seq makes its jump
edit(\$t, 'jcond', "        sd\n          8\n          t2\n          t1\n", "        sd\n          8\n          t2\n          t1\n" . asm(8, "la s5_v t1\nsd 128 t2 t1"),
    "        la\n          opte_v\n          t0\n        sd\n          8\n          zero\n          t0\n", "        la\n          opte_v\n          t0\n        sd\n          8\n          zero\n          t0\n" . asm(8, "la s5_v t0\nsd 128 zero t0"));
# frame: the body through s5body
edit(\$t, 'frame', "        jalr\n          0\n          s5\n          ra\n", "        call\n          s5body\n");
# parstart: a child's ffopt its own
edit(\$t, 'parstart', "    S7:\n", "    S7:\n      call\n        s5kid\n");

# ---- the layers stay within 255 children
{
    my $s = index($t, "\n0:\n");
    my $e = index($t, "\n1:\n", $s);
    my $n = () = substr($t, $s + 1, $e - $s) =~ /^  \S/mg;
    my $l = index($t, "\n  0:\n", $s);
    my $k = () = substr($t, $l + 1, $e - $l) =~ /^    \S/mg;
    my $b = index($t, "\n4:\n");
    my $m = () = substr($t, $b + 1) =~ /^  \S/mg;
    die "s5rec: the top's layer 0: has $n children, its new layer $k, the layer 4: $m\n" if $n > 255 || $k > 255 || $m > 255;
    print "s5rec: the top's layer 0: $n children (its new layer 0: $k), layer 4: $m\n";
}
save();

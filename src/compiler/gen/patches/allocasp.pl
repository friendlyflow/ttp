# allocasp.pl: alloca and variable-length arrays on the machine stack (the
# user's choice (b), 2026-12-05; fault 53: the shared page's alloca, one
# mmap'd region and alloca top, was neither per thread nor put back by
# longjmp). Only a function that calls alloca or has a variable-length
# array changes (ascan, as before); every other one is compiled as it was.
#
# In such a function (alstart, at frame's start: al_fn, -O off for it, the
# state of an enclosing one kept on al_stk):
# - ccamark declares a local F (al_off its offset from FP) and jumps to a
#   stub at the function's end (alstub, before the epilogue's label) that
#   sets F = FP - MAXD and jumps back: MAXD is the largest depth the C
#   layer reached in the function (al_max: almax after every store of a
#   larger CC_depth and in syncsp), rounded to 16, known there in the same
#   pass; its li is cc_li_big, one size in both passes. Every local and
#   temporary is above F.
# - syncsp sets SP = F - depth (cc_alfl) where it set FP - depth.
# - alloca n (the call of the shared page's alloca, call's alcallq) and a
#   variable-length array (ccacall) are cc_alloca off depth: F = (F - n) &
#   -16, SP down as much, the depth bytes at SP (what the expression has
#   pushed) copied down with it; the value is F, the block.
# - after a call of a function that returns twice (rjname: setjmp, vfork
#   ...) F = SP + depth (cc_alsync): a longjmp back frees the blocks since.
# - what was pushed at depth D is at F - D, not FP - D (cc_alpush): a
#   switch's value, a return's value over the exit actions, fpword's words.
# The epilogue sets SP from FP, which frees every block; the CFA is FP's.
# The shared page's alloca is a declaration now (its region and alloca top
# gone); alloca / & address stops (alnoaddr). Tests: progs/calloca2, ctime's
# callocaaddr (4 targets).
# Glibc's progs athreads, alongjmp, allocadepth (4 targets, -O).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# --- frame: alstart first, alstub before the epilogue's label, alend last
edit(\$t, 'cc/frame',
    "        sd\n          0\n          a0\n          t0\n        mv\n          a0\n          s4\n        mv\n          a1\n          s5\n" =>
    "        sd\n          0\n          a0\n          t0\n        mv\n          a0\n          s4\n        mv\n          a1\n          s5\n" . asm(8, "
    mv s4 a0
    call alstart
    mv s4 a0
    mv s5 a1
"),
    "        call\n          seclose\n        la\n          ccs\n          t0\n        ld\n          CC_epi\n          t0\n          a0\n        call\n          label\n" =>
    "        call\n          seclose\n" . asm(8, "
    call alstub
") . "        la\n          ccs\n          t0\n        ld\n          CC_epi\n          t0\n          a0\n        call\n          label\n",
    "        la\n          cc_curfn\n          t0\n        sd\n          0\n          zero\n          t0\n        leave3\n" =>
    asm(8, "
    call alend
") . "        la\n          cc_curfn\n          t0\n        sd\n          0\n          zero\n          t0\n        leave3\n");

# --- the largest depth: after each store of a larger CC_depth, and in syncsp
for my $f (qw(pushpop treserve orfn ehbody ehlp declare walocal)) {
    my ($from, $to) = find(\$t, $f);
    my $b = substr($t, $from, $to - $from);
    my $n = ($b =~ s/^( +)sd\n\1  CC_depth\n\1  (\w+)\n\1  t0\n/$1sd\n$1  CC_depth\n$1  $2\n$1  t0\n$1call\n$1  almax\n/m);
    die "allocasp: $f: no store of CC_depth\n" unless $n == 1;
    substr($t, $from, $to - $from) = $b;
}
edit(\$t, 'cc/syncsp',
    "        enter1\n        la\n          ccs\n          t0\n" =>
    "        enter1\n" . asm(8, "
    call almax
") . "        la\n          ccs\n          t0\n",
    "        call\n          li\n        la\n          cc_sp_s0_t0\n          a0\n        call\n          seq\n        leave1\n" =>
    "        call\n          li\n" . asm(8, "
    la al_on t0
    ld 0 t0 t0
    beqz SY1 t0
    la al_off t0
    ld 0 t0 a1
    la al_seqs a0
    call seq
    leave1
SY1:
") . "          la\n            cc_sp_s0_t0\n            a0\n          call\n            seq\n          leave1\n");

# --- ccalloca 3: ascan (an entry of ccalloca's); ccamark: F and the jump to
# the stub; ccacall: cc_alloca
edit(\$t, 'cc/ccalloca',
    "        j\n          ccamark\n        D1:\n" =>
    "        li\n          3\n          t0\n        beq\n          rel\n            D3\n          t0\n          a2\n        j\n          ccamark\n        D3:\n          j\n            ascan\n        D1:\n",
    "        M2:\n          li\n            1\n            a0\n          call\n            ccanode\n" =>
    "        M2:\n" . asm(10, "
    la al_fn t0
    ld 0 t0 t0
    beqz M2O t0
    li 1 a0
    call ccanode
    li TY_LONG a1
    call declare
    mv a0 s6
    call syncsp
    ld VAR_off s6 t1
    sub t1 zero t1
    la al_off t0
    sd 0 t1 t0
    call newlabel
    la al_lab t0
    sd 0 a0 t0
    call newlabel
    la al_back t0
    sd 0 a0 t0
    la al_lab t0
    ld 0 t0 a0
    call jump
    la al_back t0
    ld 0 t0 a0
    call label
    li 1 t1
    la al_on t0
    sd 0 t1 t0
    call syncsp
    leave3
") . "        M2O:\n          li\n            1\n            a0\n          call\n            ccanode\n",
    "        ccacall:\n          enter1\n          call\n            push\n" =>
    "        ccacall:\n          enter1\n" . asm(10, "
    la al_on t0
    ld 0 t0 t0
    beqz CC0 t0
    call alemit
    leave1
") . "        CC0:\n          call\n            push\n");

# --- call: the shared page's alloca is cc_alloca; F again after a call that returns twice
edit(\$t, 'cc/call',
    "      call:\n        enter8\n        mv\n          a0\n          s4\n        mv\n          a1\n          s5\n" =>
    "      call:\n        enter8\n        mv\n          a0\n          s4\n        mv\n          a1\n          s5\n" . asm(8, "
    mv s4 a0
    mv s5 a1
    call alcallq
    bnez CAX a0
"),
    "        LN9:\n          mv\n            s6\n            a0\n          call\n            setty\n          leave8\n" =>
    "        LN9:\n" . asm(10, "
    mv s4 a0
    call alrj
") . "          mv\n            s6\n            a0\n          call\n            setty\n          leave8\n");
{
    my ($from, $to) = find(\$t, 'cc/call');
    substr($t, $to, 0) = "        CAX:\n          leave8\n";
}

# --- what was pushed at depth D is at F - D in a function with F, not FP - D:
# the switch's value (case, casehi) and a return's value kept over the exit
# actions (seret), the words bitstore and vgen keep (fpword)
for my $f (qw(case casehi seret fpword)) {
    my ($from, $to) = find(\$t, "cc/$f");
    my $b = substr($t, $from, $to - $from);
    my $n = ($b =~ s/^( +)li\n\1  R_a0\n\1  a1\n\1call\n\1  li\n\1la\n\1  cc_add_s0\n\1  a0\n\1call\n\1  seq\n/$1call\n$1  alpush\n/mg);
    die "allocasp: $f: $n addresses of a push, not 1\n" unless $n == 1;
    substr($t, $from, $to - $from) = $b;
}

# --- addr: alloca / & address stops (each call is compiled in place)
edit(\$t, 'cc/addr',
    "        L1:\n          ld\n            NODE_content\n            s4\n            a0\n          lbu\n            NODE_content_len\n            s4\n            a1\n          mv\n            s4\n            a2\n          call\n            cfind\n" =>
    "        L1:\n" . asm(10, "
    mv s4 a0
    call alnoaddr
") . "          ld\n            NODE_content\n            s4\n            a0\n          lbu\n            NODE_content_len\n            s4\n            a1\n          mv\n            s4\n            a2\n          call\n            cfind\n");

# --- the functions
{
    my ($from, $to) = find(\$t, 'cc/ccalloca');
    substr($t, $to, 0) = fn('alstart', "
    # frame's start, a0 the function: the enclosing function's state kept
    # (al_stk), al_max 0, and al_fn 1 with -O off when the function calls
    # alloca or has a variable-length array (ascan)
    enter2
    mv a0 s4
    la al_sp t0
    ld 0 t0 t1
    li 4096 t2
    bgeu rel:AS8 t2 t1
    la al_stk t2
    add t1 t2 t2
    la al_fn t3
    ld 0 t3 t4
    sd 0 t4 t2
    la al_on t3
    ld 0 t3 t4
    sd 8 t4 t2
    la al_max t3
    ld 0 t3 t4
    sd 16 t4 t2
    la al_off t3
    ld 0 t3 t4
    sd 24 t4 t2
    la al_lab t3
    ld 0 t3 t4
    sd 32 t4 t2
    la al_back t3
    ld 0 t3 t4
    sd 40 t4 t2
    la al_opt t3
    ld 0 t3 t4
    sd 48 t4 t2
    addi 64 t1 t1
    sd 0 t1 t0
    la al_fn t0
    sd 0 zero t0
    la al_on t0
    sd 0 zero t0
    la al_max t0
    sd 0 zero t0
    mv s4 a0
    li 3 a2
    call ccalloca
    beqz AS9 a0
    li 1 t1
    la al_fn t0
    sd 0 t1 t0
    la opt_on t0
    ld 0 t0 t1
    la al_opt t2
    sd 0 t1 t2
    sd 0 zero t0
AS9:
    leave2
AS8:
    mv s4 a0
    la msg_cc a1
    li msg_cc_len a2
    j diename
", 6) . fn('alend', "
    # frame's end: never a frame too small (al_max past the stub's MAXD,
    # al_mxd: ttpc stops, naming the function), -O as it was, the enclosing
    # function's state again
    la al_on t0
    ld 0 t0 t0
    beqz AE0 t0
    la al_max t0
    ld 0 t0 t1
    la al_mxd t0
    ld 0 t0 t2
    bgeu rel:AE0 t1 t2
    la cc_curfn t0
    ld 0 t0 a0
    la al_seqs a1
    addi 46 a1 a1
    li 55 a2
    j diename
AE0:
    la al_fn t0
    ld 0 t0 t1
    beqz AE1 t1
    la al_opt t1
    ld 0 t1 t1
    la opt_on t2
    sd 0 t1 t2
AE1:
    la al_sp t0
    ld 0 t0 t1
    addi -64 t1 t1
    sd 0 t1 t0
    la al_stk t2
    add t1 t2 t2
    ld 0 t2 t4
    la al_fn t3
    sd 0 t4 t3
    ld 8 t2 t4
    la al_on t3
    sd 0 t4 t3
    ld 16 t2 t4
    la al_max t3
    sd 0 t4 t3
    ld 24 t2 t4
    la al_off t3
    sd 0 t4 t3
    ld 32 t2 t4
    la al_lab t3
    sd 0 t4 t3
    ld 40 t2 t4
    la al_back t3
    sd 0 t4 t3
    ld 48 t2 t4
    la al_opt t3
    sd 0 t4 t3
    ret
", 6) . fn('almax', "
    # al_max = the larger of it and CC_depth; every register kept
    addi -16 sp sp
    sd 0 t3 sp
    sd 8 t4 sp
    la ccs t3
    ld CC_depth t3 t3
    la al_max t4
    ld 0 t4 t4
    bge rel:AX9 t3 t4
    la al_max t4
    sd 0 t3 t4
AX9:
    ld 0 sp t3
    ld 8 sp t4
    addi 16 sp sp
    ret
", 6) . fn('alstub', "
    # before the epilogue's label, in a function with F: jump over the
    # stub; the stub sets F = FP - MAXD and jumps back after ccamark's jump
    enter1
    la al_on t0
    ld 0 t0 t0
    beqz ST9 t0
    la ccs t0
    ld CC_epi t0 a0
    call jump
    la al_lab t0
    ld 0 t0 a0
    call label
    la al_max t0
    ld 0 t0 a2
    addi 15 a2 a2
    andi -16 a2 a2
    la al_mxd t0
    sd 0 a2 t0
    sub a2 zero a2
    la cc_names a0
    addi 20 a0 a0
    li 2 a1
    la cc_names a5
    addi 47 a5 a5
    call prim
    la cc_add_s0 a0
    call seq
    la al_off t0
    ld 0 t0 a0
    li R_t0 a1
    call li
    la cc_add_t0_s0 a0
    call seq
    li TY_LONG a0
    call store
    la al_back t0
    ld 0 t0 a0
    call jump
ST9:
    leave1
", 6) . fn('alemit', "
    # cc_alloca off depth: V the bytes asked, then the block
    enter1
    la al_seqs a0
    addi 9 a0 a0
    li 2 a1
    la al_off t0
    ld 0 t0 a2
    la ccs t0
    ld CC_depth t0 a3
    li 0 a5
    call prim
    leave1
", 6) . fn('alcallq', "
    # call's: a0 the call, a1 what it calls; 1 when that is the shared
    # page's alloca in a function with F: its argument, cc_alloca, the type
    enter2
    mv a0 s4
    mv a1 s5
    la al_on t0
    ld 0 t0 t0
    beqz AQ8 t0
    ld NODE_content s5 t0
    lbu NODE_content_len s5 t1
    li 7 t2
    bne rel:AQ8 t2 t1
    mv t0 a0
    li 7 a1
    la al_seqs a2
    addi 39 a2 a2
    li 7 a3
    call streq
    beqz AQ8 a0
    mv s4 a0
    call open
    addi -16 sp sp
    sd 0 a0 sp
    sd 8 a1 sp
    li 1 a0
    call expr
    ld 0 sp a0
    ld 8 sp a1
    addi 16 sp sp
    call close
    call alemit
    mv s5 a0
    call dtype
    call setty
    li 1 a0
    leave2
AQ8:
    li 0 a0
    leave2
", 6) . fn('alrj', "
    # after a call (a0): F = SP + depth (cc_alsync) when it returns twice
    enter1
    la al_on t0
    ld 0 t0 t0
    beqz AR9 t0
    call rjname
    bltz AR9 a0
    la al_seqs a0
    addi 19 a0 a0
    li 2 a1
    la al_off t0
    ld 0 t0 a2
    la ccs t0
    ld CC_depth t0 a3
    li 0 a5
    call prim
AR9:
    leave1
", 6) . fn('alpush', "
    # V = the address of what was pushed at depth D (a0 = -D): FP - D, or
    # F - D in a function with F (cc_alpush; L and X kept, as fpword keeps them)
    enter1
    mv a0 s4
    la al_on t0
    ld 0 t0 t0
    bnez AP1 t0
    mv s4 a0
    li R_a0 a1
    call li
    la cc_add_s0 a0
    call seq
    leave1
AP1:
    la al_seqs a0
    addi 29 a0 a0
    li 2 a1
    la al_off t0
    ld 0 t0 a2
    sub s4 zero a3
    li 0 a5
    call prim
    leave1
", 6) . fn('alnoaddr', "
    # addr's leaf a0 that names no local: alloca stops the compile
    enter1
    mv a0 s4
    lbu NODE_content_len s4 t1
    li 6 t2
    bne rel:AN9 t2 t1
    ld NODE_content s4 a0
    li 6 a1
    la al_seqs a2
    addi 39 a2 a2
    li 6 a3
    call streq
    beqz AN9 a0
    mv s4 a0
    la al_seqs a1
    addi 101 a1 a1
    li 67 a2
    j diename
AN9:
    leave1
", 6);
}

# --- the names of the primitives and alloca's definition (one label: layer 2,
# before file_end, has room for one) and the state (bss, layer 3)
once(\$t, "  file_end:\n", "  al_seqs:\n    ascii\n      \\x01cc_alfl\\x00cc_alloca\\x00cc_alsync\\x00cc_alpush\\x00alloca:ttpc:\\x20the\\x20alloca\\x20frame\\x20of\\x20a\\x20function\\x20outgrew\\x20its\\x20stub:\\x20ttpc:\\x20alloca\\x20has\\x20no\\x20address,\\x20each\\x20call\\x20of\\x20it\\x20is\\x20compiled\\x20in\\x20place:\\x20\n  file_end:\n", 'file_end');
once(\$t, "  opt_on:\n", join('', map { "  $_:\n    reserve\n      8\n" } qw(al_fn al_on al_max al_mxd al_off al_lab al_back al_opt al_sp)) . "  al_stk:\n    reserve\n      4096\n  opt_on:\n", 'opt_on');
save();

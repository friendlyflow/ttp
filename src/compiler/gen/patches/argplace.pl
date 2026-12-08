# argplace.pl: wrong number of arguments names the C function it was found
# in (fault 57: tests4's tst-cleanup5 on riscv64, aarch64 and arm stopped
# with "wrong number of arguments: :" and no place). frame keeps the
# function it compiles in cc_curfn (0 after it); argcheck's message then
# ends in " (in name)": ttpc: wrong number of arguments: : (in tf_cancel).
# Outside a C function (asm, compile time on a page) it is as before. The
# two texts are written from the stack: layer 1, with the messages, is full.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'cc/frame',
    "        enter3\n        mv\n          a0\n          s4\n" =>
    "        enter3\n" . asm(8, "
    la cc_curfn t0
    sd 0 a0 t0
") . "        mv\n          a0\n          s4\n",
    "        call\n          ehframe1\n        leave3\n" =>
    "        call\n          ehframe1\n" . asm(8, "
    la cc_curfn t0
    sd 0 zero t0
") . "        leave3\n");
edit(\$t, 'cc/argcheck',
    "        la\n          msg_args\n          a1\n        li\n          msg_args_len\n          a2\n        j\n          diename\n" =>
    "        la\n          msg_args\n          a1\n        li\n          msg_args_len\n          a2\n        j\n          diename_in\n");
{
    my ($from, $to) = find(\$t, 'cc/diename');
    substr($t, $to, 0) = fn('diename_in', "
    # as diename (the definition a0, the message a1, its length a2), then
    # \" (in f)\", f the C function frame compiles (cc_curfn), if any
    la cc_curfn t0
    ld 0 t0 t0
    beqz DI9 t0
    ld NODE_content a0 s4
    lbu NODE_content_len a0 s5
    add s5 s4 t1
    lbu -1 t1 t1
    addi -58 t1 t1
    seqz t1 t1
    sub t1 s5 s5
    li STDERR a0
    li SYS_write a7
    ecall
    li STDERR a0
    mv s4 a1
    mv s5 a2
    li SYS_write a7
    ecall
    addi -16 sp sp
    li32 1852385312 t1
    sd 0 t1 sp
    li 32 t1
    sb 4 t1 sp
    li STDERR a0
    mv sp a1
    li 5 a2
    li SYS_write a7
    ecall
    la cc_curfn t0
    ld 0 t0 t0
    ld NODE_content t0 a1
    lbu NODE_content_len t0 a2
    add a2 a1 t1
    lbu -1 t1 t1
    addi -58 t1 t1
    seqz t1 t1
    sub t1 a2 a2
    li STDERR a0
    li SYS_write a7
    ecall
    li32 2601 t1
    sd 0 t1 sp
    li STDERR a0
    mv sp a1
    li 2 a2
    li SYS_write a7
    ecall
    li 1 a0
    j exit
DI9:
    j diename
", 6);
}
once(\$t, "  opt_on:\n", "  cc_curfn:\n    reserve\n      8\n  opt_on:\n", 'opt_on');
save();

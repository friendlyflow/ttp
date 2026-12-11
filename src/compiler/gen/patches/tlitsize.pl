# tlitsize.pl: & address of a typed literal (C's &(double){d}) takes a
# temporary of its type's size, not a word (fault 61, A-cxx, silent: arm's
# double *p = &(double){d} read 0). words.pl's & address of a : holding a
# typed literal (chain's CT) stores the value into a temporary of one slot
# (slot: 4 bytes on arm, 8 elsewhere), and treserve's scan (tscan) keeps a
# slot for it: a double on arm, a long double on the 64-bit targets, was
# stored past its room, over what lay above it. And it stored the value
# with store, which for a wide type (fwide: arm's double, a long double,
# its value the address of its bytes) writes nothing of them: arm's
# &(double){3} pointed at a word never written. Now both take the type's
# size, at least a slot and a multiple of one (tlitsz: the value's type in
# chain, the cast's type run in tscan, tlitszn), and a wide value is copied
# whole (tlstore: copytype, as unionwide.pl's). Test: progs/ctlitaddr
# (float, double, long double; 4 targets, -O).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'cc/chain', "          call\n            getty\n          mv\n            a0\n            s5\n          call\n            slot\n          la\n            ccs\n            t0\n          ld\n            CC_tnext\n" =>
    "          call\n            getty\n          mv\n            a0\n            s5\n          call\n            tlitsz\n          la\n            ccs\n            t0\n          ld\n            CC_tnext\n");
edit(\$t, 'cc/chain', "          la\n            cc_add_t0_s0\n            a0\n          call\n            seq\n          mv\n            s5\n            a0\n          call\n            store\n" =>
    "          la\n            cc_add_t0_s0\n            a0\n          call\n            seq\n          mv\n            s5\n            a0\n          call\n            tlstore\n");
edit(\$t, 'cc/tscan', "          call\n            tlit1\n          beqz\n            L31\n            a0\n          call\n            slot\n" =>
    "          call\n            tlit1\n          beqz\n            L31\n            a0\n" . asm(10, "
    ld 0 s6 t0
    ld NODE_children t0 t0
    ld 0 t0 a0
    call tlitszn
"));
{
    my ($from, $to) = find(\$t, 'cc/wlist');
    substr($t, $to, 0) = fn('tlstore', "
    # a0 a type: V's value into t0's address, copied whole where it is wide
    # (fwide: V its bytes' address)
    enter1
    mv a0 s4
    call fwide
    bnez TS1 a0
    mv s4 a0
    call store
    leave1
TS1:
    mv s4 a0
    call copytype
    leave1
", 6) . fn('tlitsz', "
    # a0 a type: the room of a typed literal of it, its size, at least a
    # slot and a multiple of one
    enter2
    call tsize
    mv a0 s4
    call slot
    mv a0 s5
    bge rel:TZ1 s4 s5
    addi -1 s5 t0
    add t0 s4 a0
    sub s5 zero t1
    and t1 a0 a0
    leave2
TZ1:
    mv s5 a0
    leave2
", 6) . fn('tlitszn', "
    # a0 tlit1's node (a cast): tlitsz of the type run of its children, a
    # slot where there is none
    enter1
    mv a0 s4
    lbu NODE_children_len s4 t0
    beqz TN8 t0
    ld NODE_children s4 a0
    slli 3 t0 t0
    add t0 a0 a1
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    call typerun
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
    bltz TN8 a0
    call tlitsz
    leave1
TN8:
    call slot
    leave1
", 6);
}
save();

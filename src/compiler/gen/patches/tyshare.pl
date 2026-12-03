# tyshare.pl: a pointer or function type is made once (fault 44, progs4's
# OpenSSL: "ttpc: too many types" on riscv64 and aarch64 with some 2060
# named types). newtype took a new record of the types' room (cc_types, 128
# MiB: 3355443 records of TY_sz) for every type it was asked for, and that
# room is only reset by a new pass, so each X * pointer a declaration, a
# cast or an & address reads, and each function's TY_FUNC, took one more:
# OpenSSL with glibc's pages took them all. Now newtype first looks for
# the same kind, base, count and size (a word: newtype's own rule, by
# CC_jit and ct_targ) among the records it made of TY_ADDRESS and TY_FUNC
# (tyfind: ty_hash, 2^20 slots of a record's address, at most 32 probes),
# and gives that record again; a new one goes into the slot tyfind found
# empty (ty_slot; ty_dummy when it found none or the kind is another). A
# record of a past pass is past CC_types (taken as empty) or is checked
# field by field, so the table is never cleared. Nothing changes a
# pointer's or a function's record after newtype (fields, struct and tlay
# write a struct's), and records of other kinds stay one per call.
# Test: progs/ctyshare.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'newtype', "        enter3\n" => "        enter3\n" . asm(8, "
    call tyfind
    bnez TYH a3
"), asm(8, "
L1:
    mv s4 a0
") => asm(8, "
L1:
    la ty_slot t0
    ld 0 t0 t0
    sd 0 s4 t0
    mv s4 a0
"));
{
    my ($from, $to) = find(\$t, 'newtype');
    substr($t, $to, 0) = asm(8, "
TYH:
    mv a3 a0
    leave3
");
}
{
    my ($from, $to) = find(\$t, 'cc/stmts');
    substr($t, $to, 0) = fn('tyfind', "
    # newtype's a0 a1 a2 (kept): a3 = a record of TY_ADDRESS or TY_FUNC made before with them, or 0; ty_slot the slot a new one goes in
    la ty_dummy t0
    la ty_slot t1
    sd 0 t0 t1
    li 0 a3
    li TY_ADDRESS t2
    beq rel:H1 t2 a0
    li TY_FUNC t2
    bne rel:H9 t2 a0
H1:
    li 8 t3
    la ccs t1
    ld CC_jit t1 t1
    beqz H6 t1
    la ct_targ t1
    ld 0 t1 t1
    beqz H7 t1
H6:
    la targ_word t1
    ld 0 t1 t3
H7:
    srli 4 a1 t4
    srli 20 a1 t5
    xor t5 t4 t4
    slli 7 a0 t5
    xor t5 t4 t4
    xor a2 t4 t4
    li32 1048575 t1
    and t1 t4 t4
    la ty_hash a4
    li 32 a5
H2:
    slli 3 t4 t5
    add a4 t5 t5
    ld 0 t5 t0
    beqz H5 t0
    la ccs t1
    ld CC_types t1 t1
    bgeu rel:H5 t1 t0
    ld TY_kind t0 t1
    bne rel:H4 t1 a0
    ld TY_base t0 t1
    bne rel:H4 t1 a1
    ld TY_count t0 t1
    bne rel:H4 t1 a2
    ld TY_size t0 t1
    bne rel:H4 t1 t3
    mv t0 a3
    ret
H4:
    addi 1 t4 t4
    li32 1048575 t1
    and t1 t4 t4
    addi -1 a5 a5
    bnez H2 a5
    ret
H5:
    la ty_slot t1
    sd 0 t5 t1
H9:
    ret
", 6);
}
once(\$t, "  tdefonly:\n    reserve\n      8\n", "  tdefonly:\n    reserve\n      8\n  ty_slot:\n    reserve\n      8\n  ty_dummy:\n    reserve\n      8\n  ty_hash:\n    reserve\n      8388608\n", 'tdefonly');
save();

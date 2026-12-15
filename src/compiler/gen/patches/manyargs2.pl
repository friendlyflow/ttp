# manyargs2.pl: a C call of up to 255 arguments (as many as a node has
# children), where manyargs.pl gave room for 64 and a 65th stopped with an
# empty "cannot compile:" (curl's lib557 calls curl_msnprintf with 131).
# args (and index's call through a function pointer, which had its own
# 64) keeps 256 types and a pair flag per argument (argpush), psetargs
# copies them to abi_types (256) and counts each argument's slots from the
# top of the pushed values in abi_cum, which pslot reads where it walked
# pair_args' mask (64 bits); that mask stays for the first 64 (fxcall's
# soft-fp calls give only it), which the
# JIT's calls (ttpc's own convention, not the target's ABI) still walk, so
# a compile time call of more than 64 stops, named. The ABI calls (abicall
# rvcall a64call x64call) keep 256 places of 32 bytes in their frames,
# and a function's own plan of its parameters (abipplan a64pplan x64pplan
# rvpplan) 256, where past 64 it read stale ones (silently wrong).
# More than 255 arguments stops with a message. Test cmanyargs2 (4 targets).
#
# Run on ttpc.ff, then with T=ttpc.defs.ff (its messages' lengths).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

if ($t =~ /^ttpc:\n/m) {
    once(\$t, "  msg_cc_len:\n    size\n      msg_cc\n",
        "  msg_cc_len:\n    size\n      msg_cc\n  msg_manyargs_len:\n    size\n      msg_manyargs\n  msg_jitargs_len:\n    size\n      msg_jitargs\n", 'msg_cc_len');
    save();
    exit;
}

# args: 2336 bytes: 0 the call's, 8 the pair mask of the first 64, 16 256 types, 2064 256 pair flags
edit(\$t, 'cc/args',
    "        addi\n          -528\n          sp\n          sp\n" => asm(8, "addi -2000 sp sp\naddi -336 sp sp\n"),
    "        L3:\n          li\n            1\n            a0\n          call\n            expr\n" =>
        "        L3:\n" . asm(10, "li 255 t0\nbge rel:LM t0 s6\nli 1 a0\ncall expr\n"),
    "          addi\n            528\n            sp\n            sp\n          leave8\n" =>
        asm(10, "addi 2000 sp sp\naddi 336 sp sp\nleave8\n") . asm(8, "LM:\nla msg_manyargs a1\nli msg_manyargs_len a2\nli 0 a4\nj die_name\n"));

# argpush: the type and the pair flag of argument s4 (0..254)
{
    my ($s, $e) = find(\$t, 'argpush');
    my $b = substr($t, $s, $e - $s);
    my $i = index($b, "        L1:\n          call\n            getty\n");
    $i >= 0 or die "manyargs2: argpush has no L1\n";
    substr($b, $i) = asm(8, "
L1:
    call getty
    mv a0 s6
    slli 3 s4 t0
    add t0 s5 t0
    sd 16 a0 t0
    mv s6 a0
    call hfbox
    mv s6 a0
    call pushv
    mv s6 a0
    call ispair
    add s4 s5 t0
    li32 2064 t1
    add t1 t0 t0
    sb 0 a0 t0
    beqz L9 a0
    li 64 t0
    bge rel:L9 t0 s4
    li 1 t0
    sll s4 t0 t0
    ld 8 s5 t1
    or t0 t1 t1
    sd 8 t1 s5
L9:
    leave3
");
    substr($t, $s, $e - $s) = $b;
}

# index's call through a function pointer (W1): the same 2336 bytes, and its room's word at 2336
edit(\$t, 'cc/index',
    "          addi\n            -544\n            sp\n            sp\n" => asm(10, "addi -2000 sp sp\naddi -352 sp sp\n"),
    "          sd\n            528\n            s8\n            sp\n" => asm(10, "li32 2336 t0\nadd t0 sp t0\nsd 0 s8 t0\n"),
    "        W2:\n          call\n            more\n          beqz\n            W3\n            a0\n" =>
        asm(8, "W2:\ncall more\nbeqz W3 a0\nli 255 t0\nbge rel:WM t0 s8\n"),
    "          ld\n            528\n            sp\n            t3\n          addi\n            544\n            sp\n            sp\n" =>
        asm(10, "li32 2336 t3\nadd t3 sp t3\nld 0 t3 t3\naddi 2000 sp sp\naddi 352 sp sp\n"));
{
    my ($s, $e) = find(\$t, 'cc/index');
    substr($t, $e, 0) = asm(8, "WM:\nla msg_manyargs a1\nli msg_manyargs_len a2\nli 0 a4\nj die_name\n");
}

# psetargs: a0 arguments, a1 the mask of the first 64 (fxcall's 1 or 2 have only that), a2 their types (args' and index's pair flags 2048 after them, read past 64)
{
    my ($s, $e) = find(\$t, 'psetargs');
    substr($t, $s, $e - $s) = fn('psetargs', "
    enter1
    li 65 t0
    blt rel:L0 t0 a0
    mv a0 s4
    call abion
    mv s4 a0
    bnez L0 t0
    la msg_jitargs a1
    li msg_jitargs_len a2
    li 0 a4
    j die_name
L0:
    la abi_types t1
    li 0 t2
LT:
    bge rel:LU a0 t2
    slli 3 t2 t3
    add t3 a2 t4
    ld 0 t4 t4
    add t3 t1 t3
    sd 0 t4 t3
    addi 1 t2 t2
    j LT
LU:
    la pair_args t0
    sd 0 a0 t0
    sd 8 a1 t0
    la abi_cum t5
    li 0 t1
    li 0 t2
LC:
    bge rel:LD a0 t2
    li 64 t3
    bge rel:LE t3 t2
    srl t2 a1 t3
    andi 1 t3 t3
    j LF
LE:
    add t2 a2 t3
    li32 2048 t4
    add t4 t3 t3
    lbu 0 t3 t3
LF:
    add t3 t1 t1
    addi 1 t1 t1
    slli 3 t2 t4
    add t4 t5 t4
    sd 0 t1 t4
    addi 1 t2 t2
    j LC
LD:
    sd 16 t1 t0
    leave1
", 6);
}

# pslot: t2 (the slots) less those of arguments 0..s9, the pushed value of argument s9 from the top
{
    my ($s, $e) = find(\$t, 'pslot');
    substr($t, $s, $e - $s) = fn('pslot', "
    la abi_cum t3
    slli 3 s9 t4
    add t4 t3 t3
    ld 0 t3 t3
    sub t3 t2 t2
    ret
", 6);
}

# the ABI calls: 256 places
for my $f (qw(abicall rvcall a64call x64call)) {
    my ($s, $e) = find(\$t, $f);
    my $b = substr($t, $s, $e - $s);
    $b =~ s/^(\s+)addi\n\s+-2000\n\s+sp\n\s+sp\n\s+addi\n\s+-160\n\s+sp\n\s+sp\n/asm(length $1, "addi -2000 sp sp\n" x 4 . "addi -304 sp sp\n")/me or die "manyargs2: $f has no frame\n";
    $b =~ s/^(\s+)addi\n\s+2000\n\s+sp\n\s+sp\n\s+addi\n\s+160\n\s+sp\n\s+sp\n/asm(length $1, "addi 2000 sp sp\n" x 4 . "addi 304 sp sp\n")/me or die "manyargs2: $f has no frame's end\n";
    $b =~ s/^(\s+li\n\s+)65(\n\s+t0\n\s+blt\n)/${1}256$2/m or die "manyargs2: $f has no limit\n";
    substr($t, $s, $e - $s) = $b;
}

once(\$t, "  abi_types:\n    reserve\n      512\n", "  abi_types:\n    reserve\n      2048\n", "abi_types");
# a function's parameters: 256 in abi_pplan (32 bytes each after its 32), where 64 were planned and the rest read stale plans
once(\$t, "  abi_pplan:\n    reserve\n      2080\n", "  abi_pplan:\n    reserve\n      8224\n", "abi_pplan");
for my $f (qw(abipplan a64pplan x64pplan rvpplan)) {
    my ($s, $e) = find(\$t, $f);
    my $b = substr($t, $s, $e - $s);
    $b =~ s/^(\s+li\n\s+)64(\n\s+t0\n\s+bge\n\s+rel\n\s+L4\n\s+t0\n\s+s7\n)/${1}256$2/m or die "manyargs2: $f has no limit\n";
    substr($t, $s, $e - $s) = $b;
}
once(\$t, "  gq_tab:\n    reserve\n      16384\n", "  gq_tab:\n    reserve\n      16384\n  abi_cum:\n    reserve\n      2048\n", "gq_tab");
my ($mf, $mt) = find(\$t, 'msg_untyped');
substr($t, $mt, 0) = "      msg_manyargs:\n        ascii\n          ttpc: a call of more than 255 arguments:\\x20\n      msg_jitargs:\n        ascii\n          ttpc: a call of more than 64 arguments in compile time (the calls of the JIT):\\x20\n";
save();

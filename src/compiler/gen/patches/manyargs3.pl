# manyargs3.pl: a C call of more than 255 arguments (the user's choice,
# 2026-12-17: numbered layers 0: 1: ... under the call, nestable, which
# ttpc reads as if every argument were a child of the call). open's
# flatkids already gives a layer's children as the parent's; past 255
# args and index's call through a pointer stopped (manyargs2.pl), their
# frames held 256 types and pair flags, abi_types and abi_cum 256, the ABI
# calls' frames 256 places. Now:
#   args and index's W1 make their frame after the cursor is open, as big
#   as its children need: 0 the call's, 8 the pair mask of the first 64,
#   16 the frame's size, 24 index's room word, from 32 a record of 16
#   bytes per argument (its type, then its pair flag) (argpush,
#   psetargs; fxcall's two types are records too);
#   abi_types, abi_cum and the ABI calls' places (abicall rvcall a64call
#   x64call) hold MA arguments; more than MA stops, named;
#   where such a call's stack arguments reach past what the target's
#   loads and stores off sp hold (riscv64 2000 bytes, arm 4095, aarch64
#   32760, 4095 with a large struct's copy), it stops, named "not yet"
#   (the far forms come next); x86_64 has no such bound.
# A call of at most 255 arguments is compiled as before.
# Test: progs/cmanyargs3 (x86_64, aarch64; riscv64 and arm stop "not yet").
#
# Run on ttpc.ff, then with T=ttpc.defs.ff (its messages' lengths).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
my $MA = 16384;
my $PL = 112 + 32 * $MA;    # an ABI call's frame: its 112, MA places of 32

if ($t =~ /^ttpc:\n/m) {
    once(\$t, "  msg_manyargs_len:\n    size\n      msg_manyargs\n",
        "  msg_manyargs_len:\n    size\n      msg_manyargs\n  msg_armstack_len:\n    size\n      msg_armstack\n  msg_a64stack_len:\n    size\n      msg_a64stack\n", 'msg_manyargs_len');
    save();
    exit;
}

# the frame of the records: 32 + 16 per child the cursor holds, to 16
my $frame = "
    la ccs t0
    ld CC_cur t0 t1
    ld CC_end t0 t2
    sub t1 t2 t2
    slli 1 t2 t2
    addi 47 t2 t2
    andi -16 t2 t2
    sub t2 sp sp
    sd 16 t2 sp
";

edit(\$t, 'cc/args',
    asm(8, "addi -2000 sp sp\naddi -336 sp sp\nsd 0 a1 sp\nsd 8 zero sp\ncall open\n") =>
        asm(8, "mv a1 s11\ncall open\n$frame\nsd 0 s11 sp\nsd 8 zero sp\n"),
    asm(10, "li 255 t0\nbge rel:LM t0 s6\n") => asm(10, "li32 $MA t0\nbge rel:LM t0 s6\n"),
    asm(10, "ld 8 sp a1\naddi 16 sp a2\ncall psetargs\n") => asm(10, "ld 8 sp a1\naddi 32 sp a2\ncall psetargs\n"),
    asm(10, "addi 2000 sp sp\naddi 336 sp sp\nleave8\n") => asm(10, "ld 16 sp t0\nadd t0 sp sp\nleave8\n"));

edit(\$t, 'cc/index',
    asm(10, "addi -2000 sp sp\naddi -352 sp sp\nsd 0 zero sp\nsd 8 zero sp\nli32 2336 t0\nadd t0 sp t0\nsd 0 s8 t0\n") =>
        asm(10, "$frame\nsd 0 zero sp\nsd 8 zero sp\nsd 24 s8 sp\n"),
    asm(10, "li 255 t0\nbge rel:WM t0 s8\n") => asm(10, "li32 $MA t0\nbge rel:WM t0 s8\n"),
    asm(10, "ld 8 sp a1\naddi 16 sp a2\ncall psetargs\nli32 2336 t3\nadd t3 sp t3\nld 0 t3 t3\naddi 2000 sp sp\naddi 352 sp sp\n") =>
        asm(10, "ld 8 sp a1\naddi 32 sp a2\ncall psetargs\nld 24 sp t3\nld 16 sp t4\nadd t4 sp sp\n"));

# argpush: argument s4's record at s5 + 32 + 16 s4: its type, its pair flag
edit(\$t, 'argpush',
    asm(10, "slli 3 s4 t0\nadd t0 s5 t0\nsd 16 a0 t0\n") => asm(10, "slli 4 s4 t0\nadd t0 s5 t0\nsd 32 a0 t0\n"),
    asm(10, "add s4 s5 t0\nli32 2064 t1\nadd t1 t0 t0\nsb 0 a0 t0\n") => asm(10, "slli 4 s4 t0\nadd t0 s5 t0\nsb 40 a0 t0\n"));

# psetargs: a2 the records (16 bytes each: the type, the pair flag)
edit(\$t, 'psetargs',
    asm(8, "LT:\nbge rel:LU a0 t2\nslli 3 t2 t3\nadd t3 a2 t4\nld 0 t4 t4\n") =>
        asm(8, "LT:\nbge rel:LU a0 t2\nslli 4 t2 t4\nadd t4 a2 t4\nld 0 t4 t4\nslli 3 t2 t3\n"),
    asm(8, "LE:\nadd t2 a2 t3\nli32 2048 t4\nadd t4 t3 t3\nlbu 0 t3 t3\n") =>
        asm(8, "LE:\nslli 4 t2 t3\nadd t3 a2 t3\nlbu 8 t3 t3\n"));

# fxcall: its two types as two records
edit(\$t, 'fxcall', asm(8, "sd 8 a4 sp\n") => asm(8, "sd 16 a4 sp\n"), asm(8, "ld 8 sp a0\n") => asm(8, "ld 16 sp a0\n"));

# the ABI calls: MA places
for my $f (qw(abicall rvcall a64call x64call)) {
    my ($s, $e) = find(\$t, $f);
    my $b = substr($t, $s, $e - $s);
    my $n = 0;
    $n += $b =~ s/^(\s+)addi\n\s+-2000\n\s+sp\n\s+sp\n(?:\1addi\n\s+-2000\n\s+sp\n\s+sp\n){3}\1addi\n\s+-304\n\s+sp\n\s+sp\n/asm(length $1, "li32 $PL t0\nsub t0 sp sp\n")/me;
    $n += $b =~ s/^(\s+)addi\n\s+2000\n\s+sp\n\s+sp\n(?:\1addi\n\s+2000\n\s+sp\n\s+sp\n){3}\1addi\n\s+304\n\s+sp\n\s+sp\n/asm(length $1, "li32 $PL t5\nadd t5 sp sp\n")/meg;
    $n >= 2 or die "manyargs3: $f has no frame ($n)\n";
    $b =~ s/^(\s+)li\n\s+256\n(\s+)t0\n(\s+blt\n)/asm(length $1, "li32 " . ($MA + 1) . " t0\n") . $3/me or die "manyargs3: $f has no limit\n";
    substr($t, $s, $e - $s) = $b;
}
once(\$t, "  abi_types:\n    reserve\n      2048\n", "  abi_types:\n    reserve\n      " . 8 * $MA . "\n", "abi_types");
once(\$t, "  abi_cum:\n    reserve\n      2048\n", "  abi_cum:\n    reserve\n      " . 8 * $MA . "\n", "abi_cum");
# not yet: where a call of more than 255 arguments reaches past the offsets of the target's loads and stores off sp
# (arm: ldr/str imm12, 4095 bytes, 4 per slot; aarch64: the scaled imm12 of an 8-byte ldr/str, 32760, 16 per slot,
# and add's imm12, 4095, to a large struct's copy; riscv64: rvfar.pl's 2000 bytes, its message in these words)
edit(\$t, 'abicall', asm(8, "L4:\nla pair_args t0\nld 16 t0 s11\n") => asm(8, "
L4:
    la pair_args t0
    ld 16 t0 s11
    ld 0 t0 t1
    li 255 t2
    bge rel:L4A t1 t2
    slli 2 s11 t2
    add s10 t2 t2
    li32 4095 t3
    bge rel:L4A t2 t3
    la msg_armstack a1
    li msg_armstack_len a2
    li 0 a4
    j die_name
L4A:
"));
edit(\$t, 'a64call', asm(8, "L5:\nli 0 s9\n") => asm(8, "
L5:
    la pair_args t0
    ld 0 t0 t1
    li 255 t2
    bge rel:L5A t1 t2
    ld 88 sp t2
    slli 4 t2 t2
    add s10 t2 t2
    li32 32760 t3
    blt rel:L5Z t2 t3
    ld 24 sp t2
    beqz L5A t2
    li32 4095 t3
    bge rel:L5A s10 t3
L5Z:
    la msg_a64stack a1
    li msg_a64stack_len a2
    li 0 a4
    j die_name
L5A:
    li 0 s9
"));
once(\$t, "          ttpc: a call whose arguments take more than 2000 bytes of riscv64's stack:\\x20\n",
    "          ttpc: not yet: a call's stack arguments past 2000 bytes on riscv64:\\x20\n      msg_armstack:\n        ascii\n          ttpc: not yet: a call's stack arguments past 4095 bytes on arm:\\x20\n      msg_a64stack:\n        ascii\n          ttpc: not yet: a call's stack arguments past 32760 bytes on aarch64 (4095 with a large struct's copy):\\x20\n", 'msg_rvstack');
once(\$t, "          ttpc: a call of more than 255 arguments:\\x20\n", "          ttpc: a call of more than $MA arguments:\\x20\n", "msg_manyargs");
save();

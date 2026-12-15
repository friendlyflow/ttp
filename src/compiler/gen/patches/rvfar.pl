# rvfar.pl: a riscv64 call whose arguments reach past 2000 bytes from sp.
# rvcall copies each pushed argument (above the stack's arguments and the
# large structs' copies, s10 bytes) with loads and stores off sp, whose
# offsets are 12 bits: past 2000 it stopped with an empty "cannot compile:"
# (a call of 140 arguments of manyargs2.pl, curl's lib557 of 131). There
# ("far") the call sets t6 = sp + s10 (cc_rv_base) and reads the pushed
# values off t6: rvp, which rvput0, rvput1 and rvcpw call for a64p, takes
# each load from a pushed slot (rv_farmap: cc_rv_ld8 ... cc_rv_ldfh,
# cc_rv_stkw) as its t6 form (cc_rv_ld8f ...), and the call through a
# pointer is cc_rv_callpf. The stores (the stack's arguments, the copies)
# stay off sp. Each part still has 2000 bytes; past that the call stops,
# named. Test cmanyargs2 (riscv64 +-O).
#
# Run on ttpc.ff, with T=ttpc.defs.ff (its message's length), and with
# T=macros/riscv64.ff.txt (the t6 forms), then make refresh.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my @src = qw(ld8 ld4 ld2 ld2u ld1 ld1u lds ldd ldw ldl ldh ldhu ldb ldbu ldfs ldfd ldfh stkw);

if ($tf =~ m{riscv64\.ff\.txt$}) {
    my $add = '';
    for my $n (@src, 'callp') {
        my ($s, $e) = find(\$t, "cc_rv_$n");
        my $b = substr($t, $s, $e - $s);
        $b =~ s/^  cc_rv_$n:\n/  cc_rv_${n}f:\n/ or die "rvfar: cc_rv_$n\n";
        $b =~ s/^      sp\n/      t6\n/m or die "rvfar: cc_rv_$n has no sp\n";
        $add .= $b;
    }
    my ($s, $e) = find(\$t, 'cc_rv_callp');
    substr($t, $e, 0) = "  comment\n    A call whose pushed arguments are past 2000 bytes from SP (rvfar.pl): cc_rv_base k: t6 = SP + k, where they start; cc_rv_ld8f r s ... cc_rv_ldfhf r s k, cc_rv_stkwf s d k, cc_rv_callpf off: as cc_rv_ld8 ..., the pushed value at t6 + s (off).\n"
        . "  cc_rv_base:\n    k\n    li32\n      k\n      t6\n    add\n      sp\n      t6\n      t6\n" . $add;
    save();
    exit;
}

if ($t =~ /^ttpc:\n/m) {
    once(\$t, "  msg_cc_len:\n    size\n      msg_cc\n",
        "  msg_cc_len:\n    size\n      msg_cc\n  msg_rvstack_len:\n    size\n      msg_rvstack\n", 'msg_cc_len');
    save();
    exit;
}

# rvcall: near (t6 not used, 104(sp) = s10) or far (rv_far 1, 104(sp) = 0, the pushed values off t6)
edit(\$t, 'rvcall',
    "          li\n            2000\n            t1\n          blt\n            rel\n              L41\n            t1\n            t0\n          li\n            0\n            a0\n          call\n            bad\n        L41:\n" => asm(10, "
    sd 104 s10 sp
    la rv_far t2
    sd 0 zero t2
    li 2000 t1
    blt rel:L41 t1 t0
    bge rel:LZ t1 s10
    ld 88 sp t0
    slli 3 t0 t0
    bge rel:LZ t1 t0
    sd 104 zero sp
    li 1 t1
    sd 0 t1 t2
") . "        L41:\n",
    "        L5:\n          li\n            0\n            s9\n" => asm(8, "
L5:
    la rv_far t0
    ld 0 t0 t0
    beqz L50 t0
    la rvn_base a0
    li 1 a1
    mv s10 a2
    call a64p
L50:
    li 0 s9
"),
    "        LC:\n          ld\n            88\n            sp\n            t0\n          slli\n            3\n            t0\n            t0\n          add\n            s10\n            t0\n            a1\n          la\n            rvn_callp\n            a0\n          call\n            seq\n" => asm(8, "
LC:
    ld 88 sp t0
    slli 3 t0 t0
    ld 104 sp a1
    add a1 t0 a1
    la rvn_callp a0
    la rv_far t1
    ld 0 t1 t1
    beqz LC1 t1
    la rvn_callpf a0
LC1:
    call seq
"),
    "        LD:\n" => "        LD:\n" . asm(10, "la rv_far t0\nsd 0 zero t0\n"));
{
    my ($s, $e) = find(\$t, 'rvcall');
    my $b = substr($t, $s, $e - $s);
    my $n = $b =~ s/^(\s+)slli\n(\s+)3\n\s+t2\n\s+t2\n\s+add\n\s+s10\n\s+t2\n\s+a4\n/asm(length $1, "slli 3 t2 t2\nld 104 sp a4\nadd a4 t2 a4\n")/mge;
    $n == 2 or die "rvfar: rvcall has $n sources\n";
    $b .= asm(8, "LZ:\nla msg_rvstack a1\nli msg_rvstack_len a2\nli 0 a4\nj die_name\n");
    substr($t, $s, $e - $s) = $b;
}
for my $f (qw(rvput0 rvput1 rvcpw)) {
    my ($s, $e) = find(\$t, $f);
    my $b = substr($t, $s, $e - $s);
    my $n = $b =~ s/^(\s+)call\n(\s+)a64p\n/$1call\n$2rvp\n/mg;
    $n or die "rvfar: $f calls no a64p\n";
    substr($t, $s, $e - $s) = $b;
}

# rvp: a64p, a load from a pushed slot in its t6 form where the call is far
my $h = fn('rvp', "
    la rv_far t0
    ld 0 t0 t0
    beqz RP9 t0
    la rv_farmap t1
RP1:
    ld 0 t1 t2
    beqz RP9 t2
    beq rel:RP2 t2 a0
    addi 16 t1 t1
    j RP1
RP2:
    ld 8 t1 a0
RP9:
    j a64p
", 6);
sub esc { my $s = shift; $s =~ s/([^\x21-\x7e])/sprintf '\\x%02x', ord $1/ge; $s }
for my $n (@src, 'base') {
    my $b = "cc_rv_" . ($n eq 'base' ? 'base' : "${n}f") . "\0";
    $b .= "\0" x (-length($b) % 8);
    $h .= "      rvn_" . ($n eq 'base' ? 'base' : "${n}f") . ":\n        ascii\n          " . esc($b) . "\n";
}
{
    my $b = "\x01cc_rv_callpf\0"; $b .= "\0" x (-length($b) % 8);
    $h .= "      rvn_callpf:\n        ascii\n          " . esc($b) . "\n";
}
$h .= "      rv_farmap:\n" . join('', map { "        dword\n          rvn_$_\n        dword\n          rvn_${_}f\n" } @src) . "        dword\n          0\n";
{
    my ($from, $to) = find(\$t, 'cc/4');
    substr($t, $to, 0) = $h;
}
once(\$t, "  abi_cum:\n    reserve\n      2048\n", "  abi_cum:\n    reserve\n      2048\n  rv_far:\n    reserve\n      8\n", 'abi_cum');
my ($mf, $mt) = find(\$t, 'msg_manyargs');
substr($t, $mt, 0) = "      msg_rvstack:\n        ascii\n          ttpc: a call whose arguments take more than 2000 bytes of riscv64's stack:\\x20\n";
save();

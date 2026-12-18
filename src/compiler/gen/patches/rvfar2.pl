# rvfar2.pl: a riscv64 call whose stack arguments reach past 2000 bytes
# from sp (manyargs3.pl stopped it "not yet": rvfar.pl's t6 holds the
# pushed values only where they and the stack's arguments each take less
# than 2000 bytes). Such a call is far2 now (rv_far 2): every load and
# store of rvput0, rvput1, rvcpw and the call through a pointer goes
# through rvq, which gives each offset off sp a base of its own: t6 for
# what is read (a pushed value, a large struct's copy), t5 for what is
# written (a stack argument), each = SP + k (k the offset's multiple of
# 2048 below it, cc_rv_base, cc_rv_base5), and the form of the primitive
# off them (cc_rv_ld8f ... of rvfar.pl, cc_rv_stg, cc_rv_stkwg,
# cc_rv_stadrg, cc_rv_adrg, cc_rv_callpf). t5 and t6 are no register of
# the C layer's between primitives (t5 is a pair primitive's own). A call
# that compiled before compiles as before. Test: progs/cmanyargs3 and
# cmanyargs4 (10000 arguments) on riscv64.
#
# Run on ttpc.ff, and with T=macros/riscv64.ff.txt (the new forms), then
# make refresh.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my @ld = qw(ld8 ld4 ld2 ld2u ld1 ld1u lds ldd ldw ldl ldh ldhu ldb ldbu ldfs ldfd ldfh);

if ($tf =~ m{riscv64\.ff\.txt$}) {
    my ($s, $e) = find(\$t, 'cc_rv_callpf');
    substr($t, $e, 0) = "  comment\n    A call whose stack arguments are past 2000 bytes from SP (rvfar2.pl): cc_rv_base5 k: t5 = SP + k;\n    cc_rv_stg d, cc_rv_stkwg s d k, cc_rv_stadrg c d, cc_rv_adrg r c: as cc_rv_st ..., what is read at t6 + s (c), what is written at t5 + d.\n"
        . "  cc_rv_base5:\n    k\n    li32\n      k\n      t5\n    add\n      sp\n      t5\n      t5\n"
        . "  cc_rv_stg:\n    d\n    sd\n      d\n      t1\n      t5\n"
        . "  cc_rv_stkwg:\n    s\n    d\n    k\n    ld\n      s\n      t6\n      t2\n    ld\n      k\n      t2\n      t1\n    sd\n      d\n      t1\n      t5\n"
        . "  cc_rv_stadrg:\n    c\n    d\n    addi\n      c\n      t6\n      t1\n    sd\n      d\n      t1\n      t5\n"
        . "  cc_rv_adrg:\n    r\n    c\n    addi\n      c\n      t6\n      r\n";
    save();
    exit;
}

# rvcall: where manyargs3.pl stopped (the stack's arguments or the pushed values past 2000 bytes), far2
edit(\$t, 'rvcall',
    asm(8, "L41:\n") => asm(10, "j L41\n") . asm(8, "
LF2:
    li 2 t1
    sd 0 t1 t2
L41:
"),
    asm(8, "L5:\nla rv_far t0\nld 0 t0 t0\nbeqz L50 t0\n") => asm(8, "L5:\nla rv_far t0\nld 0 t0 t0\nli 1 t1\nbne rel:L50 t1 t0\n"),
    asm(10, "beqz LC1 t1\nla rvn_callpf a0\n") => asm(10, "beqz LC1 t1\nli 2 t2\nbeq rel:LC2 t2 t1\nla rvn_callpf a0\n"));
{
    my ($s, $e) = find(\$t, 'rvcall');
    my $b = substr($t, $s, $e - $s);
    my $n = $b =~ s/^(\s+)bge\n(\s+)rel\n\s+LZ\n/$1bge\n$2rel\n$2  LF2\n/mg;
    $n == 2 or die "rvfar2: rvcall has $n stops\n";
    $b .= asm(8, "LC2:\nmv a1 a2\nli 1 a1\nla rvn_callp0 a0\ncall rvp\nj LD\n");
    substr($t, $s, $e - $s) = $b;
}
# rvp: in far2, rvq
edit(\$t, 'rvp', asm(8, "la rv_far t0\nld 0 t0 t0\nbeqz RP9 t0\n") => asm(8, "la rv_far t0\nld 0 t0 t0\nbeqz RP9 t0\nli 2 t1\nbeq rel:RQ t1 t0\n"));
{
    my ($s, $e) = find(\$t, 'rvp');
    substr($t, $e, 0) = asm(8, "RQ:\nj rvq\n");
}
{
    my ($s, $e) = find(\$t, 'rvp');
    my $e2 = $e;
    # rvq: a64p's a0 (the primitive) a1 (its count) a2 a3 a4, each offset off sp given its base
    my $q = fn('rvq', "
    enter5
    la rvq_args t0
    sd 0 a2 t0
    sd 8 a3 t0
    sd 16 a4 t0
    mv a0 s4
    mv a1 s5
    la rv_far2map t1
Q1:
    ld 0 t1 t2
    beqz Q8 t2
    beq rel:Q2 t2 a0
    addi 32 t1 t1
    j Q1
Q2:
    ld 8 t1 s4
    ld 16 t1 s6
    ld 24 t1 s7
    bltz Q3 s6
    la rvq_args t0
    slli 3 s6 t2
    add t2 t0 s8
    ld 0 s8 t3
    li32 -2048 t4
    and t4 t3 a2
    sub a2 t3 t3
    sd 0 t3 s8
    la rvn_base a0
    li 1 a1
    call a64p
Q3:
    bltz Q4 s7
    la rvq_args t0
    slli 3 s7 t2
    add t2 t0 s8
    ld 0 s8 t3
    li32 -2048 t4
    and t4 t3 a2
    sub a2 t3 t3
    sd 0 t3 s8
    la rvn_base5 a0
    li 1 a1
    call a64p
Q4:
    mv s4 a0
Q8:
    mv s5 a1
    la rvq_args t0
    ld 0 t0 a2
    ld 8 t0 a3
    ld 16 t0 a4
    call a64p
    leave5
", 6);
    substr($t, $e2, 0) = $q;
}

sub esc { my $s = shift; $s =~ s/([^\x21-\x7e])/sprintf '\\x%02x', ord $1/ge; $s }
my $h = '';
# (callp0, callpf0: cc_rv_callp's names as a64p takes them; rvn_callp, rvn_callpf are seq's, a count before)
for my $n (qw(base5 stg stkwg stadrg adrg callp0 callpf0)) {
    my $b = "cc_rv_" . ($n =~ s/0$//r) . "\0"; $b .= "\0" x (-length($b) % 8);
    $h .= "      rvn_$n:\n        ascii\n          " . esc($b) . "\n";
}
# the far2 map: the primitive, its form off the bases, the index (0..2 of a2..a4) of what is read off t6, of what is written off t5 (-1 none)
$h .= "      rv_far2map:\n";
my @map = ((map { [$_, "${_}f", 1, -1] } @ld), ['stkw', 'stkwg', 0, 1], ['st', 'stg', -1, 0], ['stadr', 'stadrg', 0, 1], ['adr', 'adrg', 1, -1], ['callp0', 'callpf0', 0, -1]);
for (@map) {
    my ($n, $f, $r, $w) = @$_;
    $h .= "        dword\n          rvn_$n\n        dword\n          rvn_$f\n        dword\n          $r\n        dword\n          $w\n";
}
$h .= "        dword\n          0\n";
{
    my ($from, $to) = find(\$t, 'cc/4');
    substr($t, $to, 0) = $h;
}
once(\$t, "  rv_far:\n    reserve\n      8\n", "  rv_far:\n    reserve\n      8\n  rvq_args:\n    reserve\n      24\n", 'rv_far');
save();

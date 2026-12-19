# optia.pl: -O, optidx.pl's element and field on arm too (lane S4), after
# optqi.pl; run with T=macros/arm.ff.txt (then make refresh), then on
# ttpc.ff (in src/compiler: it reads macros/arm.ff.txt).
#
#   a[i] on arm was movw lr, #k (k into X), mul r0, r0, lr, the base into
#   L (pop {ip}), add r0, ip, r0, the load (ldrb r0, [r0]); p->x movw lr,
#   #d, add r0, r0, lr, the load. Stage C's states 40..46 (optidx.pl,
#   optidxn.pl: riscv64, aarch64) now run on arm too (targ_abi 1); what
#   they make there is
#     V = L + V * k (cc_addsl n, k = 2^n: add r0, ip, r0, lsl #n; cc_add
#       where k is 1);
#     the load at V + d (cc_lddx_X d: ldrsb ldrsh ldrb ldrh ldr r0, [r0,
#       #d]) where d is in -255..255 (ldrh's 8 bits), else V + d first and
#       cc_lddx_X 0;
#     V + d (cc_addxd d: add r0, r0, #d) where d is in 0..255, else li d
#       into X and cc_addx as before;
#     p - q of chars (state 40 and cc_ptrdiff, k 1): cc_ptrd1 (sub r0, ip,
#       r0), as on aarch64; other sizes as before.
#   X is not k after them, as on the other targets (the C layer sets X
#   right before each primitive that reads it). The names and parameters
#   are optidxn.pl's (the shared page's macros of riscv64 and aarch64).
#
# The decisions depend only on the primitives' names, li's values and the
# target, the same in both passes. Not inside compile time. Without -O
# every byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my @tx = qw(i8 i16 i32 i64 u8 u16 u32 u64);

# ---- the macros (T=macros/arm.ff.txt; the other targets have theirs: optidx.pl, optidxn.pl)
if ($tf =~ m{macros/} && $tf =~ m{(?:^|/)(\w+)\.ff\.txt$}) {
    exit unless $1 eq 'arm';
    die "optia: $tf has cc_addsl already\n" if $t =~ /^  cc_addsl:$/m;
    my %ld = (i8 => 'ldrsb', i16 => 'ldrsh', i32 => 'ldr', i64 => 'ldr', u8 => 'ldrb', u16 => 'ldrh', u32 => 'ldr', u64 => 'ldr');
    # (the bodies as cc_add, cc_load_X and cc_ptrdiff have them)
    $t =~ /^  cc_add:\n    add\n      r0\n      r12\n      r0\n/m or die "optia: cc_add is not add r0 r12 r0\n";
    $t =~ /^  cc_ptrdiff:\n    sub\n      r0\n      r12\n      r0\n/m or die "optia: cc_ptrdiff does not start with sub r0 r12 r0\n";
    for (@tx) { $t =~ /^  cc_load_$_:\n    $ld{$_}\n      0\n      r0\n      r0\n/m or die "optia: cc_load_$_ is not $ld{$_} 0 r0 r0\n" }
    my $m = fn('cc_addsl', "n\nadd.lsl n r0 r12 r0");
    $m .= fn("cc_lddx_$_", "d\n$ld{$_} d r0 r0") for @tx;
    $m .= fn('cc_addxd', "d\naddi 0 d r0 r0");
    $m .= fn('cc_ptrd1', "sub r0 r12 r0");
    my $c = "    cc_addsl n (optia.pl): V = L + V * 2^n (add, lsl #n); cc_lddx_X d: the load at V + d (d -255..255); cc_addxd d: V + d (d 0..255); cc_ptrd1: L - V, as cc_ptrdiff of chars.\n";
    $t =~ s/^(opt:\n  comment\n(?:    .*\n)+)/$1$c/m or die "optia: no opt: group in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$m/m or die "optia: no opt: group in $tf\n";
    save();
    exit;
}
{
    open my $h, '<', "macros/arm.ff.txt" or die "optia: macros/arm.ff.txt: $!\n";
    local $/; my $s = <$h>;
    $s =~ /^  cc_addsl:\n/m or die "optia: macros/arm.ff.txt has no cc_addsl (T=macros/arm.ff.txt first)\n";
}

# ---- optc: states 40..46 on arm too (targ_abi 1..4)
edit(\$t, 'optc', asm(8, "
    OXT:
    li 40 t0
    bge rel:OX1 t0 s10
    bnez OTOP s10
    la targ_abi t0
    ld 0 t0 t0
    addi -2 t0 t0
    li 2 t1
    bltu rel:OTOP t0 t1
"), asm(8, "
    OXT:
    li 40 t0
    bge rel:OX1 t0 s10
    bnez OTOP s10
    la targ_abi t0
    ld 0 t0 t0
    addi -1 t0 t0
    li 3 t1
    bltu rel:OTOP t0 t1
"));
# (state 40 and cc_ptrdiff: on aarch64 and arm only k 1)
edit(\$t, 'optc', asm(10, "
    la targ_abi t0
    ld 0 t0 t0
    addi -2 t0 t0
    seqz t0 t0
    la optx_k t1
"), asm(10, "
    la targ_abi t0
    ld 0 t0 t0
    addi -1 t0 t0
    srli 1 t0 t0
    seqz t0 t0
    la optx_k t1
"));
$t =~ s/^(      optc:\n        comment\n(?:          .*\n)*?          40 cc_li_pos k cc_x held \(k 1 2 4 8, x86_64, riscv64, aarch64: optidxn\.pl\).*\n)/$1          40..46 on arm too: cc_addsl, cc_lddx_X, cc_addxd, cc_ptrd1 as on aarch64 (optia.pl)\n/m or die "optia: optc's comment\n";

# ---- optxf: arm's ranges (cc_lddx_X -255..255, cc_addxd 0..255)
edit(\$t, 'optxf', asm(8, "
    li 2 t1
    bne rel:XF0 t1 t0
"), asm(8, "
    li 1 t1
    beq rel:XF5 t1 t0
    li 2 t1
    bne rel:XF0 t1 t0
"), asm(8, "
    XF0:
    li 0 a0
    ret
"), asm(8, "
    XF0:
    li 0 a0
    ret
    XF5:
    bnez XF6 a1
    li -255 t1
    blt rel:XF0 t1 a0
    li 255 t1
    blt rel:XF0 a0 t1
    j XF1
    XF6:
    srli 8 a0 t1
    bnez XF0 t1
    j XF1
"));
$t =~ s/^(      optxf:\n        comment\n          .*? aarch64 -256\.\.255 and 0\.\.4095)( \(optidxn\.pl\))$/$1, arm -255..255 and 0..255$2/m or die "optia: optxf's comment\n";
save();

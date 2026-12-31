# jitflush.pl: all of the code compile time made is cleaned and dropped from the instruction cache before it runs
# (F-39's count, 2026-12-30). jit puts the code of a compile-time call at align8(out_end): first the functions it can
# call (run_placed), then the compile-time definition itself (place), whose address is jitcall's rs; then it restores
# out_end. aarch64's rv.jitcall cleaned 64 KiB from rs, it meant, but its `addi.lsl12 16` is add #0 (the form takes
# the value, 4096 * n), so it cleaned the 16 bytes at rs; arm's cacheflush took 64 KiB from rs. Both missed the
# functions before rs.
# - ttpc.ff: jit keeps its code's range in jit_rng (+0 its start, align8(out_end); +8 its end, out_end after the
#   passes); ctrun calls jitflush after fence.i, before jitcall.
# - jitflush (no operands), from jit_rng: riscv64 nothing (fence.i is the whole of it on one hart), aarch64 dc cvau
#   over the range, dsb ish, ic ivau over it, dsb ish, isb; arm cacheflush (0xf0002) of the range; x86_64 nothing.
# - rv.jitcall rs (ttpc2.ff and ttpc3.ff call it, frozen; its expansion is shared.ff's) cleans [out_end, rs + 65536) on
#   aarch64 and arm. In both frozen trees jitcall stands once, in ctrun: `call jit; mv a0 s5; la cts t0; ld CT_spl t0
#   t1; sd 16 t1 s6; fence.i; jitcall s5`, and their jit keeps out_end (sd 24 sp), places from align8(out_end) (s6) and
#   gives it back (ld 24 sp, sd out_end) before it returns: out_end is the start of the code there, at most 7 bytes
#   before it, and all of the code is in the range while the compile-time definition is under 64 KiB (the callees lie
#   before rs). x14 and x16 (aarch64; x15 is zero) and r0-r2, r7, r12 (arm) are no RV64 registers: the macro's own.
# Run on ttpc.ff, and with T=macros/<target>.ff.txt for riscv64, x86_64, aarch64 and arm, then make refresh copies.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
my ($tg) = $tf =~ m{macros/(\w+)\.ff\.txt$};
if (!$tg) {
    edit(\$t, 'jit', "          call\n            label_addr\n          mv\n            a0\n            s9\n" =>
        "          call\n            label_addr\n          mv\n            a0\n            s9\n" .
        asm(10, "la jit_rng t0\nsd 0 s6 t0\nla out_end t1\nld 0 t1 t1\nsd 8 t1 t0\n"));
    edit(\$t, 'ctrun', "          fence.i\n          jitcall\n            s5\n" => "          fence.i\n          jitflush\n          jitcall\n            s5\n");
    once(\$t, "  lzcur:\n    reserve\n      8\n", "  jit_rng:\n    reserve\n      16\n  lzcur:\n    reserve\n      8\n", 'jit_rng');
} elsif ($tg eq 'riscv64') {
    once(\$t, "  jitcall:\n    rs\n    jalr\n      0\n      rs\n      ra\n",
        "  jitcall:\n    rs\n    jalr\n      0\n      rs\n      ra\n  comment\n    jitflush: the code compile time made (jit_rng: its start and end) seen by the instruction fetch before jitcall: on riscv64 the fence.i before it is all of it (one hart).\n  jitflush:\n    align\n      1\n", 'jitflush');
} elsif ($tg eq 'x86_64') {
    once(\$t, "  rv.fence.i:\n    align\n      1\n", "  rv.fence.i:\n    align\n      1\n  comment\n    rv.jitflush: nothing, as rv.fence.i.\n  rv.jitflush:\n    align\n      1\n", 'rv.jitflush');
    once(\$t, "  rv.fence.i.h:\n    align\n      1\n", "  rv.fence.i.h:\n    align\n      1\n  rv.jitflush.h:\n    align\n      1\n", 'rv.jitflush.h');
} elsif ($tg eq 'aarch64') {
    my $op = sub { "    word\n      or\n        $_[0]\n        14\n        a0\n" . asm(4, "addi 16 x14 x14\ncmp x16 x14\nb.lo -12\n") };
    edit(\$t, 'rv.jitcall',
        "    addi\n      0\n      rs\n      x14\n    add.ext\n      x14\n      3\n      0\n      x15\n      x16\n    addi.lsl12\n      16\n      x16\n      x16\n" =>
        asm(4, "la out_end x14\nldr 0 x14 x14\nadd.ext rs 3 0 x15 x16\naddi.lsl12 65536 x16 x16\n"),
        "    dsb\n      11\n    addi\n      0\n      rs\n      x14\n" =>
        asm(4, "dsb 11\nla out_end x14\nldr 0 x14 x14\n"));
    once(\$t, "  rv.fence.i:\n    dsb\n      11\n    isb\n",
        "  rv.fence.i:\n    dsb\n      11\n    isb\n  comment\n    rv.jitflush: dc cvau over jit_rng's range (the code compile time made: its start, its end), dsb ish, ic ivau over it, dsb ish, isb; 16 bytes a step.\n  rv.jitflush:\n" .
        asm(4, "la jit_rng x14\nldr 8 x14 x16\nldr 0 x14 x14\n") . $op->('0xd50b7b20') . asm(4, "dsb 11\nla jit_rng x14\nldr 0 x14 x14\n") . $op->('0xd50b7520') . asm(4, "dsb 11\nisb\n"), 'rv.jitflush');
    once(\$t, "    rv.jitcall rs: clean 64 KiB from rs to",
        "    rv.jitcall rs: clean from out_end (where jit put the code, its callees first) to 64 KiB past rs to", 'rv.jitcall comment');
} elsif ($tg eq 'arm') {
    edit(\$t, 'rv.jitcall',
        "    ldr\n      rv.s\n        rs\n      r10\n      r0\n    movw\n      0\n      r1\n    movt\n      1\n      r1\n    add\n      r0\n      r1\n      r1\n" =>
        asm(4, "la out_end r0\nldr 0 r0 r0\n") . "    ldr\n      rv.s\n        rs\n      r10\n      r1\n    movw\n      0\n      r2\n    movt\n      1\n      r2\n    add\n      r2\n      r1\n      r1\n");
    once(\$t, "    rv.jitcall rs: cacheflush (0xf0002) of 64 KiB from rs, then blx:",
        "    rv.jitcall rs: cacheflush (0xf0002) from out_end (where jit put the code, its callees first) to 64 KiB past rs, then blx:", 'rv.jitcall comment');
    once(\$t, "  rv.fence.i:\n", "  comment\n    rv.jitflush: cacheflush (0xf0002) of jit_rng's range, the code compile time made.\n  rv.jitflush:\n" .
        asm(4, "la jit_rng r12\nldr 0 r12 r0\nldr 8 r12 r1\nmovi 0 0 r2\nmovw 2 r7\nmovt 15 r7\nsvc 0\n") . "  rv.fence.i:\n", 'rv.jitflush');
} else { die "jitflush: $tf: no target\n" }
save();

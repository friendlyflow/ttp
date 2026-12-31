# clfwalk.pl: clfind's walk for a name in the page's groups is pgroups, as
# the index it stands in for (fault 48, lane S5, 2026-12-31). find_label
# asks clfind for the program page twice: its own children (kind 0, the
# scopes' walk: lfind) and the definitions in its groups (kind 1, L7:
# pgroups, indexed by idx_wg). When the index can't answer, clfind walked
# (LP) with lfind for either kind: idx_state's state 2 when no slot is free
# within its probes (idxown.pl) and an indexed owner whose children are no
# longer those it was indexed with. For the page's groups, lfind looks at
# the page's own children, so a definition in a group was not found there.
# Now LP walks pgroups for kind 1.
#
# idx_state's probes are a value of ttpc.defs.ff, IDX_PROBES (256 as
# before); 0 indexes nothing, every owner is walked. Run on ttpc.ff and with
# T=ttpc.defs.ff. Test: cfwalk (a ttpc with IDX_PROBES 0 makes
# progs/cfwalk.ff, whose code calls a function of a group and whose library
# asm loads a global of a group, into the bytes stage2 makes; before, it
# stopped: unknown name). The fault as it was, kind 1 behind 256 taken
# slots, was never seen to change a program: no page was found where the old
# walk gives another result with 256 probes. C and Rust programs never
# reached kind 1's walk (0 times on S, M, L, rg and openssl; with 1 probe on
# S, M, L and rg too); ttpc's own build did with 1 probe (21668 times), each
# name one of another page that neither walk finds.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
if ($t =~ /^  BUF_SIZE:\n/m) {
  once(\$t, "  BUF_SIZE:\n    addi\n      268435456\n      zero\n      a0\n",
    "  BUF_SIZE:\n    addi\n      268435456\n      zero\n      a0\n  IDX_PROBES:\n    addi\n      256\n      zero\n      a0\n", 'IDX_PROBES');
} else {
  edit(\$t, 'clfind', asm(6, "LP:\nmv s6 a0\nli 0 a1\ncall lfind\nleave8\n"), asm(6, "LP:\nmv s6 a0\nli 0 a1\nbnez LPG s7\ncall lfind\nleave8\nLPG:\ncall pgroups\nleave8\n"));
  edit(\$t, 'idx_state', asm(6, "srli 3 a0 t0\nli32 1048575 t1\n"), asm(6, "li IDX_PROBES t1\nbeqz B0 t1\nsrli 3 a0 t0\nli32 1048575 t1\n"));
  edit(\$t, 'idx_state', asm(8, "addi 1 t5 t5\nli 256 t1\nbltu rel:B1 t1 t5\n"), asm(8, "addi 1 t5 t5\nli IDX_PROBES t1\nbltu rel:B1 t1 t5\n"));
  edit(\$t, 'idx_state', asm(6, "B9:\nmv t2 a1\nld 8 t2 a0\nret\n"), asm(6, "B9:\nmv t2 a1\nld 8 t2 a0\nret\nB0:\nla idx_full a1\nli 2 a0\nret\n"));
}
save();

# s5lf.pl: clfind keeps lfind's answers for the nodes it walks (lane S5, the user's choice of 2026-12-30), after
# flindex.pl, libfold.pl and clfwalk.pl: only lfind's walks (kind 0) are kept, the page's groups (kind 1) are walked by
# pgroups as before.
#
#   flindex.pl indexes a node of 32 names or more; a smaller one (a function's own scope) and one whose children are
#   not those it was indexed with clfind walks with lfind, is_fn, is_layer and streq on each child: on glibc's stdlib
#   (riscv64 stage2, -j1) 12.6M walks, 29 children each, 9% of the instructions; 114k (node, name) pairs, none of
#   which ever had another answer.
#
#   Now such a walk first asks lf_tab (2^17 slots of 64 bytes by the node and the name's FNV-1a hash, memory only;
#   a new answer takes the slot): +0 the node, +8 its children, +16 their count | the name's length << 8 | the
#   generation (lookcache + 104, a new one per page) << 16, +24 the name (24 bytes at most), +48 the answer. A slot
#   answers where the node, its children, their count, the generation and the name are those kept; else lfind walks
#   and its answer is kept. A name over 24 bytes, or a node outside the trees' room (nodes up to ptrs), is walked as
#   before. Every answer is lfind's, so every byte of the output is as before.
#
#   A hit writes nothing (never write on a hit): with -j the processes of the second pass read what the first pass
#   kept (fork's copy on write). Nothing is cleared at the start: the memory starts zero.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

once(\$t, "  idx_own2:\n", "  lf_tab:\n    reserve\n      8388608\n  idx_own2:\n", 'idx_own2');

edit(\$t, 'clfind', asm(6, "
LP:
mv s6 a0
li 0 a1
bnez LPG s7
call lfind
leave8
LPG:
call pgroups
leave8
") => asm(6, "
LP:
bnez LPG s7
li 24 t0
bltu rel:LQ s5 t0
la nodes t0
bltu rel:LQ t0 s6
la ptrs t0
bgeu rel:LQ t0 s6
mv s4 a0
mv s5 a1
call hashname
srli 3 s6 t0
xor t0 a0 a0
li32 131071 t1
and t1 a0 a0
slli 6 a0 a0
la lf_tab t1
add t1 a0 s9
ld 0 s9 t0
bne rel:LM t0 s6
ld 8 s9 t0
ld NODE_children s6 t1
bne rel:LM t0 t1
lbu NODE_children_len s6 t1
slli 8 s5 t2
or t2 t1 t1
la lookcache t2
ld 104 t2 t2
slli 16 t2 t2
or t2 t1 t1
ld 16 s9 t0
bne rel:LM t0 t1
mv s4 a0
mv s5 a1
addi 24 s9 a2
mv s5 a3
call streq
beqz LM a0
ld 48 s9 a0
leave8
LM:
mv s6 a0
li 0 a1
call lfind
sd 0 s6 s9
ld NODE_children s6 t0
sd 8 t0 s9
lbu NODE_children_len s6 t1
slli 8 s5 t2
or t2 t1 t1
la lookcache t2
ld 104 t2 t2
slli 16 t2 t2
or t2 t1 t1
sd 16 t1 s9
sd 48 a0 s9
li 0 t0
LC:
bgeu rel:LD s5 t0
add s4 t0 t1
lbu 0 t1 t1
add s9 t0 t2
sb 24 t1 t2
addi 1 t0 t0
j LC
LD:
leave8
LQ:
mv s6 a0
li 0 a1
call lfind
leave8
LPG:
mv s6 a0
li 0 a1
call pgroups
leave8
"));
save();

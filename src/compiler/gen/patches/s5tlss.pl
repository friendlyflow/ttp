# s5tlss.pl: tpred's walk skips the names a definition declares itself and the statics of other pages (lane S5, after s5tls.pl).
#
#   tpred looks up every name of the trees it walks as library C looks it up (libfind), so a local, a parameter or a
#   field was taken for a library definition of its name. On rg (riscv64 and x86_64) ruserok2_sa's local buffer became
#   inet_ntoa's static thread local buffer (the same page), a guess too many: tpchk found the guesses wrong and the first
#   pass ran again. Now, before a definition's tree is walked, the names it declares (a node NAME: below its own) go into
#   tp_loc (4096 slots: a stamp of the definition, the name's FNV-1a hash; a new stamp each definition, nothing cleared),
#   and the walk does not look up a name found there. A name found in another page (libgrp) than the walk's (lib_grp)
#   that is static is not taken either: a static is its own page's. Either can only make a guess too few (a block's
#   local over a global of its name, two names of one hash), which costs the second run as before: the output is byte
#   for byte the same either way.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
once(\$t, "  idx_own2:\n", "  tp_loc:\n    reserve\n      65536\n  tp_lst:\n    reserve\n      8\n  idx_own2:\n", 'idx_own2');
edit(\$t, 'tpred', asm(10, "call libgrp\nbeqz W5 a0\nmv s5 a0\ncall defkw\n") =>
  asm(10, "call libgrp\nbeqz W5 a0\nla lib_grp t0\nld 0 t0 t0\nbeq rel:WG a0 t0\nmv s5 a0\ncall TPS\nbnez W5 a0\n") .
  asm(8, "WG:\n    mv s5 a0\n    call defkw\n"),
  asm(10, "call libgrp\nla lib_grp t0\nsd 0 a0 t0\nli 1 s8\n") => asm(10, "call libgrp\nla lib_grp t0\nsd 0 a0 t0\nla tp_stk t0\nld 0 t0 a0\ncall LP\nli 1 s8\n"),
  asm(8, "W2:\n    mv s6 a0\n    call kwof\n") => asm(8, "W2:\n    mv s4 a0\n    mv s5 a1\n    call LH\n    call LQ\n    bnez W5 a0\n    mv s6 a0\n    call kwof\n"));
# TPS: a0 1 where the definition a0 is static (a child static), else 0. LP: the names the definition a0 declares into
# tp_loc under a new stamp. LH: a0 the FNV-1a hash (from 0, 32 bits) of a0 a1 bytes. LQ: a0 1 where the hash a0 is in
# tp_loc under the stamp, LI: puts it there
my ($from, $to) = find(\$t, 'tpred');
substr($t, $to, 0) = asm(8, '
TPS:
addi -32 sp sp
sd 0 ra sp
sd 8 s4 sp
sd 16 s5 sp
lbu NODE_children_len a0 s4
ld NODE_children a0 s5
TS1:
beqz TS2 s4
ld 0 s5 t2
ld NODE_content t2 a2
lbu NODE_content_len t2 a3
la TSS a0
li 6 a1
call streq
bnez TS3 a0
addi 8 s5 s5
addi -1 s4 s4
j TS1
TS2:
li 0 a0
TS3:
ld 0 sp ra
ld 8 sp s4
ld 16 sp s5
addi 32 sp sp
ret
TSS:
ascii static
align 8
LP:
addi -48 sp sp
sd 0 ra sp
sd 8 s4 sp
sd 16 s5 sp
sd 24 s6 sp
la tp_lst t0
ld 0 t0 t1
addi 1 t1 t1
sd 0 t1 t0
la tp_stk s4
li 0 s5
mv a0 s6
LP0:
lbu NODE_children_len s6 t0
ld NODE_children s6 t1
LP1:
beqz LP2 t0
addi -1 t0 t0
addi 1 s5 s5
li32 524288 t2
bgeu rel:LP9 t2 s5
slli 3 t0 t3
add t3 t1 t3
ld 0 t3 t3
slli 3 s5 t4
add t4 s4 t4
sd 0 t3 t4
j LP1
LP2:
beqz LP9 s5
slli 3 s5 t4
add t4 s4 t4
ld 0 t4 s6
addi -1 s5 s5
lbu NODE_content_len s6 a1
li 2 t0
bltu rel:LP0 t0 a1
ld NODE_content s6 a0
addi -1 a1 a1
add a1 a0 t1
lbu 0 t1 t1
li 58 t2
bne rel:LP0 t1 t2
call LH
call LI
j LP0
LP9:
ld 0 sp ra
ld 8 sp s4
ld 16 sp s5
ld 24 sp s6
addi 48 sp sp
ret
LH:
li 0 t0
li32 16777619 t2
LH1:
beqz LH2 a1
lbu 0 a0 t1
xor t1 t0 t0
mul t2 t0 t0
slli 32 t0 t0
srli 32 t0 t0
addi 1 a0 a0
addi -1 a1 a1
j LH1
LH2:
mv t0 a0
ret
LI:
li 1 t5
j LQ0
LQ:
li 0 t5
LQ0:
la tp_lst t0
ld 0 t0 t0
la tp_loc t1
li32 4095 t2
and t2 a0 t3
li32 4096 t4
LQ1:
beqz LQ8 t4
slli 4 t3 t6
add t6 t1 t6
ld 0 t6 a1
bne rel:LQ2 a1 t0
ld 8 t6 a1
beq rel:LQ7 a1 a0
addi 1 t3 t3
and t2 t3 t3
addi -1 t4 t4
j LQ1
LQ2:
beqz LQ8 t5
sd 0 t0 t6
sd 8 a0 t6
LQ8:
li 0 a0
ret
LQ7:
li 1 a0
ret
');
save();

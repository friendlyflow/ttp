# ldct.pl (F-45): a global's long double item of more than 8 bytes (x86_64's 80 bits, binary128 on riscv64 and
# aarch64) that only a run while compiling can work out (an expression, a cast of one: cast / long double / : 5)
# was the run's value as a word, the address of the long double in memory: x86_64's item held a host address
# (b8efc858 ...); the other targets stopped for a runtime function the run has not. It stops now, naming its place
# (gval's L12 for an item, LC for a cast); a literal, - and one, or a cast of a number has its bytes as before.
# Test: cldctfail (riscv64, x86_64, aarch64: the stop; arm's long double is a double).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'gval', asm(8, "
L12:
mv s5 a0
call gaddrin
bnez LGB a0
") => asm(8, "
L12:
mv s5 a0
call gaddrin
bnez LGB a0
li TY_LDOUBLE t0
beq rel:LLD t0 s7
li 112 t0
bne rel:LL9 t0 s7
") . asm(8, "
LLD:
mv s7 a0
call tsize
li 8 t0
bge rel:LL9 a0 t0
mv s5 a0
la msg_ldct a1
li 113 a2
j diewhere
LL9:
"));
edit(\$t, 'gval', asm(8, "
LC:
mv s4 a0
call pairv
") => asm(8, "
LC:
li TY_LDOUBLE t0
beq rel:LLC t0 s8
li 112 t0
bne rel:LC9 t0 s8
LLC:
mv s8 a0
call tsize
li 8 t0
bge rel:LC9 a0 t0
ld 0 s4 a0
la msg_ldct a1
li 113 a2
j diewhere
LC9:
mv s4 a0
call pairv
"));
once(\$t, "      msg_gfold:\n", "      msg_ldct:\n        ascii\n          ttpc: a long double of more than 8 bytes has no value worked out while compiling (a literal, or - and one, has):\\x20\n      msg_gfold:\n", 'msg_gfold');
save();

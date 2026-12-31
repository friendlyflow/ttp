# castsuf.pl (F-42): a global's item cast to double or long double whose value is a suffix word and a number (cast /
# double / LL / 5, as csema writes (double) 5LL) was taken for a long double literal, a text ending in L: the item was
# the integer's bits (5 as 05 00 ..: on arm for double and long double, on every target for long double). Now a suffix
# word (U L UL LL ULL) before a number is the number's: its value converted as a plain integer's is, exactly, when the
# number is not negative under U and, for a double (and arm's long double, a double), at most 2^53 in size; else the item takes the general path, as a cast of a :
# group does. Test: ccastsuf (4 targets: each cast's bytes against the value's).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'gval', asm(12, "
bnez LDC9 t3
li TY_DOUBLE t4
bne rel:LDL t4 s8
") => asm(12, "
bnez LDC9 t3
mv t2 a0
call prefixw
li 4 t0
bge rel:LDS t0 a0
addi 8 s4 t1
ld 0 t1 t2
") . asm(10, "
LDT1:
li TY_DOUBLE t4
bne rel:LDL t4 s8
"), asm(10, "
LDC9:
mv s8 a0
") => asm(10, "
LDS:
addi -16 sp sp
sd 0 a0 sp
addi 16 s4 t1
la gv_end t0
ld 0 t0 t0
bgeu rel:LDSX t0 t1
ld 0 t1 t2
lbu NODE_children_len t2 t3
bnez LDSX t3
ld NODE_content t2 a0
lbu NODE_content_len t2 a1
call parse_num
beqz LDSX a1
ld 0 sp t1
andi 1 t1 t1
bnez LDS2 t1
bltz LDSX a0
LDS2:
srai 63 a0 t0
xor t0 a0 t3
sub t0 t3 t3
li TY_DOUBLE t0
beq rel:LDS3 t0 s8
la targ_word t0
ld 0 t0 t0
li 4 t4
bne rel:LDS4 t4 t0
LDS3:
li 1 t0
slli 53 t0 t0
bltu rel:LDSX t3 t0
LDS4:
addi 16 sp sp
addi 8 s4 s4
addi 8 s4 t1
ld 0 t1 t2
j LDT1
LDSX:
addi 16 sp sp
LDC9:
mv s8 a0
"));
save();

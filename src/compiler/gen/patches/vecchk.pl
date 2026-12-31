# vecchk.pl: a vector value in a place of a scalar type is an error, as a
# struct's is (aggcopy.pl, the master's fault 38), F-37: under a
# declaration a : is a list of items, and a vector value as an item of a
# scalar type gave its address (a vector is a value in memory) to the
# lane: u: / vector / i64 / 2 / : / gv was { &gv, 0 }, silently, where
# csema wrote an expression's group as a vector's value (an inlined
# always_inline call's temporary, -v, ~v). aggchk now stops on a vector
# value too where the place is not that vector type:
#   ttpc: a vector of another type is no copy, nor an item of a scalar type: u: vector, the value vector
# A lane's scalar value stays an item; a vector of the place's own type
# stays a copy. And an operator of one vector (- ~ + !: GNU C's -v, ~v,
# which csema writes) has no code of its own: unary took the vector's
# address for a scalar's value; it stops now,
#   ttpc: an operator of one vector is not done (- ~ + !) Test: progs/cvecitem (4 targets), the ctime error
# cvecitemfail1 .. cvecitemfail3.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'aggchk',
    asm(8, "
A2:
    call getty
    mv a0 s7
    call isstruct
    beqz A9 a0
    beq rel:A9 s4 s7
    la msg_aggcopy a1
") => asm(8, "
A2:
    call getty
    mv a0 s7
    call isstruct
    la msg_aggcopy s8
    bnez A3 a0
    mv s7 a0
    call isvector
    beqz A9 a0
    la msg_aggvec s8
A3:
    beq rel:A9 s4 s7
    mv s8 a1
"));
edit(\$t, 'wtyname',
    asm(8, "
W1:
    la msg_aggarr a1
    li 5 a2
") => asm(8, "
W1:
    mv s4 a0
    call isvector
    beqz W2 a0
    la msg_aggvecw a1
    li 6 a2
    j W8
W2:
    la msg_aggarr a1
    li 5 a2
W8:
"));
once(\$t, "      msg_aggarr:\n", "      msg_aggvec:\n        ascii\n          ttpc: a vector of another type is no copy, nor an item of a scalar type:\\x20\n      msg_aggvecw:\n        ascii\n          vector\n      msg_aggarr:\n", 'msg_aggarr');
edit(\$t, 'unary',
    "        L1:\n          call\n            next\n          call\n            unary\n" =>
    "        L1:\n          call\n            next\n          call\n            unary\n" . asm(10, "
    call getty
    call isvector
    beqz LVU a0
    la msg_vecun a1
    li 54 a2
    j die
") . asm(8, "
LVU:
"));
once(\$t, "      msg_aggarr:\n", "      msg_vecun:\n        ascii\n          ttpc: an operator of one vector is not done (- ~ + !)\\x0a\n      msg_aggarr:\n", 'msg_aggarr 2');
# And a cast between a scalar and a vector type (C's bit cast, gcc's emmintrin.h (__m64) 0LL in _mm_loadl_epi64,
# (__m64) ((__v2di) b)[0] in _mm_storel_epi64): the number became the vector's address (a crash), or a vector's
# address the number; it stops now, in convert and in unary's cast (prefix) alike,
#   ttpc: a cast between a scalar and a vector is not done (its bits: (__m64) 0LL)
sub vcast { my ($ty, $l) = @_; asm(10, "
    call getty
    call isvector
    mv a0 t6
    addi -16 sp sp
    sd 0 t6 sp
    mv $ty a0
    call isvector
    ld 0 sp t6
    addi 16 sp sp
    beq rel:$l a0 t6
    la msg_veccast a1
    li 79 a2
    j die
") . asm(8, "
$l:
") }
edit(\$t, 'convert',
    "        L2:\n          beqz\n            L2V\n            s5\n" =>
    "        L2:\n          beqz\n            L2V\n            s5\n" . vcast('s5', 'LCV'));
edit(\$t, 'unary',
    "        UV:\n          beqz\n            UVV\n            s6\n" =>
    "        UV:\n          beqz\n            UVV\n            s6\n" . vcast('s6', 'UCV'));
once(\$t, "      msg_aggarr:\n", "      msg_veccast:\n        ascii\n          ttpc: a cast between a scalar and a vector is not done (its bits: (__m64) 0LL)\\x0a\n      msg_aggarr:\n", 'msg_aggarr 3');
save();

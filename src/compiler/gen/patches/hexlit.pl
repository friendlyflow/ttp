# hexlit.pl: F-28, a hex number of 64 bits whose top bit is set
# (0x8000000000000000 to 0xffffffffffffffff) is an unsigned long, the
# first of int, unsigned int, long, unsigned long that holds it
# (language.ff.txt). numlit took a number whose 64 bits read the same as
# a sign-extended 32-bit value for an int first, a hex one too:
# 0xffffffff80000000 to 0xffffffffffffffff were ints (-2147483648 to -1),
# so u128 / 0xffffffffffffffff, cast u128 of it and u128 + 0xfffffffffffffffe
# sign-extended (all ones in the high half). Now numlit types a hex
# number with its top bit set unsigned long before the int test. Test:
# progs/chexlit64.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'cc/numlit', asm(8, "
    li TY_INT s6
    slli 32 s5 t0
") => asm(8, "
    li TY_U64 s6
    bgez L0 s5
    lbu NODE_content_len s4 t1
    li 2 t2
    blt rel:L0 t2 t1
    ld NODE_content s4 t1
    lbu 1 t1 t1
    li 120 t2
    beq rel:L8 t2 t1
L0:
    li TY_INT s6
    slli 32 s5 t0
"));
save();

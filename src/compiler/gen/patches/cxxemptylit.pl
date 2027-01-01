# cxxemptylit.pl: a struct's name alone as a value is its temporary, all zero (lane A-cxx, batch 4 item 8a, 2027-01-01).
# C++'s T () of a class without a constructor is value-initialized, C's (T) {}: csema writes the class's name with no
# items (del () (p) is : / del / . / operator() / p, gdb's tui), for a class without fields and for one with a base,
# whose place takes no items yet. complits stopped where no item followed the name ("cannot compile: del"); now the
# temporary has no items: litinit is left out, the bytes zeroed as any literal's.
# Tests: src/cxx tests/m1/tempcall (ff-check).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'complits', asm(8, "
call more
bnez C1 a0
mv s4 a0
call bad
C1:
") => asm(8, "
C1:
"), asm(8, "
bnez CX a0
mv s5 a0
mv s6 a1
call litinit
") => asm(8, "
bnez CX a0
call more
beqz CX a0
mv s5 a0
mv s6 a1
call litinit
"));
save();

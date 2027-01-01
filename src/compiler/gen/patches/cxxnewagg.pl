# cxxnewagg.pl: new of a class without a constructor, with items (lane A-cxx, batch 4,
# the user's (b) of 2027-01-01), after cxxnew.pl. csema writes new window { 7 }
# as new / window / 7 / 0: the items right after the type, as a compound
# literal's (window / 7 / 0), its fields in order, a missing one 0, nested
# records and arrays in the literal's own forms. ttpc knows by the class which
# form it is: a class with a constructor has its variant and arguments there
# (new / Buf int / 7), one without none, so its siblings from the type on are
# the literal. One value of the class itself (new box (g), new box { g }, new
# box (mk ()), the user's (a) of 2027-01-01 09:32) is new / box / g: a copy.
# ttpc tells the two by the type of the first value: where the run after the
# type is one item (item1) whose type (cxutry, compiled for its type only) is
# the class, the value is compiled (cxnexpr) and copied into the object
# (cxnstore: copytype); else the siblings from the type on (s7, the type run's
# first) are compiled as the compound literal (complits: litinit's items, a
# field's each) and copied so. cxnnew stopped on both (mform). new / window
# alone (no items) is as before: the object not set.
# Tests: src/cxx tests/m1/newagg, tests/m1/newcopy (ff-check).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'cxnnew', asm(10, "
mv s9 a0
call isstruct
bnez NNX a0
mv s5 a0
") => asm(10, "
mv s9 a0
call isstruct
bnez NNS a0
mv s5 a0
"), asm(8, "
NNX:
") => asm(8, "
NNS:
") . asm(10, "
mv s11 a0
mv s8 a1
call item1
bne rel:NNL s8 a0
mv s11 a0
mv s8 a1
call cxutry
bne rel:NNL s9 a0
mv s11 s7
") . asm(8, "
NNL:
") . asm(10, "
mv s5 a0
li 0 a1
call cxnld
call push
mv s7 a0
mv s8 a1
call cxnexpr
call popt0
mv s9 a0
call cxnstore
j NN8
") . asm(8, "
NNX:
"));
save();

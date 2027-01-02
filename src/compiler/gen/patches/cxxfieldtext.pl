# cxxfieldtext.pl: in a method a member named alone is no text (lane A-cxx,
# F-49, 2027-01-02). istext takes a leaf after char (or i8) for a text unless
# it is a number, a local, a label, a register, an enum constant or a library
# definition; a member a method names alone (cxxmeth.pl's bare names: a field
# of this's struct or of its bases, a method, a static member or static
# method, cxxstatic.pl's) was none of them, so a char cast of one stopped ttpc
# ("text needs char * pointer: v": struct S { int v; char g () const { return
# (char) v; } }, csema's cast / char / v). Now cxmbare (and cxsbare, first in
# it) has a fourth mode, a1 3, that only asks: 1 if the leaf names such a
# member, nothing compiled. istext asks it after the locals, as it asks vfind
# (so not for an item of a char array, text_item, where a leaf is its text
# whatever it names); textof asks it after the locals too, for a local's item
# under char / * pointer (u8, i8): a leaf that names a member is that member,
# as one that names a local is that local. stmt asks it before istext and
# takes such a leaf for a value, as before (it was text there, a value, not a
# call: a method's call without arguments, m, is this / m by leafval).
#
# A real text stays one: csema writes a text as cast / char / * pointer then
# the leaf, as a value (an argument: always text) or in a : in a local's item
# (s: / char / * pointer / : / cast / char / * pointer / v), so no leaf it
# writes for a text is a local's item or after a plain char cast. Outside a
# function (globals) cc_curfn is 0 and there is no local this, so cxmbare
# finds nothing there: C's output is byte for byte the same, and a program
# without methods (cxm_this 0) never asks. C++ has no closures in ff yet.
# Test: src/cxx tests/m1/fieldtext (ff-check on 4 targets).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# cxsbare: a1 3 stops where the member is found, before it is compiled (SBE frees the frame, 1)
edit(\$t, 'cxsbare', "1 of a node, 2 a place)" => "1 of a node, 2 a place, 3 nothing)");
edit(\$t, 'cxsbare', "        SBB:\n" . asm(10, "
    ld 0 s4 t0
    sd 0 t0 sp
") => "        SBB:\n" . asm(10, "
    li 3 t0
    beq rel:SBE t0 s5
    ld 0 s4 t0
    sd 0 t0 sp
"));
# cxmbare: cxsbare gets a1 as it is; a field or method found (XB2) with a1 3 is 1 before the frame is made
edit(\$t, 'cxmbare', "or a place (a1 2): 1; else 0" => "or a place (a1 2): 1; else 0; a1 3 asks only");
edit(\$t, 'cxmbare', "        XB2:\n" . asm(10, "
    addi -2032 sp sp
") => "        XB2:\n" . asm(10, "
    li 3 t0
    beq rel:XBR t0 s5
    addi -2032 sp sp
"));
edit(\$t, 'cxmbare', "        XB9:\n" . asm(10, "
    li 0 a0
    leave5
") => "        XB9:\n" . asm(10, "
    li 0 a0
    leave5
") . "        XBR:\n" . asm(10, "
    li 1 a0
    leave5
"));
# istext: a member is no text, after the locals
edit(\$t, 'istext', asm(8, "
    call vfind
    bnez L1 a0
") => asm(8, "
    call vfind
    bnez L1 a0
    mv s4 a0
    li 3 a1
    call cxmbare
    bnez L1 a0
"));
# textof: in a local's item under char / * pointer, a member is that member, as a local is
edit(\$t, 'textof', asm(8, "
    call vfind
    bnez L1 a0
") => asm(8, "
    call vfind
    bnez L1 a0
    mv s4 a0
    li 3 a1
    call cxmbare
    bnez L1 a0
"));
# stmt: a member alone is a value, as it was (istext called it text)
edit(\$t, 'stmt', asm(10, "
    mv s4 a0
    call istext
    bnez L8 a0
") => asm(10, "
    mv s4 a0
    li 3 a1
    call cxmbare
    bnez L8 a0
    mv s4 a0
    call istext
    bnez L8 a0
"));
save();

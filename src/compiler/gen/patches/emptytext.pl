# emptytext.pl: an empty leaf in a char * pointer place of a global's or a
# local's list is the text "", as language.ff says (an empty node is an
# empty part, "where a leaf is text (after cast / char / * pointer) it is
# the text "" still"). gempty asked istext of the empty leaf, which takes
# it for the number 0 (parse_num reads "" as 0), so g: char * pointer \e
# was a null pointer (the master's, 2026-12-03, found with fault 48). Now
# gempty takes the place's type alone: a pointer to char or signed char
# takes text (0), any other place an empty part (1, a zero); gval gives
# that leaf its text (L1, an empty one: its 0 byte), and linit makes it
# with textof, as decl does for a local of one item (which had it right),
# then stores it as an expression's value (LQ9; before, the leaf was the
# number 0, and since gempty's change linit went on with no node).
# Test: progs/cemptytext.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'cc/gempty', asm(8, "
    mv s5 a0
    call istext
    seqz a0 a0
    leave2
") => asm(8, "
    mv s4 a0
    call tbase
    li TY_CHAR t0
    beq rel:L0 t0 a0
    li TY_SCHAR t0
    beq rel:L0 t0 a0
    li 1 a0
    leave2
L0:
    li 0 a0
    leave2
"));
edit(\$t, 'cc/gval', asm(10, "
    call gempty
    beqz LZN a0
") => asm(10, "
    call gempty
    beqz L1 a0
"));
# linit: such a leaf is the place's text, as decl's textof makes it (decl's
# own place, a local of one item, had it already); it was the number 0
edit(\$t, 'cc/linit', asm(10, "
LLE:
    call peek
    mv a0 a1
    mv s7 a0
    call gempty
    beqz LZ1 a0
    call next
    j L5
") => asm(10, "
LLE:
    call peek
    mv a0 a1
    mv s7 a0
    call gempty
    bnez LLZ a0
    call peek
    mv a0 a1
    la tdecl t0
    li 1 t1
    sd 0 t1 t0
    mv s7 a0
    call textof
    la tdecl t0
    sd 0 zero t0
    beqz LLB a0
    call next
    j LQ9
LLZ:
    call next
    j L5
LLB:
    call peek
    call bad
"));
save();

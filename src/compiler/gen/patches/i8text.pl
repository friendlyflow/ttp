# i8text.pl: F-25, the user's choice: a leaf after a cast to i8 / * pointer,
# as after char / * pointer and u8 / * pointer, is text (shared.ff.txt's
# cast), and so is a leaf item of a declaration of that type (a local's
# leaf that names a local still is the local: language.ff.txt). textof and
# gval took char (u8 is char's code, 0x11) and C's signed char (TY_SCHAR)
# as text bases, not i8 (code 1, cc_tycodes): (cast / i8 / * pointer), then
# q, read the variable q. Test: ci8text.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'cc/textof', asm(8, "
    li TY_SCHAR t0
    bne rel:L1 t0 a0
L20:
") => asm(8, "
    li TY_SCHAR t0
    beq rel:L20 t0 a0
    li 1 t0
    bne rel:L1 t0 a0
L20:
"));
edit(\$t, 'cc/gval', asm(12, "
    li TY_SCHAR t0
    beq rel:L1 t0 a0
") . "        LV:\n" => asm(12, "
    li TY_SCHAR t0
    beq rel:L1 t0 a0
    li 1 t0
    beq rel:L1 t0 a0
") . "        LV:\n");
save();

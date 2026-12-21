# ifuncbare.pl: F-19, an ifunc's bare name is a call. A name with no
# children is a call of its function when it names one (kind 1), as C's
# f () is, and leafval made that call for kind 1 only: an ifunc (kind 5)
# went to gaddr, so its bare name was the address of its slot, a value,
# and no call was made (a C call of an ifunc with no arguments, gcc's
# f () of elf's ifuncmain9: "invalid magic value", the slot's address
# where the chosen function's result belonged; a silent wrong value).
# leafval now calls for kind 5 too (kind & ~4 is 1; kind 4, compile time,
# went to ctval before), and cc/call calls an ifunc through its slot as
# for a call with arguments. An ifunc's & address is addr's, as before.
# Test: progs/cifuncbare.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'cc/leafval', asm(8, "L4:\nli 1 t0\nbne rel:L11 t0 a0") =>
    asm(8, "L4:\nandi -5 a0 t1\nli 1 t0\nbne rel:L11 t0 t1"));
save();

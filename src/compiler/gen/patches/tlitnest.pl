# tlitnest.pl: F-14, an array compound literal among a struct literal's
# items (nss's tst-putgrent: check ((struct group) { .gr_name = "g",
# .gr_mem = (char *[]) { "m", NULL } })) has its temporary reserved. tlit,
# treserve's scan of a literal and its items as siblings, counted a
# nested literal's items but not its own room (a2 0: a nested struct's
# bytes are its parent's), while an array's value is its address, a
# temporary of its own (complita): the temporaries outgrew treserve's room
# and tmpguard stopped the compile ("... outgrew the room treserve kept
# for them: main"). A nested literal of array now keeps its room (a2 1).
# Test: progs/clitnest.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'cc/tlit', asm(10, "
    mv s4 a0
    mv s5 a1
    li 0 a2
    call tlit
"), asm(10, "
    ld 0 s4 a0
    call kwof
    li KW_array t0
    li 0 a2
    bne rel:T6 t0 a0
    li 1 a2
") . "        T6:\n" . asm(10, "
    mv s4 a0
    mv s5 a1
    call tlit
"));
save();

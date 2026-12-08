# tskiplib.pl: a declaration's type run in a library's C is skipped when
# the function's temporaries are counted, as in the program's (found with
# tests4's tst-stack1, tst-minstack-*, tst-cond16/17: threads of a minimal
# stack overflowed). treserve's tsum and tscan skip a definition's type run
# (tfrom: tlskip, tskip), but tskip knew a type name only by find_label, the
# program's labels: a library's struct name (glibc's pthread, malloc_state)
# was no type there, so tscan went on to read pd: pthread * pointer arg as
# items, the struct name with items after it a compound literal (litk,
# which looks a library's types up with libtype), and reserved a temporary
# of the struct's size for every pointer to it declared: glibc's
# start_thread had 5040 bytes of frame (gcc's 272), _int_malloc 12768,
# __pthread_create_2_1 7520. Now tskip takes a library's type name too
# (libtype), and those are 208, 176 and 288. Test: progs/cptrdecl with
# progs/cptrdecldefs (4 targets, -O).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'cc/tskip',
    "        call\n          find_label\n        beqz\n          Z8\n          a0\n        call\n          isdef\n        beqz\n          Z8\n          a0\n        j\n          Z2\n" =>
    "        call\n          find_label\n        beqz\n          ZL\n          a0\n        call\n          isdef\n        beqz\n          Z8\n          a0\n        j\n          Z2\n" . asm(8, "
ZL:
    ld 0 s4 a0
    call libtype
    beqz Z8 a0
    j Z2
"));
save();

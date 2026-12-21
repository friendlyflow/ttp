# libwide.pl: F-24 (found by S5): wgate found a name's declaration only by
# find_label, which looks through the scopes of the tree being compiled.
# A library's globals and functions are found through libsym (cfind), not
# the scopes, so wname and wgate's call of a function with arguments found
# no declaration for them: a function, of a library tree or of the program,
# whose double (arm) or long double value is reached only through a
# library's global (`cost * pointer += cost * pointer` with `cost: double *
# pointer`), or only through calls of a library function returning one
# (half (42) * half (4)), was not wide and got no temporaries: "ttpc: a
# value of a type in memory ... in a function that does not name the type".
# The same code with the program's own global compiled. Now both look a
# name up by wfind: find_label, else libsym quietly (tscan_quiet: nothing
# reached, no stop), as cfind does and as tscan already looked its globals
# up. Test: cwidelib (progs/cwidelibdefs.ff a library, 4 targets).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'cc/wname', "          1 where the name of the node a0 is a label (find_label) whose" =>
  "          1 where the name of the node a0 is a label (wfind) whose", asm(8, "
    enter1
    mv a0 s4
    ld NODE_content a0 t0
    lbu NODE_content_len a0 a1
    mv t0 a0
    call find_label
") => asm(8, "
    enter1
    mv a0 s4
    call wfind
"));
edit(\$t, 'cc/wgate', asm(8, "
LN:
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    call find_label
") => asm(8, "
LN:
    mv s4 a0
    call wfind
"));
once(\$t, "      wgate:\n", "      wfind:
        comment
          the declaration the name of the node a0 names, as cfind finds it but quietly: find_label (the scopes of the tree being compiled),
          else libsym (a name of a library tree: a function of a library finds its globals and functions only so; tscan_quiet: nothing reached, no stop); 0 if none
" . asm(8, "
    enter3
    mv a0 s4
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    call find_label
    bnez WF9 a0
    la tscan_quiet t0
    ld 0 t0 s5
    li 1 t1
    sd 0 t1 t0
    mv s4 a0
    call libsym
    la tscan_quiet t0
    sd 0 s5 t0
WF9:
    leave3
") . "      wgate:\n", 'wfind');
save();

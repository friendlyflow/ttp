# weakfn.pl: a weak function's declaration on the program page is placed as
# nothing (found with SIMD step 1: gzip's fortify wrapper of open calls
# __open_too_many_args, which csema declares on the program's page in its
# group "weak": weak / function / void; ttpc stopped with "wrong number of
# arguments: weak"). run_placed places every item of the program page;
# cc took weak / function / type for no C (kind 0), so place ran its
# children as asm, the shared page's word weak called with none. A weak
# function's declaration is no definition (language.ff: called through 0,
# its address 0 unless something defines it), on a library's page too,
# where it is only ever reached, never placed. Now cc takes one as done
# (weakfnq, an entry of cc's: layer 1 is full).
# Test: progs/cweakfn (4 targets, -O).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'cc',
    "    L21:\n    enter2\n    mv\n      a0\n      s4\n" =>
    "    L21:\n    enter2\n    mv\n      a0\n      s4\n" . asm(4, "
    call weakfnq
    bnez WFX a0
    mv s4 a0
"));
{
    my ($from, $to) = find(\$t, 'cc');
    substr($t, $to, 0) = "    WFX:\n      li\n        1\n        a0\n      leave2\n" . fn('weakfnq', "
    # 1 if the definition a0 is a weak function's declaration (weak /
    # function / type), else 0
    enter1
    mv a0 s4
    li 0 a0
    lbu NODE_children_len s4 t0
    li 2 t1
    blt rel:WF9 t1 t0
    ld NODE_children s4 t0
    ld 0 t0 a0
    call kwof
    li KW_weak t1
    bne rel:WF8 t1 a0
    ld NODE_children s4 t0
    ld 8 t0 a0
    call kwof
    li KW_function t1
    bne rel:WF8 t1 a0
    li 1 a0
    leave1
WF8:
    li 0 a0
WF9:
    leave1
", 4);
}
save();

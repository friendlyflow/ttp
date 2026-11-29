# labellocal.pl: a name: in a function whose first child is a leaf naming a
# local is a label holding a statement, not a declaration of that type (the
# master's fault 39, x86_64's tst-makecontext-align through glibc's
# __strcspn_sse42): with a local aligned and a struct aligned on the page,
# again: / aligned / = / 4 was taken as the declaration again of type
# aligned (cannot compile: =), though a local hides a struct type of its
# name and the statement's leading value is the local (rule A, position
# decides), as it is at a function's top, in an if body or after return.
# decl now asks lochide first: the first child a leaf that vfind finds is
# the label's statement. Test: progs/clabellocal (4 targets).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'cc/decl',
    "        call\n          open\n        mv\n          a0\n          s5\n        mv\n          a1\n          s6\n" =>
    "        call\n          open\n        mv\n          a0\n          s5\n        mv\n          a1\n          s6\n" . asm(8, "
    call lochide
    bnez L1 a0
"));
{
    my ($from, $to) = find(\$t, 'cc/stmts');
    substr($t, $to, 0) = fn('lochide', "
    # the local the first child of the node open now names, a leaf (else 0)
    enter1
    call peek
    beqz H9 a0
    lbu NODE_children_len a0 t0
    bnez H8 t0
    ld NODE_content a0 t1
    lbu NODE_content_len a0 a1
    mv t1 a0
    call vfind
    j H9
H8:
    li 0 a0
H9:
    leave1
", 6);
}
save();

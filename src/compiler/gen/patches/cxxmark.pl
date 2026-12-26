# cxxmark.pl: the members C++ makes, = default and = delete as the user
# chose them (lane A-cxx, Q8's 2a and 3, 2026-12-14), after cxxvtsz.pl.
# csema writes a member C++ makes (the constructor without parameters, the
# copy and move constructors and assignments, the destructor) as the class
# would have it, member by member, and marks it implicit, first under its
# name; a member = default the same, marked default; a member = delete
# marked delete, with its type run and parameters and no body:
#
#   Pair:
#     struct
#     a:
#       Buf
#     ~Pair:
#       implicit
#       a
#         ~Buf
#         .
#   Once:
#     struct
#     ...
#     Once const Once & reference:
#       delete
#       p1:
#         Once
#         & reference
#
# implicit and default change no code: cxmfix drops the mark first
# (cxmimpl), before explicit (cxmexpl). The method node's children start
# one later; the children themselves are not touched (a subtree may be
# shared). A member marked delete takes no call (csema stops at one, as
# g++), so it makes no code either: cxmsplit leaves it out of the struct,
# neither a field nor a method (cxmdelm), and cxmcount, which counts the
# methods cxmpage makes room for on the page, does not count it. A trivial
# member = default csema never writes (the user's answer of 2026-12-14):
# the class copies and is destroyed as C has it.
# Tests: progs/cimpl (ctest), src/cxx tests/m1/implicit (ff-check).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
once(\$t, "\n    cxe_s:\n", "\n    cxi_s:\n      ascii\n        implicit\n    cxd_s:\n      ascii\n        default\n    cxl_s:\n      ascii\n        delete\n    cxe_s:\n", 'cxe_s');
my $p = cfn('cxmimpl', "the method a0 of a struct: an implicit or default first under its name (C++'s marks, Q8) dropped: its children start one later", "
    enter1
    mv a0 s4
    lbu NODE_children_len s4 t0
    beqz IM9 t0
    ld NODE_children s4 t1
    ld 0 t1 a0
    lbu NODE_children_len a0 t2
    bnez IM9 t2
    la cxi_s a1
    li 8 a2
    call cxmword
    bnez IM5 a0
    ld NODE_children s4 t1
    ld 0 t1 a0
    la cxd_s a1
    li 7 a2
    call cxmword
    beqz IM9 a0
IM5:
    lbu NODE_children_len s4 t0
    addi -1 t0 t0
    sb NODE_children_len t0 s4
    ld NODE_children s4 t1
    addi 8 t1 t1
    sd NODE_children t1 s4
IM9:
    leave1
", 4)
. cfn('cxmdelm', "1 if the struct's child a0 is a member = delete (C++'s mark delete first under its name, Q8), else 0", "
    enter1
    mv a0 s4
    lbu NODE_children_len s4 t0
    beqz DL9 t0
    ld NODE_children s4 t1
    ld 0 t1 a0
    lbu NODE_children_len a0 t2
    bnez DL9 t2
    la cxl_s a1
    li 6 a2
    call cxmword
    leave1
DL9:
    li 0 a0
    leave1
", 4);
{
    my ($f, $e) = find(\$t, 'cxmfix');
    substr($t, $f, 0) = $p;
}
edit(\$t, 'cxmfix', "      mv\n        s5\n        a0\n      call\n        cxmexpl\n" => asm(6, "
    mv s5 a0
    call cxmimpl
    mv s5 a0
    call cxmexpl
"));
# (cxmpage counts the methods it makes room for: a member marked delete is none)
edit(\$t, 'cxmcount', "        ld\n          0\n          t0\n          a0\n        mv\n          s4\n          a1\n        call\n          cxmismeth\n        add\n          a0\n          s7\n          s7\n" => asm(8, "
    ld 0 t0 s8
    mv s8 a0
    call cxmdelm
    bnez CCD a0
    mv s8 a0
    mv s4 a1
    call cxmismeth
    add a0 s7 s7
CCD:
"));
edit(\$t, 'cxmsplit', "        mv\n          s11\n          a0\n        mv\n          s4\n          a1\n        call\n          cxmismeth\n" => asm(8, "
    mv s11 a0
    call cxmdelm
    bnez SP3 a0
    mv s11 a0
    mv s4 a1
    call cxmismeth
"));
save();

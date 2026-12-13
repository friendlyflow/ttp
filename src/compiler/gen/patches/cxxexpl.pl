# cxxexpl.pl: C++'s explicit as the user chose it (lane A-cxx, Q7's 3a,
# 2026-12-13), after cxxdeclv.pl. csema keeps a constructor's or a
# conversion operator's explicit as a mark in the tree, first under its
# name (before const), as the C++ source has it:
#
#   Fd:
#     struct
#     fd:
#       int
#     Fd const char * pointer:
#       explicit
#       path:
#         char
#         * pointer
#       ...
#     operator int:
#       explicit
#       const
#       int
#       return
#         fd
#
# explicit says which conversions C++ makes without their being written;
# csema has written every conversion out (a converting constructor as its
# call or class value, a conversion operator as a method call
# a / operator bool / .), so the mark changes no code: cxmfix drops it
# first (cxmexpl), before a constructor's void goes first and a method's
# const is dropped. The method node's children start one later; the
# children themselves are not touched (a subtree may be shared).
# Tests: progs/cconv (ctest), src/cxx tests/m1/conversions (ff-check).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
once(\$t, "\n    cxm_s:\n", "\n    cxe_s:\n      ascii\n        explicit\n    cxm_s:\n", 'cxm_s');
my $p = cfn('cxmexpl', "the method a0 of a struct: an explicit first under its name (C++'s mark, Q7) dropped: its children start one later", "
    enter1
    mv a0 s4
    lbu NODE_children_len s4 t0
    beqz EX9 t0
    ld NODE_children s4 t1
    ld 0 t1 a0
    lbu NODE_children_len a0 t2
    bnez EX9 t2
    la cxe_s a1
    li 8 a2
    call cxmword
    beqz EX9 a0
    lbu NODE_children_len s4 t0
    addi -1 t0 t0
    sb NODE_children_len t0 s4
    ld NODE_children s4 t1
    addi 8 t1 t1
    sd NODE_children t1 s4
EX9:
    leave1
", 4);
{
    my ($f, $e) = find(\$t, 'cxmfix');
    substr($t, $f, 0) = $p;
}
edit(\$t, 'cxmfix', "      enter8\n      mv\n        a0\n        s4\n      mv\n        a1\n        s5\n" => asm(6, "
    enter8
    mv a0 s4
    mv a1 s5
    mv s5 a0
    call cxmexpl
"));
save();

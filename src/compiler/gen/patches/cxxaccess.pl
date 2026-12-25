# cxxaccess.pl: C++'s access and friends as the user chose them (lane
# A-cxx, Q15's (b), 2026-12-18), after cxxenum.pl. csema writes a class as
# a struct; a member that is not public has the mark private or protected
# first under its name, before static, explicit, const (a public one has
# none), and a node friend, last in the struct, names the class's friends
# that the page has:
#
#   Counter:
#     struct
#     n:
#       private
#       int
#     made:
#       private
#       static
#       int
#       0
#     Counter:
#       private
#       v:
#         int
#       ...
#     step:
#       protected
#       const
#       int
#       return
#         2
#     friend
#       peek
#       Audit
#
# csema checks every use of a member as g++ does (a member that is not
# public is named only in its class's members and friends), so the marks
# and the friend node change no code: at P1, before cxmmeth tells a
# struct's fields from its methods (cxmcount, which cxmpage calls first on
# each struct of the page), cxacc drops a leaf private or protected first
# under a member that has more after it (the member's children start one
# later; the children themselves are not touched) and leaves the node
# friend (no colon, with children) out of the struct's children. The struct
# is then laid out, and its methods and static members moved, as before.
# C writes no node friend in a struct, and a leaf private or protected
# first under a field with more after it only for a C struct, union or enum
# named private or protected (a field private / * pointer, or a bitfield of
# it): glibc and the C programs here name none so (a field or a local named
# private is private: or a leaf elsewhere, untouched), so C's output is byte
# for byte the same.
# Tests: progs/caccess (ctest), src/cxx tests/m1/access and friends
# (ff-check), tests/stop/acc*.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
# the words: private (0, 7 bytes), protected (7, 9), friend (16, 6)
once(\$t, "\n    cxe_s:\n", "\n    cxa_s:\n      ascii\n        privateprotectedfriend\n    cxe_s:\n", 'cxe_s');
once(\$t, "reinterpret cast\\x00static\\x00\\x00\n", "reinterpret cast\\x00static\\x00private\\x00protected\\x00friend\\x00\\x00\n", 'cc_cxxwords');
my $p = cfn('cxacc', "the struct a0 (C++'s access, Q15): a private or protected first under a member with more after it dropped (its children start one later), a node friend left out of its children", "
    enter8
    mv a0 s4
    lbu NODE_children_len s4 s5
    ld NODE_children s4 s6
    li 1 s7
    li 1 s8
AC1:
    bgeu rel:AC8 s5 s7
    slli 3 s7 t0
    add t0 s6 t0
    ld 0 t0 s9
    lbu NODE_children_len s9 t1
    beqz AC4 t1
    mv s9 a0
    la cxa_s a1
    addi 16 a1 a1
    li 6 a2
    call cxmword
    bnez AC5 a0
    lbu NODE_children_len s9 t1
    li 2 t2
    bltu rel:AC4 t2 t1
    ld NODE_children s9 t1
    ld 0 t1 s10
    lbu NODE_children_len s10 t2
    bnez AC4 t2
    mv s10 a0
    la cxa_s a1
    li 7 a2
    call cxmword
    bnez AC3 a0
    mv s10 a0
    la cxa_s a1
    addi 7 a1 a1
    li 9 a2
    call cxmword
    beqz AC4 a0
AC3:
    lbu NODE_children_len s9 t0
    addi -1 t0 t0
    sb NODE_children_len t0 s9
    ld NODE_children s9 t1
    addi 8 t1 t1
    sd NODE_children t1 s9
AC4:
    slli 3 s8 t0
    add t0 s6 t0
    sd 0 s9 t0
    addi 1 s8 s8
AC5:
    addi 1 s7 s7
    j AC1
AC8:
    sb NODE_children_len s8 s4
    leave8
", 4);
{
    my ($f, $e) = find(\$t, 'cxmcount');
    substr($t, $f, 0) = $p;
}
edit(\$t, 'cxmcount', "      call\n        cxmisst\n      beqz\n        CC9\n        a0\n" => "      call\n        cxmisst\n      beqz\n        CC9\n        a0\n" . asm(6, "
    mv s4 a0
    call cxacc
"));
save();

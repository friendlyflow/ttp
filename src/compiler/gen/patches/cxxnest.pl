# cxxnest.pl: C++'s nested types as the user chose them (lane A-cxx, Q16's
# "b 2", 2026-12-18), after cxxaccess.pl. csema writes a type a class
# declares (a class, struct, union, enum, scoped or not) under its class's
# struct among the members where C++ declares it, by its own name (one
# defined outside its class, struct List::Iter { ... }, there too); one that
# is not public has Q15's mark first; nested in nested one level deeper.
# Every use names it by its full name, List::Node (an unscoped enum's
# constant through its enum, List::Kind::big, as Q14's scoped ones):
#
#   List:                       a:
#     struct                      List::Node
#     Node:                       3
#       struct                  k:
#       v:                        List::Kind
#         int                     List::Kind::big
#       next:
#         List::Node
#         * pointer
#     Kind:
#       enum
#       small:
#       big:
#     Impl:
#       private
#       struct
#       pushes:
#         int
#     head:
#       private
#       List::Node
#       * pointer
#
# P1, first in cxmmeth (before its methods and static members move out):
# cxypage moves each nested type of a struct of the program page (and of
# its layers) to the page, right before its struct, its own nested types
# before it: a child of a struct (its first child the leaf struct, after a
# mark private or protected) whose name ends in a colon and whose first
# child is the leaf struct, union or enum, after one such mark (cxyis). It
# is renamed S::name: (List::Node:, List::Node::Part:), its mark dropped
# (cxyfix), and the struct keeps its other children. The page then has
# the structs and enums of form (a), each a struct or enum of the page as
# any: its methods and static members move out after it (List::Node::get),
# its enum's constants are found through it (List::Kind::big, enumscope).
# The new names and the page's new child array come from the trees' room
# (cxmbytes, cxmptrs); a page or layer of more than 255 children ("ttpc:
# more than 255 children on the page with the nested types of S"), or a
# name over 255 bytes, stops ttpc with a message. C writes no struct child
# whose first child is the leaf struct, union or enum (none in glibc's
# trees, the progs, the tools or ttpc), so C's output is byte for byte the
# same.
# Tests: progs/cnested, cnestfail1 and cnestfail2 (ctests), src/cxx tests/m1/nested, nestdeep and nestsize
# (ff-check), tests/stop/nest*.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}

# ---- the words (private 0, protected 7, struct 16, union 22, enum 27) and the messages ----
my @msgs = (['ypage', 'ttpc: more than 255 children on the page with the nested types of\x20'],
    ['ylong', 'ttpc: a nested type\'s name with its struct\'s is over 255 bytes:\x20']);
my (%off, %len);
my $o = 31;
my $data = "    cxy_s:\n      ascii\n        privateprotectedstructunionenum\n";
for my $m (@msgs) {
    (my $plain = $m->[1]) =~ s/\\x20/ /g;
    $off{$m->[0]} = $o; $len{$m->[0]} = length $plain; $o += length $plain;
    $data .= "      ascii\n        $m->[1]\n";
}
$data .= "    align\n      8\n";
# (the node's name without its colon)
sub msg { my ($m, $node) = @_; "la cxy_s a1\naddi $off{$m} a1 a1\nli $len{$m} a2\nld NODE_content $node a3\nlbu NODE_content_len $node a4\naddi -1 a4 a4\ncall die_name\n" }
sub w { my ($reg, $off, $len) = @_; "mv $reg a0\nli $off a1\nli $len a2\ncall cxyw\n" }

my $p = cfn('cxyw', "1 if the node a0's name is the word of cxy_s at a1 (a2 bytes), else 0", "
    la cxy_s t0
    add t0 a1 a1
    j cxmword
", 4)
. cfn('cxyis', "1 if the struct's child a0 is a nested type: named X:, its first child the leaf struct, union or enum (after a leaf private or protected), else 0", "
    enter2
    mv a0 s4
    lbu NODE_content_len s4 t0
    li 2 t1
    bltu rel:YI0 t1 t0
    ld NODE_content s4 t1
    add t0 t1 t1
    lbu -1 t1 t1
    li CH_colon t2
    bne rel:YI0 t2 t1
    lbu NODE_children_len s4 t0
    beqz YI0 t0
    ld NODE_children s4 t1
    ld 0 t1 s5
    lbu NODE_children_len s5 t2
    bnez YI0 t2
    li 2 t2
    bltu rel:YI1 t2 t0
" . w('s5', 0, 7) . "
    bnez YI2 a0
" . w('s5', 7, 9) . "
    beqz YI1 a0
YI2:
    ld NODE_children s4 t1
    ld 8 t1 s5
    lbu NODE_children_len s5 t2
    bnez YI0 t2
YI1:
" . w('s5', 16, 6) . "
    bnez YI3 a0
" . w('s5', 22, 5) . "
    bnez YI3 a0
" . w('s5', 27, 4) . "
    bnez YI3 a0
YI0:
    li 0 a0
    leave2
YI3:
    li 1 a0
    leave2
", 4)
. cfn('cxyst', "a0 a struct (its first child the leaf struct, after a leaf private or protected): the index of its first member, else 0", "
    enter2
    mv a0 s4
    li 0 s5
    lbu NODE_children_len s4 t0
    beqz YS0 t0
    ld NODE_children s4 t1
    ld 0 t1 a0
    lbu NODE_children_len a0 t2
    bnez YS0 t2
    li 0 a1
    li 7 a2
    call cxyw
    bnez YS1 a0
    ld NODE_children s4 t1
    ld 0 t1 a0
    li 7 a1
    li 9 a2
    call cxyw
    beqz YS2 a0
YS1:
    li 1 s5
    lbu NODE_children_len s4 t0
    li 2 t1
    bltu rel:YS0 t1 t0
YS2:
    ld NODE_children s4 t1
    slli 3 s5 t2
    add t2 t1 t1
    ld 0 t1 a0
    lbu NODE_children_len a0 t2
    bnez YS0 t2
    li 16 a1
    li 6 a2
    call cxyw
    beqz YS0 a0
    addi 1 s5 a0
    leave2
YS0:
    li 0 a0
    leave2
", 4)
. cfn('cxycount', "how many nested types the struct a0 holds, theirs too (0 if a0 is no struct)", "
    enter5
    mv a0 s4
    call cxyst
    beqz YC9 a0
    mv a0 s6
    lbu NODE_children_len s4 s5
    li 0 s7
YC1:
    bgeu rel:YC8 s5 s6
    ld NODE_children s4 t0
    slli 3 s6 t1
    add t1 t0 t0
    ld 0 t0 s8
    mv s8 a0
    call cxyis
    beqz YC2 a0
    addi 1 s7 s7
    mv s8 a0
    call cxycount
    add a0 s7 s7
YC2:
    addi 1 s6 s6
    j YC1
YC8:
    mv s7 a0
    leave5
YC9:
    li 0 a0
    leave5
", 4)
. cfn('cxyfix', "the nested type a1 of the struct a0: its mark dropped, named S::name: (S a0's name)", "
    enter8
    mv a0 s4
    mv a1 s5
    ld NODE_children s5 t0
    ld 0 t0 a0
    li 0 a1
    li 7 a2
    call cxyw
    bnez YF1 a0
    ld NODE_children s5 t0
    ld 0 t0 a0
    li 7 a1
    li 9 a2
    call cxyw
    beqz YF2 a0
YF1:
    ld NODE_children s5 t0
    addi 8 t0 t0
    sd NODE_children t0 s5
    lbu NODE_children_len s5 t0
    addi -1 t0 t0
    sb NODE_children_len t0 s5
YF2:
    lbu NODE_content_len s4 s6
    addi -1 s6 s6
    lbu NODE_content_len s5 s7
    add s6 s7 s8
    addi 2 s8 s8
    li 255 t0
    bltu rel:YFL s8 t0
    mv s8 a0
    call cxmbytes
    mv a0 s9
    ld NODE_content s4 a0
    mv s9 a1
    mv s6 a2
    call cxmcopy
    li 58 t0
    sb 0 t0 a1
    sb 1 t0 a1
    addi 2 a1 a1
    ld NODE_content s5 a0
    mv s7 a2
    call cxmcopy
    sd NODE_content s9 s5
    sb NODE_content_len s8 s5
    leave8
YFL:
" . msg('ylong', 's5'), 4)
. cfn('cxyout', "a0 a node, a1 room: a struct's nested types (each renamed, its own before it) put there, its other children kept; a0 past them", "
    enter8
    mv a0 s4
    mv a1 s5
    mv s4 a0
    call cxyst
    beqz YO9 a0
    mv a0 s6
    mv a0 s7
    lbu NODE_children_len s4 s8
YO1:
    bgeu rel:YO8 s8 s6
    ld NODE_children s4 t0
    slli 3 s6 t1
    add t1 t0 t0
    ld 0 t0 s9
    mv s9 a0
    call cxyis
    beqz YO2 a0
    mv s4 a0
    mv s9 a1
    call cxyfix
    mv s9 a0
    mv s5 a1
    call cxyout
    mv a0 s5
    sd 0 s9 s5
    addi 8 s5 s5
    j YO3
YO2:
    ld NODE_children s4 t0
    slli 3 s7 t1
    add t1 t0 t0
    sd 0 s9 t0
    addi 1 s7 s7
YO3:
    addi 1 s6 s6
    j YO1
YO8:
    sb NODE_children_len s7 s4
YO9:
    mv s5 a0
    leave8
", 4)
. cfn('cxypage', "a0 a page or a layer: its layers', then its structs' nested types out to it, each before its struct (S::name:); over 255 children stops, naming the last struct of nested types", "
    enter8
    mv a0 s4
    lbu NODE_children_len s4 s5
    ld NODE_children s4 s6
    li 0 s7
    li 0 s8
YP1:
    bgeu rel:YP3 s5 s7
    slli 3 s7 t0
    add t0 s6 t0
    ld 0 t0 s9
    mv s9 a0
    call is_layer
    beqz YP2 a0
    mv s9 a0
    call cxypage
    j YP4
YP2:
    mv s9 a0
    call cxycount
    beqz YP4 a0
    add a0 s8 s8
    mv s9 s11
YP4:
    addi 1 s7 s7
    j YP1
YP3:
    beqz YP9 s8
    add s5 s8 s10
    li 255 t0
    bltu rel:YPX s10 t0
    slli 3 s10 a0
    call cxmptrs
    mv a0 s11
    mv a0 s9
    li 0 s7
YP5:
    bgeu rel:YP6 s5 s7
    slli 3 s7 t0
    add t0 s6 t0
    ld 0 t0 a0
    mv s9 a1
    call cxyout
    mv a0 s9
    slli 3 s7 t0
    add t0 s6 t0
    ld 0 t0 t1
    sd 0 t1 s9
    addi 8 s9 s9
    addi 1 s7 s7
    j YP5
YP6:
    sd NODE_children s11 s4
    sb NODE_children_len s10 s4
YP9:
    leave8
YPX:
" . msg('ypage', 's11'), 4);
once(\$t, "\n    cxmword:\n", "\n$p    cxmword:\n", 'cxmmeth');
once(\$t, "\n    cxm_s:\n", "\n$data    cxm_s:\n", 'cxmmeth data');

# cxmmeth: the nested types out first
edit(\$t, 'cxmmeth',
    "    mv\n      a0\n      s4\n    call\n      cxmpage\n" =>
    "    mv\n      a0\n      s4\n" . asm(4, "
    call cxypage
    mv s4 a0
") . "    call\n      cxmpage\n");
save();

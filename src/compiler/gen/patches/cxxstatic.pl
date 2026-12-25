# cxxstatic.pl: C++'s static members as the user chose them (lane A-cxx, Q13's
# (b), 2026-12-17), after cxxdflt.pl. csema writes a class's static members
# under its struct, marked static (the first word under the name, as const);
# a static data member stands among the fields with its value (its
# definition outside the class moved in), a static method among the methods:
#
#   Pool:                       x:
#     struct                      int
#     count:                      Pool::left
#       static                  c:
#       int                       int
#       0                         * pointer
#     id:                         Pool::count
#       int                       & address
#     left:
#       static
#       int
#       return
#         4
#         -
#         count
#
# P1 (cxmmeth): a child of a struct whose first child is the leaf static is
# moved to the page as the methods are (cxmismeth counts it, cxmfix hands it
# to cxsfix), named S::name: (Pool::count:, Pool::left:), static dropped: a
# global of the page, or a function without this (no room in the object,
# nothing passed for it). cxs_tab notes each; a function is noted in cxm_tab
# too, as a method is (cxmtemp's room for a call's result, its class by its
# name).
#
# P2 (cc, cxsbare, first in cxmbare): inside a function P1 moved out of a
# struct S (a method, a constructor, a static method), a leaf or a node that
# names no local but S::name, a static member's, is compiled as S::name (the
# value, the call with its children, the place). Outside them csema writes
# the full name, an ordinary name of the page. C has no struct child static
# and no function P1 moved, so C's output is byte for byte the same.
# Tests: progs/cstatic (ctest), src/cxx tests/m1/statics and staticpool (ff-check).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}

# ---- the word, the messages, the tables -------------------------------------
my @msgs = (['slong', 'ttpc: a static member\'s name with its struct\'s is over 255 bytes:\x20'],
    ['stab', 'ttpc: more than 16384 static members or methods:\x20']);
my (%off, %len);
my $o = 6;
my $data = "    cxs_s:\n      ascii\n        static\n";
for my $m (@msgs) {
    (my $plain = $m->[1]) =~ s/\\x20/ /g;
    $off{$m->[0]} = $o; $len{$m->[0]} = length $plain; $o += length $plain;
    $data .= "      ascii\n        $m->[1]\n";
}
$data .= "    align\n      8\n";
sub msg { my ($m, $node) = @_; "la cxs_s a1\naddi $off{$m} a1 a1\nli $len{$m} a2\nld NODE_content $node a3\nlbu NODE_content_len $node a4\ncall die_name\n" }
once(\$t, "\n  opt_on:\n", "\n  cxs_n:\n    reserve\n      8\n  cxs_tab:\n    reserve\n      131072\n  cxs_fn:\n    reserve\n      8\n  cxs_pl:\n    reserve\n      8\n  opt_on:\n", 'opt_on');
once(\$t, "delete array\\x00static cast\\x00const cast\\x00reinterpret cast\\x00\\x00\n", "delete array\\x00static cast\\x00const cast\\x00reinterpret cast\\x00static\\x00\\x00\n", 'cc_cxxwords');

# ---- P1 ---------------------------------------------------------------------------
my $p1 = cfn('cxsis', "1 if the struct's child a0 is marked static (its first child the leaf static), else 0", "
    enter1
    mv a0 s4
    lbu NODE_children_len s4 t0
    beqz SI0 t0
    ld NODE_children s4 t0
    ld 0 t0 a0
    lbu NODE_children_len a0 t1
    bnez SI0 t1
    la cxs_s a1
    li 6 a2
    call cxmword
    leave1
SI0:
    li 0 a0
    leave1
", 4)
. cfn('cxsfix', "the child a1 of struct a0 if marked static: S::name: of the page, static dropped, noted in cxs_tab (a function in cxm_tab too): 1; else 0", "
    enter8
    mv a0 s4
    mv a1 s5
    mv s5 a0
    call cxsis
    beqz SF0 a0
    ld NODE_children s5 t0
    addi 8 t0 t0
    sd NODE_children t0 s5
    lbu NODE_children_len s5 t0
    addi -1 t0 t0
    sb NODE_children_len t0 s5
    lbu NODE_content_len s4 s6
    addi -1 s6 s6
    lbu NODE_content_len s5 s7
    add s6 s7 s8
    addi 2 s8 s8
    li 255 t0
    bltu rel:SFL s8 t0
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
    la cxs_n t0
    ld 0 t0 t1
    li32 16384 t2
    bgeu rel:SFN t2 t1
    slli 3 t1 t3
    la cxs_tab t4
    add t3 t4 t4
    sd 0 s5 t4
    addi 1 t1 t1
    sd 0 t1 t0
    mv s5 a0
    mv s4 a1
    call cxmismeth
    beqz SF1 a0
    la cxm_n t0
    ld 0 t0 t1
    li32 16384 t2
    bgeu rel:SFN t2 t1
    li 24 t2
    mul t2 t1 t3
    la cxm_tab t4
    add t3 t4 t4
    sd 0 s5 t4
    add s9 s6 t3
    addi 2 t3 t3
    sd 8 t3 t4
    addi -1 s7 t3
    sd 16 t3 t4
    addi 1 t1 t1
    sd 0 t1 t0
SF1:
    li 1 a0
    leave8
SF0:
    li 0 a0
    leave8
SFL:
" . msg('slong', 's5') . "
SFN:
" . msg('stab', 's5'), 4);
once(\$t, "\n    cxmword:\n", "\n$p1    cxmword:\n", 'cxmmeth');
once(\$t, "\n    cxm_s:\n", "\n$data    cxm_s:\n", 'cxmmeth data');

# cxmismeth: a child marked static moves out too
edit(\$t, 'cxmismeth',
    "      call\n        cxmstructor\n      bnez\n        IM1\n        a0\n" =>
    "      call\n        cxmstructor\n      bnez\n        IM1\n        a0\n" . asm(6, "
    mv s4 a0
    call cxsis
    bnez IM1 a0
"));
# cxmfix: cxsfix first
edit(\$t, 'cxmfix',
    "      enter8\n      mv\n        a0\n        s4\n      mv\n        a1\n        s5\n" =>
    "      enter8\n      mv\n        a0\n        s4\n      mv\n        a1\n        s5\n" . asm(6, "
    mv s4 a0
    mv s5 a1
    call cxsfix
    beqz SFX a0
    leave8
SFX:
"));

# ---- P2 ---------------------------------------------------------------------------
my $copy = sub { my ($l, $src, $n) = @_; "
    mv $n t1
${l}A:
    beqz ${l}B t1
    lbu 0 $src t6
    sb 0 t6 t5
    addi 1 $src $src
    addi 1 t5 t5
    addi -1 t1 t1
    j ${l}A
${l}B:
" };
my $p2 = cfn('cxsbare', "a0 a node naming no local, in a function P1 moved out of a struct S: S::a0 a static member's (cxs_tab): compiled as S::a0 (a1 0 a value of a leaf or a path's head, 1 of a node, 2 a place): 1; else 0", "
    enter8
    mv a0 s4
    mv a1 s5
    la cc_curfn t0
    ld 0 t0 s6
    beqz SB0 s6
    la cxs_fn t0
    ld 0 t0 t1
    la cxs_pl t2
    ld 0 t2 s7
    beq rel:SB2 t1 s6
    li 0 s7
    la cxm_n t0
    ld 0 t0 t1
    la cxm_tab t3
SB1:
    beqz SB3 t1
    ld 0 t3 t4
    bne rel:SB4 t4 s6
    ld 8 t3 t5
    ld NODE_content s6 t6
    sub t6 t5 s7
    addi -2 s7 s7
    j SB3
SB4:
    addi 24 t3 t3
    addi -1 t1 t1
    j SB1
SB3:
    la cxs_fn t0
    sd 0 s6 t0
    la cxs_pl t0
    sd 0 s7 t0
SB2:
    beqz SB0 s7
    lbu NODE_content_len s4 s8
    add s7 s8 s9
    addi 2 s9 s9
    li 255 t0
    bltu rel:SB0 s9 t0
    addi -320 sp sp
    ld NODE_content s6 t4
    addi 64 sp t5
" . $copy->('SC', 't4', 's7') . "
    li 58 t6
    sb 0 t6 t5
    sb 1 t6 t5
    addi 2 t5 t5
    ld NODE_content s4 t4
" . $copy->('SD', 't4', 's8') . "
    addi 64 sp a0
    mv s9 a1
    mv s4 a2
    call cfind
    beqz SB9 a0
    la cxs_n t0
    ld 0 t0 t1
    la cxs_tab t3
SBA:
    beqz SB9 t1
    ld 0 t3 t4
    beq rel:SBB t4 a0
    addi 8 t3 t3
    addi -1 t1 t1
    j SBA
SBB:
" . join('', map { "ld $_ s4 t0\nsd $_ t0 sp\n" } map { 8 * $_ } 0 .. 7) . "
    addi 64 sp t0
    sd NODE_content t0 sp
    sb NODE_content_len s9 sp
    mv sp a0
    li 2 t0
    beq rel:SBD t0 s5
    li 1 t0
    beq rel:SBC t0 s5
    call leafval
    j SBE
SBC:
    call primary
    j SBE
SBD:
    call addr
SBE:
    addi 320 sp sp
    li 1 a0
    leave8
SB9:
    addi 320 sp sp
SB0:
    li 0 a0
    leave8
", 6);
once(\$t, "\n    2:\n", "\n$p2    2:\n", 'cc layer 2');
edit(\$t, 'cxmbare',
    "        beqz\n          XB9\n          s6\n" =>
    "        beqz\n          XB9\n          s6\n" . asm(8, "
    mv s4 a0
    mv s5 a1
    call cxsbare
    beqz XBS a0
    leave5
XBS:
"));
save();

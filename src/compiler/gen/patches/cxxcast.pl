# cxxcast.pl: C++'s casts by name as the user chose them (lane A-cxx, Q11
# "(b)" of 2026-12-17, and "b b b" for the class casts, FINAL), after
# cxxwords.pl. A cast by name keeps its name as a word where C's cast
# stands, holding the type run as cast does:
#
#   i:                      int i = static_cast<int> (d);
#     int
#     static cast
#       int
#     d
#
# and the same for const cast and reinterpret cast. kwof takes each of the
# three words as cast (cxckw, when cc_kw has not the name: only names of
# their lengths, 10, 11 and 16 bytes, are looked up again, in cxc_s), so
# every place that compiles a cast compiles them, the same code.
#
# Where the cast is no conversion C's cast makes, csema writes the word
# before the value (the user's 1b and 3b): before a class value its
# converting constructor builds,
#
#   f:                      Fd f = static_cast<Fd> (7);
#     Fd
#     static cast
#       Fd
#     Fd
#     7
#
# and before the object a move binds (static_cast<Buf &&> (a): static cast
# / Buf / && moved, then a / & address). Such a word converts nothing:
# before anything compiles the program page (at the end of select, cxcpage)
# each node's children lose a cast by name whose type run holds & reference
# or && moved, or names a struct the program page (or a layer of it)
# defines (cxcnot); the tree is then the one without the word. The walk
# runs only where the page has methods (cxm_this, cxxmeth.pl's P1): a class
# value and a move need a constructor; C has no such word, so C is as
# before. A conversion operator's call inside the word (2b) is C's cast of
# its result, as any.
# The words are in cc_cxxwords (cxxwords.pl) for make decls.
# Tests: progs/ccasts (ctest), src/cxx tests/m1/casts (ff-check on 4
# targets, -O too).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}

# the words for make decls
once(\$t, "delete array\\x00\\x00\n", "delete array\\x00static cast\\x00const cast\\x00reinterpret cast\\x00\\x00\n", 'cc_cxxwords');

my $data = "      cxc_s:\n        ascii\n          static cast\\x00const cast\\x00reinterpret cast\\x00\\x00\n      align\n        8\n";
my $p = cfn('cxckw', "kwof's lookup of the node a0 in cc_kw (a1): a cast by name (static cast, const cast, reinterpret cast: C++, Q11) is cast", "
    enter1
    mv a0 s4
    call lookup
    bgez KC9 a0
    lbu NODE_content_len s4 t0
    li 10 t1
    beq rel:KC1 t0 t1
    li 11 t1
    beq rel:KC1 t0 t1
    li 16 t1
    bne rel:KC9 t0 t1
KC1:
    mv s4 a0
    la cxc_s a1
    call lookup
    bltz KC9 a0
    li KW_cast a0
KC9:
    leave1
", 6)
. cfn('cxcpage', "a0 the root: the casts by name that are no conversion (cxcnot) dropped from the program page's nodes, where it has methods", "
    enter1
    la cxm_this t0
    ld 0 t0 t0
    beqz CP9 t0
    lbu NODE_children_len a0 t0
    beqz CP9 t0
    ld NODE_children a0 t1
    slli 3 t0 t0
    add t0 t1 t1
    ld -8 t1 s4
    mv s4 a0
    mv s4 a1
    call cxcdrop
CP9:
    leave1
", 6)
. cfn('cxcdrop', "a0 a node, a1 the program page: its children and theirs (in place) without the casts by name that are no conversion", "
    enter8
    mv a0 s4
    mv a1 s10
    lbu NODE_children_len s4 s5
    beqz CD9 s5
    ld NODE_children s4 s6
    mv s6 s7
    li 0 s8
CD1:
    beqz CD8 s5
    ld 0 s6 s9
    addi 8 s6 s6
    addi -1 s5 s5
    mv s9 a0
    mv s10 a1
    call cxcnot
    bnez CD1 a0
    sd 0 s9 s7
    addi 8 s7 s7
    addi 1 s8 s8
    mv s9 a0
    mv s10 a1
    call cxcdrop
    j CD1
CD8:
    sb NODE_children_len s8 s4
CD9:
    leave8
", 6)
. cfn('cxcnot', "1 if the node a0 is a cast by name that converts nothing: its type run holds & reference or && moved, or names a struct the page a1 defines; else 0", "
    enter5
    mv a0 s4
    mv a1 s5
    lbu NODE_children_len s4 t0
    beqz CN0 t0
    lbu NODE_content_len s4 t0
    li 4 t1
    beq rel:CN0 t0 t1
    mv s4 a0
    call kwof
    li KW_cast t0
    bne rel:CN0 t0 a0
    lbu NODE_children_len s4 s6
    ld NODE_children s4 s7
CN2:
    beqz CN3 s6
    ld 0 s7 a0
    addi 8 s7 s7
    addi -1 s6 s6
    lbu NODE_children_len a0 t0
    bnez CN2 t0
    call kwof
    li KW_lref t0
    beq rel:CN1 t0 a0
    li KW_rref t0
    beq rel:CN1 t0 a0
    j CN2
CN3:
    ld NODE_children s4 t0
    ld 0 t0 a0
    lbu NODE_children_len a0 t1
    bnez CN0 t1
    mv s5 a1
    call cxcstruct
    leave5
CN1:
    li 1 a0
    leave5
CN0:
    li 0 a0
    leave5
", 6)
. cfn('cxcstruct', "1 if the page or layer a1 (or a layer of it) defines a struct named as the leaf a0 (a child a0: whose first child is struct), else 0", "
    enter8
    mv a0 s4
    mv a1 s5
    lbu NODE_children_len s5 s6
    ld NODE_children s5 s7
CS1:
    beqz CS0 s6
    ld 0 s7 s8
    addi 8 s7 s7
    addi -1 s6 s6
    mv s8 a0
    call is_layer
    beqz CS2 a0
    mv s4 a0
    mv s8 a1
    call cxcstruct
    bnez CS9 a0
    j CS1
CS2:
    lbu NODE_content_len s8 t0
    lbu NODE_content_len s4 t1
    addi 1 t1 t1
    bne rel:CS1 t0 t1
    ld NODE_content s8 t0
    ld NODE_content s4 t1
    lbu NODE_content_len s4 t2
CS3:
    beqz CS4 t2
    lbu 0 t0 t3
    lbu 0 t1 t4
    bne rel:CS1 t3 t4
    addi 1 t0 t0
    addi 1 t1 t1
    addi -1 t2 t2
    j CS3
CS4:
    lbu 0 t0 t3
    li 58 t4
    bne rel:CS1 t3 t4
    lbu NODE_children_len s8 t0
    beqz CS1 t0
    ld NODE_children s8 t0
    ld 0 t0 a0
    lbu NODE_children_len a0 t1
    bnez CS1 t1
    call kwof
    li KW_struct t0
    bne rel:CS1 t0 a0
    li 1 a0
    leave8
CS0:
    li 0 a0
CS9:
    leave8
", 6);
# in cc's layer 1, as cxxnew.pl's
once(\$t, "\n    2:\n", "\n$p$data    2:\n", 'cc layer 2');
# kwof: cc_kw's lookup, then the casts by name
edit(\$t, 'cc/kwof', "        j\n          lookup\n" => "        j\n          cxckw\n");
# select's end: the casts by name that convert nothing dropped, before anything compiles
edit(\$t, 'cc/select', "        L14:\n          leave5\n" => "        L14:\n" . asm(10, "
    mv s4 a0
    call cxcpage
    leave5
"));
save();

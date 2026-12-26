# cxxgvar.pl: a global built by one of overloaded constructors (lane A-cxx,
# the user's choice of 2026-12-14 with Q8), after cxxvlit.pl. csema puts the
# constructor's variant where the type is: g: / Fd int / 5 is a global Fd
# built by Fd (int) (with one constructor it stays g: / Fd / 5). P1's
# cxmglobs takes a global whose type leaf is a struct's name noted with a
# constructor or destructor, or (cxmstpre) a part of it before a space that
# is (the first that works; V struct prog int): the global's type is then a
# new leaf named as the struct, in a new child array of its own, and the
# variant leaf stays before its items, where cxmgctor takes it to name the
# call in ::init: (g / Fd int / 5, a constructor called on a variable as a
# local's is, cxxovl.pl). For a struct's own name the leaf is the struct's
# name, so ::init: is as before.
# Tests: progs/cconv (ctest), src/cxx tests/m1/conversions (ff-check).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
my $p = cfn('cxmstpre', "the struct of cxm_st named as the node a0's content, or as its part before a space (a constructor's variant, Fd int: the first part that is one), or 0", "
    enter5
    mv a0 s4
    call cxmstname
    bnez SP9 a0
    lbu NODE_content_len s4 s5
    li 1 s6
    addi -64 sp sp
SP1:
    bgeu rel:SP8 s5 s6
    ld NODE_content s4 t0
    add s6 t0 t0
    lbu 0 t0 t1
    li 32 t2
    bne rel:SP3 t2 t1
    ld NODE_content s4 t0
    sd NODE_content t0 sp
    sb NODE_content_len s6 sp
    mv sp a0
    call cxmstname
    bnez SP7 a0
SP3:
    addi 1 s6 s6
    j SP1
SP8:
    li 0 a0
SP7:
    addi 64 sp sp
SP9:
    leave5
", 4);
{
    my ($f, $e) = find(\$t, 'cxmglobs');
    substr($t, $f, 0) = $p;
}
# cxmglobs: the struct by its name or a variant's; a variant's global gets the struct's name as its type
edit(\$t, 'cxmmeth/cxmglobs', "      GB5:\n        ld\n          0\n          s10\n          a0\n        call\n          cxmstname\n" =>
     "      GB5:\n        ld\n          0\n          s10\n          a0\n        call\n          cxmstpre\n");
edit(\$t, 'cxmmeth/cxmglobs', "          s8\n      GB3:\n" => "          s8\n" . asm(8, "
    ld 0 s10 t0
    lbu NODE_content_len t0 t1
    lbu NODE_content_len s11 t2
    addi -1 t2 t2
    beq rel:GB3 t2 t1
    call cxmnode
    mv a0 s9
    lbu NODE_content_len s11 t1
    addi -1 t1 t1
    sb NODE_content_len t1 s9
    ld 0 s10 t0
    ld NODE_content t0 t1
    sd NODE_content t1 s9
    li 8 a0
    call cxmptrs
    sd 0 s9 a0
    sd NODE_children a0 s8
") . "      GB3:\n");
# cxmgctor: the call named as the global's type leaf (the struct's name, or the variant)
edit(\$t, 'cxmmeth/cxmgctor', "      call\n        cxmnode\n      ld\n        8\n        s10\n        t0\n      ld\n        NODE_content\n        t0\n        t1\n      sd\n        NODE_content\n        t1\n        a0\n      lbu\n        NODE_content_len\n        t0\n        t1\n      addi\n        -1\n        t1\n        t1\n" =>
     "      call\n        cxmnode\n" . asm(6, "
    ld 16 s10 t0
    ld -8 t0 t0
    ld NODE_content t0 t1
    sd NODE_content t1 a0
    lbu NODE_content_len t0 t1
"));
save();

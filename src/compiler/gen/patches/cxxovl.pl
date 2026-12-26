# cxxovl.pl: C++'s overloads as the user chose them (lane A-cxx, Q5,
# 2026-12-09/11), after cxxlocal.pl. csema picks the overload a call means
# and names it in the tree: the C++ name, then each parameter's type words
# (add int int:, put int & reference:, get const:); a lone one, an extern "C"
# one and the one without parameters keep the plain name. Free functions and
# methods need nothing new of ttpc: a name with spaces is a name, and a
# method's key is its struct's name, ::, its child's (S::get const).
# A constructor's overloads are named the same way under their struct
# (S:, S int:, S int int:), so cxmstructor (cxxctor.pl) takes a child named
# as its struct, a space and more as a constructor too (a name's colon is
# its content's last byte: the struct's name without it, then the space,
# where the struct's colon is in its own): it moves out as
# S::S int: with void first, this first, as S::S: does; a call names it
# (t / S int / 5, a / S int / 3 in a constructor's body).
# Tests: progs/covl (ctest), src/cxx tests/m1/overloads (ff-check).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
my ($s, $e) = find(\$t, 'cxmstructor');
my $old = substr($t, $s, $e - $s);
die "cxxovl: cxmstructor is not cxxctor.pl's\n" unless $old =~ /^    cxmstructor:\n/ && $old =~ /\n      beq\n        rel\n          SR1\n        t1\n        t0\n      addi\n        1\n        t1\n        t4\n/;
substr($t, $s, $e - $s) = cfn('cxmstructor', "1 if the node a0 is named as the struct a1, or as its name, a space and more (its constructor, one of overloads), 2 if as ~ and its name (its destructor), else 0", "
    lbu NODE_content_len a0 t0
    lbu NODE_content_len a1 t1
    ld NODE_content a0 t2
    ld NODE_content a1 t3
    beq rel:SR1 t1 t0
    addi 2 t1 t4
    bltu rel:SR3 t4 t0
    add t2 t1 t4
    lbu -1 t4 t4
    li 32 t5
    bne rel:SR3 t5 t4
    addi -1 t1 t1
    j SR1
SR3:
    addi 1 t1 t4
    bne rel:SR9 t4 t0
    lbu 0 t2 t4
    li 126 t5
    bne rel:SR9 t5 t4
    addi 1 t2 t2
    li 2 a2
    j SR2
SR1:
    li 1 a2
SR2:
    beqz SR8 t1
    lbu 0 t2 t4
    lbu 0 t3 t5
    bne rel:SR9 t5 t4
    addi 1 t2 t2
    addi 1 t3 t3
    addi -1 t1 t1
    j SR2
SR8:
    mv a2 a0
    ret
SR9:
    li 0 a0
    ret
", 4);
save();

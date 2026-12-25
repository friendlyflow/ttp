# cxxdeclv.pl: a C++ local declared with a class's value (lane A-cxx, the
# user's choice of 2026-12-12, with Q6), after cxxovl.pl. csema writes
# V c = a + b; (C++17: the call's result is c, no constructor runs) in C's
# declared-with-value form, c: / V struct prog / (a / operator+ / b), and
# the destructor calls of c itself (Q5's 1B). decl copies the value, a
# call's result in memory or a class value (cxmlit), into the local; that
# result was pushed as a temporary (cxxtemp.pl), so the declaration's end
# would destroy it as well as csema's c / ~V / . at the block's end. The
# value is the local: in a declaration of a struct with a destructor, the
# newest temporary its value made is the local's and is dropped (cxmdeclk,
# as cxmretk drops a return's value; the value is still in the program's
# registers there, so nothing is emitted: the landing pads are cxmretk's
# case too, exceptions are M4's).
# Tests: progs/cdeclv (ctest), src/cxx tests/m1/operators (ff-check).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
my $p = cfn('cxmdeclk', "a declaration's value worked out, the exit actions above height a0 its temporaries: of a local of the struct type a1 with a destructor the newest is the local's: dropped", "
    enter2
    mv a0 s4
    mv a1 s5
    la cxm_this t0
    ld 0 t0 t0
    beqz DK9 t0
    la se_top t0
    ld 0 t0 t1
    bgeu rel:DK9 t1 s4
    mv s5 a0
    call isstruct
    beqz DK9 a0
    mv s5 a0
    li 1 a1
    call cxmsfind
    beqz DK9 a0
    la se_top t0
    ld 0 t0 t1
    addi -1 t1 t1
    sd 0 t1 t0
DK9:
    leave2
", 6);
{
    my ($f, $e) = find(\$t, 'cc/cxmretk');
    substr($t, $f, 0) = $p;
}
# decl's one value of a struct in memory: the height before it, the drop after it
edit(\$t, 'cc/decl', "          call\n            clself\n          bnez\n            L14\n            a0\n          li\n            1\n            a0\n          call\n            expr\n" => "          call\n            clself\n          bnez\n            L14\n            a0\n" . asm(10, "
    la se_top t0
    ld 0 t0 t1
    addi -16 sp sp
    sd 0 t1 sp
    li 1 a0
    call expr
    ld 0 sp a0
    addi 16 sp sp
    mv s7 a1
    call cxmdeclk
"));
save();

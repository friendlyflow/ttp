# cxxfptmp.pl: the result of a call through a function pointer is a
# temporary too (lane A-cxx, Q8's step C, after cxxabi.pl). cxxtemp.pl
# pushed the destructor of a call's result kept in memory only for a call
# by name (call, L7); a call through a pointer (index: a leaf, L20/LB, or
# a field's or an expression's pointer, W1/LW) keeps its result in the
# room abiroomp gives it and never destroyed it: tests/abi's give (4).n,
# g++'s function called through a pointer of its type, left Buf 4 alive.
# Now index keeps abiroomp's room (0 when the result is in registers)
# across abicall and cxmfptmp pushes the destructor as call does
# (cxmtpush). A C program's struct has no destructor: cxmtpush pushes
# nothing for it. Tests: src/cxx tests/abi (abi-check), progs/cabicls.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
my $p = cfn('cxmfptmp', "a call through a pointer made its result of type a1 in the room a0 (abiroomp's, 0 when in registers): its destructor pushed as call's (cxmtpush)", "
    enter1
    beqz FP9 a0
    call cxmtpush
FP9:
    leave1
", 6);
{
    my ($f, $e) = find(\$t, 'cc/cxmtpush');
    substr($t, $f, 0) = $p;
}
# both abicall sites of index: the room (a2, popped from the stack) kept
# on the stack across abicall, then cxmfptmp with the result's type (s8)
my $old = "          ld\n            0\n            sp\n            a2\n          addi\n            16\n            sp\n            sp\n          li\n            0\n            a4\n          mv\n            s8\n            a5\n          call\n            abicall\n          mv\n            s8\n            a0\n          call\n            setty\n";
my $new = asm(10, "
    ld 0 sp a2
    addi 16 sp sp
    li 0 a4
    mv s8 a5
    addi -16 sp sp
    sd 0 a2 sp
    call abicall
    ld 0 sp a0
    addi 16 sp sp
    mv s8 a1
    call cxmfptmp
    mv s8 a0
    call setty
");
edit(\$t, 'cc/index', $old . "          li\n            1\n            a1\n          leave5\n        LW:\n" => $new . "          li\n            1\n            a1\n          leave5\n        LW:\n",
    $old . "          mv\n            s5\n            a0\n          mv\n            s6\n            a1\n          call\n            close\n" => $new . "          mv\n            s5\n            a0\n          mv\n            s6\n            a1\n          call\n            close\n");
save();

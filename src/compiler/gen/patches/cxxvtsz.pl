# cxxvtsz.pl: the room of a class value built by one of overloaded
# constructors (lane A-cxx, after cxxvlit.pl). tscan keeps room in the
# frame for each temporary a statement makes, a struct literal's among
# them (S, then its items: the name a struct's); a variant's node (Fd int,
# then 5: cxxvlit.pl's cxmvlit) names no struct, so its room was never
# kept: complits placed its temporary below the stack pointer, and what
# the statement pushed after it wrote over it (arm's return of Buf int / k,
# where the struct is returned in memory). Where cfind finds nothing (MT,
# after cxmtemp), cxmvtsz keeps the struct's room for a variant's node:
# the first part of its name before a space that cxmvfind takes, as
# cxmvlit compiles it; a C program has no variants (cxm_this is 0).
# Tests: src/cxx tests/m1/copies (ff-check on arm: make (4) returns
# Buf int / k), progs/cconv (ctest).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
my $p = cfn('cxmvtsz', "the room tscan keeps for the node a0 that names nothing, a class value of a constructor's variant (cxmvlit): its struct's size rounded to a slot; else 0", "
    enter8
    mv a0 s4
    li 0 s9
    la cxm_this t0
    ld 0 t0 t0
    beqz VZ9 t0
    lbu NODE_content_len s4 s5
    ld NODE_content s4 s6
    li 1 s7
VZ1:
    bgeu rel:VZ9 s5 s7
    add s6 s7 t0
    lbu 0 t0 t1
    li 32 t2
    bne rel:VZ3 t2 t1
    mv s6 a0
    mv s7 a1
    mv s4 a2
    call cxmvfind
    beqz VZ3 a0
    la tscan_quiet t0
    li 1 t1
    sd 0 t1 t0
    mv s6 a0
    mv s7 a1
    mv s4 a2
    call cfind
    la tscan_quiet t0
    sd 0 zero t0
    beqz VZ9 a0
    call struct
    bltz VZ9 a0
    call tsize
    mv a0 s8
    call slot
    add a0 s8 s8
    addi -1 s8 s8
    neg a0 a0
    and a0 s8 s9
    j VZ9
VZ3:
    addi 1 s7 s7
    j VZ1
VZ9:
    mv s9 a0
    leave8
", 6);
{
    my ($f, $e) = find(\$t, 'cc/cxmvlit');
    substr($t, $f, 0) = $p;
}
edit(\$t, 'cc/tscan', "        MT:\n          mv\n            s4\n            a0\n          call\n            cxmtemp\n          add\n            a0\n            s5\n            s5\n" => "        MT:\n          mv\n            s4\n            a0\n          call\n            cxmtemp\n          add\n            a0\n            s5\n            s5\n" . asm(10, "
    mv s4 a0
    call cxmvtsz
    add a0 s5 s5
"));
save();

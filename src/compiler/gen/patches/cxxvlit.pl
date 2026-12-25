# cxxvlit.pl: a class value built by one of overloaded constructors (lane
# A-cxx, the user's choice of 2026-12-13 with Q7), after cxxexpl.pl. csema
# names the constructor's variant in place of the class's name: Fd int,
# then 5 after it, is a temporary Fd built by Fd (int) (with one constructor
# it stays Fd, then 5: cxxctor.pl's cxmlit). In primary, a leaf before litk
# looks for its literal, and a node whose name is no type, variable, member
# or function (where code_call would stop "unknown name"), are tried as one
# (cxmvlit): for each space in its name, the part before it
# is the struct's name where S::<the whole name> is a function's (cxmvfind:
# the key the part, ::, the node's name; P1 named a constructor so,
# cxxovl.pl); a copy of the node named as that part (its children the
# same) is then compiled as primary compiles Fd / 5 (complits, cxmlit),
# cxm_vnode telling
# cxmsfind, which cxmlit asks for the struct's constructor, to give that
# variant (once: it clears cxm_vnode; the arguments' own class values ask
# after it). The struct's name may have spaces of its own (V struct prog
# int): the first part that works is taken.
# Tests: progs/cconv (ctest), src/cxx tests/m1/conversions (ff-check).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
once(\$t, "\n  cxm_this:\n", "\n  cxm_vnode:\n    reserve\n      8\n  cxm_this:\n", 'cxm_this');
my $p = cfn('cxmvfind', "the constructor named by the node a2 (a variant, Fd int) of the struct named a0 (a1 bytes, no colon): its definition S::Fd int, else 0", "
    enter5
    mv a0 s4
    mv a1 s5
    mv a2 s8
    lbu NODE_content_len s8 t3
    add s5 t3 s6
    addi 2 s6 s6
    li 255 t2
    li 0 a0
    bltu rel:VF9 s6 t2
    addi -256 sp sp
    mv sp t5
    mv s4 t4
    mv s5 t1
VF1:
    beqz VF2 t1
    lbu 0 t4 t6
    sb 0 t6 t5
    addi 1 t4 t4
    addi 1 t5 t5
    addi -1 t1 t1
    j VF1
VF2:
    li 58 t6
    sb 0 t6 t5
    sb 1 t6 t5
    addi 2 t5 t5
    ld NODE_content s8 t4
VF3:
    beqz VF4 t3
    lbu 0 t4 t6
    sb 0 t6 t5
    addi 1 t4 t4
    addi 1 t5 t5
    addi -1 t3 t3
    j VF3
VF4:
    mv sp a0
    mv s6 a1
    mv s8 a2
    call cfind
    beqz VF7 a0
    mv a0 s7
    lbu NODE_content_len a0 t0
    addi -1 t0 t0
    bne rel:VF6 t0 s6
    ld NODE_content a0 a0
    mv s6 a1
    mv sp a2
    mv s6 a3
    call streq
    beqz VF6 a0
    mv s7 a0
VF7:
    addi 256 sp sp
VF9:
    leave5
VF6:
    li 0 a0
    j VF7
", 6)
. cfn('cxmvlit', "the node a0 that names nothing else, a class value of a constructor's variant (Fd int, then its arguments; or Fd int / 5): compiled as primary compiles a copy named as the struct (Fd, then them), cxmsfind giving that constructor: 1; else 0", "
    enter8
    mv a0 s4
    la cxm_this t0
    ld 0 t0 t0
    beqz VL0 t0
    lbu NODE_content_len s4 s5
    ld NODE_content s4 s6
    li 1 s7
    li 0 s9
    addi -64 sp sp
VL1:
    bgeu rel:VL8 s5 s7
    add s6 s7 t0
    lbu 0 t0 t1
    li 32 t2
    bne rel:VL3 t2 t1
    mv s6 a0
    mv s7 a1
    mv s4 a2
    call cxmvfind
    beqz VL3 a0
    sd 0 zero sp
    sd 8 zero sp
    sd 16 zero sp
    sd 24 zero sp
    lbu NODE_children_len s4 t0
    sb NODE_children_len t0 sp
    ld NODE_children s4 t0
    sd NODE_children t0 sp
    sb NODE_content_len s7 sp
    sd NODE_content s6 sp
    la cxm_vnode t0
    sd 0 s4 t0
    mv sp a0
    call primary
    la cxm_vnode t0
    sd 0 zero t0
    li 1 s9
    j VL8
VL3:
    addi 1 s7 s7
    j VL1
VL8:
    addi 64 sp sp
    mv s9 a0
    leave8
VL0:
    li 0 a0
    leave8
", 6);
{
    my ($f, $e) = find(\$t, 'cc/cxmsfind');
    substr($t, $f, 0) = $p;
}
# cxmsfind: the constructor asked for while cxm_vnode is set is that variant
edit(\$t, 'cc/cxmsfind', "        enter3\n        mv\n          a0\n          s4\n        mv\n          a1\n          s5\n" => asm(8, "
    enter3
    mv a0 s4
    mv a1 s5
    bnez SFV s5
    la cxm_vnode t0
    ld 0 t0 a2
    beqz SFV a2
    sd 0 zero t0
    ld TY_base s4 t0
    lbu NODE_content_len t0 a1
    addi -1 a1 a1
    ld NODE_content t0 a0
    call cxmvfind
    leave3
SFV:
"));
# primary: a name of nothing else, before code_call stops on it (s5cc, code_call after -O2's flush, where s5rec.pl ran)
my $cc = $t =~ /^ +s5cc:\n/m ? 's5cc' : 'code_call';
edit(\$t, 'cc/primary', "          call\n            cfind\n          bnez\n            L16\n            a0\n          mv\n            s4\n            a0\n          li\n            0\n            a1\n          call\n            $cc\n" => "          call\n            cfind\n          bnez\n            L16\n            a0\n" . asm(10, "
    mv s4 a0
    call cxmvlit
    bnez L9 a0
") . "          mv\n            s4\n            a0\n          li\n            0\n            a1\n          call\n            $cc\n");
# primary: a leaf that heads a class value (Fd int, then its arguments after it), before litk
edit(\$t, 'cc/primary', "          call\n            kwof\n          li\n            KW_vapacklen\n            t0\n          beq\n            rel\n              L90\n            t0\n            a0\n" => "          call\n            kwof\n          li\n            KW_vapacklen\n            t0\n          beq\n            rel\n              L90\n            t0\n            a0\n" . asm(10, "
    mv s4 a0
    call cxmvlit
    bnez L9 a0
"));
save();

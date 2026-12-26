# cxxabi.pl: a class that is not trivially copyable goes by its address and
# comes back in memory, as the Itanium C++ ABI has it (lane A-cxx, Q8's
# step C, the master's ruling of 2026-12-14), after cxxmark.pl. A class is
# not trivial for calls where it has a destructor, a copy constructor or a
# move constructor of its own (cxmabinote notes it in cxm_st, kind 4, when
# P1 moves the member out; a trivial one = default csema never writes, the
# user's answer of 2026-12-14), or a field (an element of an array field)
# of such a class (cxmnontriv walks the fields). csema writes such a
# class's destructor and copy and move constructors wherever a function
# takes or returns it by value, so the tree shows them.
#
# An argument of such a class is the address of its temporary (csema
# writes it as a class value, the copy or move constructor's call): its
# type is recorded and pushed as a long for the ABI (argpush, cxmabity), so each
# target passes that address as a word, in a general register or on the
# stack, and no copy is made. The callee's parameter is classified the
# same way (rvpplan x64pplan a64pplan abipplan, and the pparams), and the
# variable is the caller's object itself: the prologue stores the address
# in its slot and marks it (cxmparamind, cxm_ind), and every use of the
# variable's address loads it from there (vaddr, cxmvind). The caller
# destroys the temporary at the end of the full expression, as for any.
# A result of such a class comes back in memory, through the address the
# caller gives, whatever its size (rvresclass x64resclass a64resclass
# abiresclass). C structs and trivially copyable classes go as before.
# Tests: progs/cabicls (ctest), src/cxx tests/m1/byvalue and the g++ round
# trips of src/cxx's abi-check.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
once(\$t, "\n    cxe_s:\n", "\n    cxa_lr:\n      ascii\n        & reference\n    cxa_rr:\n      ascii\n        && moved\n    cxe_s:\n", 'cxe_s');
once(\$t, "\n  cxm_st:\n", "\n  cxm_ind:\n    reserve\n      32768\n  cxm_st:\n", 'cxm_st');

my $p = cfn('cxmabinote', "the method a1 of struct a0, before its marks go: a destructor, a copy or a move constructor noted (cxm_st kind 4: not trivial for calls)", "
    enter5
    mv a0 s4
    mv a1 s5
    mv s5 a0
    mv s4 a1
    call cxmstructor
    beqz AN9 a0
    li 2 t0
    beq rel:AN8 t0 a0
    lbu NODE_children_len s5 s6
    ld NODE_children s5 s7
AN2:
    beqz AN9 s6
    ld 0 s7 a0
    lbu NODE_children_len a0 t0
    bnez AN3 t0
    addi 8 s7 s7
    addi -1 s6 s6
    j AN2
AN3:
    li 2 t1
    bne rel:AN9 t1 t0
    ld NODE_children a0 s8
    ld 0 s8 a0
    lbu NODE_children_len a0 t0
    bnez AN9 t0
    lbu NODE_content_len a0 a1
    ld NODE_content a0 a0
    ld NODE_content s4 a2
    lbu NODE_content_len s4 a3
    addi -1 a3 a3
    call streq
    beqz AN9 a0
    ld 8 s8 a0
    la cxa_lr a1
    li 11 a2
    call cxmword
    bnez AN8 a0
    ld 8 s8 a0
    la cxa_rr a1
    li 8 a2
    call cxmword
    beqz AN9 a0
AN8:
    mv s4 a0
    li 4 a1
    call cxmnote
AN9:
    leave5
", 4);
{
    my ($f, $e) = find(\$t, 'cxmfix');
    substr($t, $f, 0) = $p;
}
# (the ABI's own: in cc, beside cxmsfind, which reads cxm_st as cxmnontriv does)
$p = cfn('cxmnontriv', "1 if the type a0 is a class not trivial for calls (Itanium): noted kind 4 (cxmabinote), or a field or an array field's element of such a class; else 0", "
    enter8
    mv a0 s4
    la cxm_nst t0
    ld 0 t0 t0
    beqz NT0 t0
    lui TY_REC t0
    bltu rel:NT0 t0 s4
    ld TY_kind s4 t1
    li TY_ARRAY t0
    bne rel:NT1 t0 t1
    ld TY_base s4 a0
    call cxmnontriv
    leave8
NT1:
    li TY_STRUCT t0
    bne rel:NT0 t0 t1
    ld TY_base s4 s6
    la cxm_nst t0
    ld 0 t0 t1
    la cxm_st t2
NS1:
    beqz NS9 t1
    ld 0 t2 t3
    beq rel:NS2 t3 s6
    addi 16 t2 t2
    addi -1 t1 t1
    j NS1
NS2:
    ld 8 t2 t0
    andi 4 t0 t0
    bnez NT9 t0
NS9:
    ld NODE_children s6 s7
    lbu NODE_children_len s6 s8
    beqz NT0 s8
    addi 8 s7 s7
    addi -1 s8 s8
NTF:
    beqz NT0 s8
    ld 0 s7 s10
    ld NODE_content s10 t0
    lbu NODE_content_len s10 t1
    beqz NTN t1
    add t1 t0 t0
    lbu -1 t0 t0
    li 58 t1
    bne rel:NTN t1 t0
    lbu NODE_children_len s10 t0
    beqz NTN t0
    ld NODE_children s10 a0
    slli 3 t0 t0
    add a0 t0 a1
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    call typerun
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
    bltz NTN a0
    call cxmnontriv
    bnez NT9 a0
NTN:
    addi 8 s7 s7
    addi -1 s8 s8
    j NTF
NT9:
    li 1 a0
    leave8
NT0:
    li 0 a0
    leave8
", 6)
. cfn('cxmabity', "the type a0 as the ABI passes it: a long (its temporary's address) for a class not trivial for calls, else a0", "
    enter1
    mv a0 s4
    call cxmnontriv
    beqz AB0 a0
    li TY_LONG a0
    leave1
AB0:
    mv s4 a0
    leave1
", 6)
. cfn('cxmparamind', "in the prologue, V a parameter's value and its variable a0's slot at L (vaddrt0): a class not trivial for calls is the caller's object: its address stored there, the variable marked (cxm_ind; another's mark cleared); a0 1, else 0", "
    enter2
    mv a0 s4
    la cc_vars t0
    sub t0 s4 t1
    srli 2 t1 t1
    la cxm_ind t0
    add t0 t1 s5
    sd 0 zero s5
    ld VAR_type s4 a0
    call cxmnontriv
    beqz PI9 a0
    li TY_LONG a0
    call store
    li 1 t2
    sd 0 t2 s5
    li 1 a0
    leave2
PI9:
    li 0 a0
    leave2
", 6)
. cfn('cxmindclr', "a function's body begins: no variable is marked (cxm_ind), whatever the functions before it left", "
    la cxm_nst t0
    ld 0 t0 t0
    beqz IC9 t0
    la cxm_ind t0
    li32 4096 t1
IC1:
    sd 0 zero t0
    addi 8 t0 t0
    addi -1 t1 t1
    bnez IC1 t1
IC9:
    ret
", 6)
. cfn('cxmvind', "V the address of the variable a0's slot (vaddr): of a parameter marked in cxm_ind, the address the slot holds", "
    enter1
    la cc_vars t0
    sub t0 a0 t1
    srli 2 t1 t1
    la cxm_ind t0
    add t0 t1 t1
    ld 0 t1 t1
    beqz VI9 t1
    li TY_LONG a0
    call load
VI9:
    leave1
", 6);
{
    my ($f, $e) = find(\$t, 'cc/cxmsfind');
    substr($t, $f, 0) = $p;
}
edit(\$t, 'cxmfix', "      mv\n        s5\n        a0\n      call\n        cxmimpl\n" => asm(6, "
    mv s4 a0
    mv s5 a1
    call cxmabinote
    mv s5 a0
    call cxmimpl
"));
# the caller: an argument's type for the ABI
edit(\$t, 'cc/argpush', "          call\n            getty\n          mv\n            a0\n            s6\n" => asm(10, "
    call getty
    mv a0 s6
    call cxmabity
    mv a0 s6
"));
# a value of such a class is in memory wherever ttpc asks (inmem): a
# call's result has its room (call, tscan), a return copies into the
# caller's (retval), whatever its size
edit(\$t, 'cc/inmem', "      inmem:\n        lui\n          TY_REC\n          t0\n" => "      inmem:\n" . asm(8, "
    addi -16 sp sp
    sd 0 ra sp
    sd 8 a0 sp
    call cxmnontriv
    mv a0 t0
    ld 8 sp a0
    ld 0 sp ra
    addi 16 sp sp
    beqz IM0 t0
    li 1 a0
    ret
IM0:
    lui TY_REC t0
"));
# the callee: each target's plan of the parameters and its parameters
for my $f (qw(rvpplan x64pplan a64pplan abipplan)) {
    edit(\$t, $f, "          sd\n            0\n            t4\n            t3\n          mv\n            a0\n            s8\n" => asm(10, "
    sd 0 t4 t3
    call cxmabity
    mv a0 s8
"));
}
for my $f (qw(rvpparam x64pparam a64pparam abipparam)) {
    edit(\$t, $f, "        ld\n          VAR_type\n          s5\n          s8\n" => asm(8, "
    ld VAR_type s5 s8
    mv s8 a0
    call cxmabity
    mv a0 s8
"));
}
edit(\$t, 'abipparam', "          ld\n            VAR_type\n            s5\n            a0\n          call\n            load\n" => asm(10, "
    ld VAR_type s5 a0
    call cxmabity
    call load
"));
# the prologue: the parameter's variable is the caller's object. cxmindclr after the node's mv (it writes t0 t1 only), so that
# check-Ol's patch (optlcheck.pl) still finds enter8 and that mv together
edit(\$t, 'fnbody', "      fnbody:\n        enter8\n        mv\n          a0\n          s4\n" => "      fnbody:\n" . asm(8, "
    enter8
    mv a0 s4
    call cxmindclr
"));
edit(\$t, 'fnbody', "        L6:\n          mv\n            s9\n            a0\n          call\n            vaddrt0\n" => "        L6:\n" . asm(10, "
    mv s9 a0
    call vaddrt0
    mv s9 a0
    call cxmparamind
    bnez L8 a0
"));
# a variable's address: through its slot where it is marked; the mark cleared where a variable is declared
edit(\$t, 'vaddr', "        V1:\n          ld\n            VAR_type\n            s4\n            a0\n" => "        V1:\n" . asm(10, "
    mv s4 a0
    call cxmvind
    ld VAR_type s4 a0
"));
# (-O2, where s5win.pl ran first: its call s5decl before orbind, which keeps every register, stays there)
my $s5d = $t =~ /^ +s5decl:\n/m ? "          call\n            s5decl\n" : "";
edit(\$t, 'declare', "          sd\n            0\n            zero\n            t1\n${s5d}          call\n            orbind\n" => asm(10, "
    sd 0 zero t1
    la wa_tab t0
    sub t0 t1 t2
    la cxm_ind t0
    add t0 t2 t2
    sd 0 zero t2
") . "${s5d}          call\n            orbind\n");
# a result: in memory (a0 the type again after cxmnontriv: vecabi's a64resclass reads it, call vecsz)
for my $f (['rvresclass', 'enter2', 'leave2'], ['x64resclass', 'enter1', 'leave1'], ['a64resclass', 'enter3', 'leave3']) {
    my ($n, $en, $lv) = @$f;
    edit(\$t, $n, "        $en\n        mv\n          a0\n          s4\n" => asm(8, "
    $en
    mv a0 s4
    mv s4 a0
    call cxmnontriv
    bnez XNT a0
    mv s4 a0
"));
    my ($s, $e) = find(\$t, $n);
    substr($t, $e, 0) = "        XNT:\n" . asm(10, "
    li 6 a0
    li 0 a1
    $lv
");
}
edit(\$t, 'abiresclass', "        enter3\n        mv\n          a0\n          s4\n        mv\n          a1\n          s5\n        call\n          tscalar\n" => asm(8, "
    enter3
    mv a0 s4
    mv a1 s5
    mv s4 a0
    call cxmnontriv
    beqz XN0 a0
    li 6 a0
    leave3
XN0:
    mv s4 a0
    call tscalar
"));
save();

# cxxnrv.pl: a class object built in its own place, no copy of its bytes
# (lane A-cxx, Q8's step D, the user's 4a "like g++", the master's ruling
# of 2026-12-16), after cxxfptmp.pl. Only for a class not trivial for calls
# (cxmnontriv) in C++; C and other structs go as before.
#
# The named return value. In a function that returns such a class (in
# memory, through the address the caller gives), a local of that class that
# a later return returns by its name (return / t: csema writes so only its
# named return value and its own locals returned) is the caller's object:
# its declaration stores the result's address in its slot and marks it
# (cxmnrv, cxm_ind as cxxabi.pl's parameters), so that every use, its
# constructor's call too, goes through that address (vaddr, and vaddrt0
# now: cxmvt0ind). The tree rule (cxmnrvscan): the statements after the
# declaration, into every group, up to a declaration of the same name in a
# group (another local hides it there).
#
# A local declared with a call's class result or a class value (c: / B /
# (f / 5), returned: / B / (B B && moved / t & address)), and a return of
# one (return / (f / 5)): the call's result room, or the place the class
# value's constructor builds, is the local itself, or the result's place
# (cxm_into: cxmintod, cxmintor). A call takes it (cxmintoc) when the item
# is that one node; a class value (cxmlitroom) when its arguments are the
# rest of the item. Where the place is another's (a parameter's, the named
# return value's, the result's), its address is loaded from its slot
# (cxm_rdyn: cxmsretd at each target's hidden result register, cxmrdload
# at the result). The copy after it is then of the object onto itself; the
# destructor the temporary pushed is dropped as before (cxmdeclk, cxmretk).
# A class value's items are its constructor's arguments, not its fields
# (items, cxmlitk): x: / Me / (Me int / 9) was two items, and a variant's
# class value declared a local nowhere ("a struct of another type is no
# copy"), a class whose fields outnumber its arguments mis-counted.
# Tests: src/cxx tests/m1/nrvo (counters as g++ -O0 and -O2 print them) and
# tests/m1/nraddr (this at construction is the caller's object).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
once(\$t, "\n  cxm_st:\n", "\n  cxm_into:\n    reserve\n      40\n  cxm_rdyn:\n    reserve\n      8\n  cxm_litnode:\n    reserve\n      8\n  cxm_st:\n", 'cxm_st');

my $p = cfn('cxmeaddr', "emits a0 = the address s0 - a0, or (a1 not 0) the address that slot holds", "
    enter2
    mv a0 s4
    mv a1 s5
    neg s4 a0
    li R_a0 a1
    call li
    la cc_add_s0 a0
    call seq
    beqz EA9 s5
    li TY_LONG a0
    call load
EA9:
    leave2
", 6)
. cfn('cxmvt0ind', "vaddrt0 of the variable a0: of one marked in cxm_ind, emits t0 = the address its slot holds, a0 kept", "
    enter1
    la cc_vars t0
    sub t0 a0 t1
    srli 2 t1 t1
    la cxm_ind t0
    add t0 t1 t1
    ld 0 t1 t1
    beqz VT9 t1
    la cc_push a0
    call seq
    li 0 a0
    li R_a0 a1
    call li
    la cc_add_t0 a0
    call seq
    li TY_LONG a0
    call load
    la cc_pop_t0 a0
    call seq
    la cc_push a0
    call seq
    li 0 a0
    li R_a0 a1
    call li
    la cc_add_t0 a0
    call seq
    la cc_pop_t0 a0
    call seq
VT9:
    leave1
", 6)
. cfn('cxmsretoff', "a0 = the offset below s0 of the slot that holds the result's address (abisret's)", "
    enter1
    call abion
    bnez SO1 t0
    call argoff
    neg a0 a0
    leave1
SO1:
    la abi_sret t0
    ld 0 t0 a0
    leave1
", 6)
. cfn('cxmnrvscan', "1 if a return / name (a2, a3 bytes) is among the nodes a0 to a1 or under them, not past a declaration name: of a group, the node a4 skipped; else 0", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    mv a4 s8
NS1:
    bgeu rel:NS8 s5 s4
    ld 0 s4 s9
    beq rel:NS7 s9 s8
    lbu NODE_content_len s9 t0
    addi 1 s7 t1
    bne rel:NS3 t0 t1
    ld NODE_content s9 t2
    add t2 s7 t2
    lbu 0 t2 t2
    li CH_colon t3
    bne rel:NS3 t2 t3
    ld NODE_content s9 a0
    mv s7 a1
    mv s6 a2
    mv s7 a3
    call streq
    bnez NS8 a0
NS3:
    mv s9 a0
    call kwof
    li KW_return t0
    bne rel:NS4 t0 a0
    lbu NODE_children_len s9 t0
    li 1 t1
    bne rel:NS4 t0 t1
    ld NODE_children s9 t0
    ld 0 t0 t0
    lbu NODE_children_len t0 t1
    bnez NS4 t1
    ld NODE_content t0 a0
    lbu NODE_content_len t0 a1
    mv s6 a2
    mv s7 a3
    call streq
    bnez NS9 a0
NS4:
    lbu NODE_children_len s9 t0
    beqz NS7 t0
    ld NODE_children s9 a0
    slli 3 t0 t0
    add a0 t0 a1
    mv s6 a2
    mv s7 a3
    mv s8 a4
    call cxmnrvscan
    bnez NS9 a0
NS7:
    addi 8 s4 s4
    j NS1
NS8:
    li 0 a0
    leave8
NS9:
    li 1 a0
    leave8
", 6)
. cfn('cxmnrv', "the declaration a0 of the variable a1 of type a2, the statements after it a3 to a4: the named return value (cxmnrvscan) is the caller's object, its address in its slot, the variable marked (cxm_ind)", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    mv a4 s8
    la cxm_this t0
    ld 0 t0 t0
    beqz NV9 t0
    la ccs t0
    ld CC_rty t0 t1
    bne rel:NV9 t1 s6
    mv s6 a0
    call cxmnontriv
    beqz NV9 a0
    mv s6 a0
    call inmem
    beqz NV9 a0
    mv s5 a0
    call waget
    bnez NV9 a0
    lbu NODE_content_len s4 a3
    beqz NV9 a3
    addi -1 a3 a3
    ld NODE_content s4 a2
    mv s7 a0
    mv s8 a1
    mv s4 a4
    call cxmnrvscan
    beqz NV9 a0
    call cxmsretoff
    li 1 a1
    call cxmeaddr
    mv s5 a0
    call vaddrt0
    li TY_LONG a0
    call store
    la cc_vars t0
    sub t0 s5 t1
    srli 2 t1 t1
    la cxm_ind t0
    add t0 t1 t1
    li 1 t2
    sd 0 t2 t1
NV9:
    leave8
", 6)
. cfn('cxmintod', "a declaration's one item of the variable a0 of type a1 (a class not trivial for calls): its first node (cxm_into) is built in the variable (cxm_ind: through its slot)", "
    enter2
    mv a0 s4
    mv a1 s5
    la cxm_into t0
    sd 0 zero t0
    la cxm_this t0
    ld 0 t0 t0
    beqz ID9 t0
    mv s5 a0
    call cxmnontriv
    beqz ID9 a0
    mv s4 a0
    call waget
    bnez ID9 a0
    la cxm_into t4
    la ccs t0
    ld CC_cur t0 t1
    ld CC_end t0 t2
    sub t1 t2 t3
    li 8 t5
    xor t3 t5 t5
    seqz t5 t5
    sd 8 t5 t4
    ld VAR_off s4 t5
    sd 16 t5 t4
    sd 32 s5 t4
    la cc_vars t0
    sub t0 s4 t6
    srli 2 t6 t6
    la cxm_ind t0
    add t0 t6 t6
    ld 0 t6 t6
    sd 24 t6 t4
    ld 0 t1 t5
    sd 0 t5 t4
ID9:
    leave2
", 6)
. cfn('cxmintor', "a return a0 in a function whose result is a class not trivial for calls: its first child (cxm_into) is built in the result's place; a0 kept", "
    enter2
    mv a0 s4
    la cxm_into t0
    sd 0 zero t0
    la cxm_this t0
    ld 0 t0 t0
    beqz IR9 t0
    lbu NODE_children_len s4 t0
    beqz IR9 t0
    la ccs t0
    ld CC_rty t0 s5
    mv s5 a0
    call cxmnontriv
    beqz IR9 a0
    mv s5 a0
    call inmem
    beqz IR9 a0
    call cxmsretoff
    la cxm_into t4
    sd 16 a0 t4
    li 1 t0
    sd 24 t0 t4
    sd 32 s5 t4
    lbu NODE_children_len s4 t0
    li 1 t1
    xor t0 t1 t1
    seqz t1 t1
    sd 8 t1 t4
    ld NODE_children s4 t0
    ld 0 t0 t0
    sd 0 t0 t4
IR9:
    mv s4 a0
    leave2
", 6)
. cfn('cxmintoclr', "the expression is compiled: nothing more is built in place (cxm_into); a0 kept", "
    la cxm_into t0
    sd 0 zero t0
    ret
", 6)
. cfn('cxmintoc', "a call by name a0 of result type a1, its room at a2: of the node cxm_into is (the item that call alone, its class), that place's (cxm_rdyn: through its slot); a0 the room", "
    la cxm_into t0
    ld 0 t0 t1
    beqz IC9 t1
    bne rel:IC9 t1 a0
    ld 8 t0 t1
    beqz IC9 t1
    ld 32 t0 t1
    bne rel:IC9 t1 a1
    sd 0 zero t0
    ld 24 t0 t1
    la cxm_rdyn t2
    sd 0 t1 t2
    ld 16 t0 a0
    ret
IC9:
    mv a2 a0
    ret
", 6)
. cfn('cxmrdynclr', "the call is made: its room is no other's place (cxm_rdyn); a0 kept", "
    la cxm_rdyn t0
    sd 0 zero t0
    ret
", 6)
. cfn('cxmsretd', "emits a target's hidden result register (the macro a0, s0 + t0) for the room at a1: s0 - a1, or (cxm_rdyn) the address that slot holds, the arguments' registers kept", "
    enter2
    mv a0 s4
    mv a1 s5
    la cxm_rdyn t0
    ld 0 t0 t0
    bnez SD1 t0
    neg s5 a0
    li R_t0 a1
    call li
    j SD8
SD1:
    la cc_push a0
    call seq
    mv s5 a0
    li 1 a1
    call cxmeaddr
    la cc_push a0
    call seq
    li 0 a0
    li R_a0 a1
    call li
    la cc_add_s0 a0
    call seq
    la cc_pop_t0 a0
    call seq
    la cc_sub_t0 a0
    call seq
    la cc_pop_t0 a0
    call seq
    la cc_push a0
    call seq
    li 0 a0
    li R_a0 a1
    call li
    la cc_add_t0 a0
    call seq
    la cc_pop_t0 a0
    call seq
SD8:
    mv s4 a0
    call seq
    leave2
", 6)
. cfn('cxmrdload', "a call's result in memory, its room's address s0 - room emitted: of a room that is another's place (cxm_rdyn), the address its slot holds", "
    enter1
    la cxm_rdyn t0
    ld 0 t0 t0
    beqz RL9 t0
    li TY_LONG a0
    call load
RL9:
    leave1
", 6)
. cfn('cxmlitnode', "complits of the node a0: the class value's node (cxm_vnode's, a variant's) noted for cxmlitroom (cxm_litnode)", "
    la cxm_vnode t0
    ld 0 t0 t1
    beqz LN1 t1
    mv t1 a0
LN1:
    la cxm_litnode t0
    sd 0 a0 t0
    ret
", 6)
. cfn('cxmlitroom', "a class value of type a3 in the room at a0, its arguments to a1, the item's end a2: emits this, the room's address, or of the node cxm_into is (its class, the item's whole) that place's, zeroed; a0 the room, a1 1 if that place", "
    enter5
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    la cxm_into t4
    ld 0 t4 t1
    beqz LR8 t1
    la cxm_litnode t0
    ld 0 t0 t0
    bne rel:LR8 t0 t1
    bne rel:LR8 s5 s6
    ld 32 t4 t1
    bne rel:LR8 t1 s7
    sd 0 zero t4
    ld 16 t4 a0
    ld 24 t4 a1
    call cxmeaddr
    la cc_push a0
    call seq
    la cc_pop_t0 a0
    call seq
    mv s7 a0
    call tsize
    call zerosz
    la cxm_into t4
    ld 16 t4 a0
    ld 24 t4 a1
    call cxmeaddr
    la cxm_into t4
    ld 16 t4 a0
    li 1 a1
    leave5
LR8:
    neg s4 a0
    li R_a0 a1
    call li
    la cc_add_s0 a0
    call seq
    mv s4 a0
    li 0 a1
    leave5
", 6)
. cfn('cxmlitn', "the arguments a class's constructor a0 (its definition) takes: its parameters but this", "
    enter3
    mv a0 s4
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    ld NODE_children s4 a0
    lbu NODE_children_len s4 t0
    slli 3 t0 t0
    add t0 a0 s5
    mv s5 a1
    call tlskip
    call typerun
    mv a1 a0
    sub a0 s5 a1
    srli 3 a1 a1
    call nparams
    addi -1 a0 s6
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
    mv s6 a0
    leave3
", 6)
. cfn('cxmlitk', "items' litk of the node a0: in C++ a class value's (a struct with a constructor, or a variant's name, Fd int) items after it are its constructor's arguments (cxmlitn), not its fields", "
    enter8
    mv a0 s4
    call litk
    mv a0 s5
    la cxm_this t0
    ld 0 t0 t0
    beqz KK9 t0
    la cxm_vnode t0
    ld 0 t0 s9
    sd 0 zero t0
    li -1 t0
    beq rel:KK3 t0 s5
    bltz KK8 s5
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    mv s4 a2
    call cxcfind
    beqz KK8 a0
    call struct
    li 0 a1
    call cxmsfind
    beqz KK8 a0
    call cxmlitn
    mv a0 s5
    j KK8
KK3:
    lbu NODE_children_len s4 t0
    bnez KK8 t0
    lbu NODE_content_len s4 s6
    ld NODE_content s4 s7
    li 1 s8
KK4:
    bgeu rel:KK8 s6 s8
    add s7 s8 t0
    lbu 0 t0 t1
    li 32 t2
    bne rel:KK5 t2 t1
    mv s7 a0
    mv s8 a1
    mv s4 a2
    call cxmvfind
    beqz KK5 a0
    call cxmlitn
    mv a0 s5
    j KK8
KK5:
    addi 1 s8 s8
    j KK4
KK8:
    la cxm_vnode t0
    sd 0 s9 t0
KK9:
    mv s5 a0
    leave8
", 6)
. cfn('cxmlitaddr', "complits' value: emits the address of its room at a0, or (a1 2, cxmlitroom took the place) of cxm_into's place", "
    enter1
    li 2 t0
    beq rel:LA1 t0 a1
    li 0 a1
    call cxmeaddr
    leave1
LA1:
    la cxm_into t4
    ld 16 t4 a0
    ld 24 t4 a1
    call cxmeaddr
    leave1
", 6);
{
    my ($f, $e) = find(\$t, 'cc/cxmsfind');
    substr($t, $f, 0) = $p;
}

# decl, a local of a struct: after its zeroing the named return value; its
# one item built in place
edit(\$t, 'decl', asm(10, "
    call tsize
    call zerosz
    beqz L9 s8
") => asm(10, "
    call tsize
    call zerosz
    mv s4 a0
    mv s9 a1
    mv s7 a2
    mv s5 a3
    mv s6 a4
    call cxmnrv
    beqz L9 s8
"), asm(10, "
    sd 0 t1 sp
    li 1 a0
    call expr
    ld 0 sp a0
    addi 16 sp sp
    mv s7 a1
    call cxmdeclk
") => asm(10, "
    sd 0 t1 sp
    mv s9 a0
    mv s7 a1
    call cxmintod
    li 1 a0
    call expr
    call cxmintoclr
    ld 0 sp a0
    addi 16 sp sp
    mv s7 a1
    call cxmdeclk
"));
# a return's value built in the result's place (stmt, and primary's)
edit(\$t, 'stmt', asm(10, "
    ld 0 t0 s5
    call exprof
    mv s5 a0
    call cxmretk
") => asm(10, "
    ld 0 t0 s5
    call cxmintor
    call exprof
    call cxmintoclr
    mv s5 a0
    call cxmretk
"));
edit(\$t, 'primary', asm(10, "
    mv s4 a0
    call exprof
    mv s5 a0
    call cxmretk
") => asm(10, "
    mv s4 a0
    call cxmintor
    call exprof
    call cxmintoclr
    mv s5 a0
    call cxmretk
"));
# vaddrt0 of a marked variable: the address its slot holds
edit(\$t, 'vaddrt0', "        V9:\n          leave1\n" => "        V9:\n" . asm(10, "
    mv s4 a0
    call cxmvt0ind
    leave1
"));
# call: the room the place's (cxmintoc), no other's after abicall
edit(\$t, 'cc/call', "        LA:\n" . asm(10, "
    mv s5 a0
    call isvafn
") => "        LA:\n" . asm(10, "
    mv s4 a0
    mv s6 a1
    mv s8 a2
    call cxmintoc
    mv a0 s8
    mv s5 a0
    call isvafn
"), "        LC:\n" . asm(10, "
    mv s6 a5
    call abicall
") => "        LC:\n" . asm(10, "
    mv s6 a5
    call abicall
    call cxmrdynclr
"));
# each target's hidden result register, and the result's address
for my $f (['rvcall', 'rvn_sret'], ['x64call', 'x64n_rdi'], ['a64call', 'a64n_x8']) {
    my ($n, $m) = @$f;
    edit(\$t, $n, "        L101:\n" . asm(10, "
    neg s6 a0
    li R_t0 a1
    call li
    la $m a0
    call seq
") => "        L101:\n" . asm(10, "
    la $m a0
    mv s6 a1
    call cxmsretd
"));
}
edit(\$t, 'abicall', asm(10, "
    la cc_add_s0 a0
    call seq
") . "        L10:\n" => asm(10, "
    la cc_add_s0 a0
    call seq
    call cxmrdload
") . "        L10:\n");
for my $n ('rvres', 'x64res', 'a64res') {
    edit(\$t, $n, "        L31:\n" . asm(10, "
    neg s6 a0
    li R_a0 a1
    call li
    la cc_add_s0 a0
    call seq
    leave8
") => "        L31:\n" . asm(10, "
    neg s6 a0
    li R_a0 a1
    call li
    la cc_add_s0 a0
    call seq
    call cxmrdload
    leave8
"));
}
edit(\$t, 'abires', asm(10, "
    la cc_add_s0 a0
    call seq
    leave5
") . "        L6:\n" => asm(10, "
    la cc_add_s0 a0
    call seq
    call cxmrdload
    leave5
") . "        L6:\n");
# items: a class value's arguments are its items (cxmlitk)
edit(\$t, 'items', asm(10, "
    ld 0 s4 a0
    call litk
") => asm(10, "
    ld 0 s4 a0
    call cxmlitk
"));
# complits: the class value's node noted; its room or the place (cxmlitaddr)
edit(\$t, 'complits', asm(8, "
    mv s5 a0
    mv s6 a1
    call cxmlit
    bnez CX a0
") => asm(8, "
    mv s4 a0
    call cxmlitnode
    mv s5 a0
    mv s6 a1
    call cxmlit
    mv a0 s7
    bnez CX a0
"), "        CX:\n" . asm(8, "
    neg s6 a0
    li R_a0 a1
    call li
    la cc_add_s0 a0
    call seq
") => "        CX:\n" . asm(8, "
    mv s6 a0
    mv s7 a1
    call cxmlitaddr
"));
# cxmlit: this, the room's or the place's (cxmlitroom), its destructor pushed there
edit(\$t, 'cxmlit', "        LT3:\n" . asm(10, "
    neg s5 a0
    li R_a0 a1
    call li
    la cc_add_s0 a0
    call seq
") => "        LT3:\n" . asm(10, "
    mv s5 a0
    mv s11 a1
    mv s10 a2
    mv s4 a3
    call cxmlitroom
    mv a0 s10
    mv a1 s9
"), asm(10, "
    call cxmcall
    mv s5 a0
    mv s4 a1
    call cxmtpush
    li 1 a0
") => asm(10, "
    call cxmcall
    mv s10 a0
    mv s4 a1
    call cxmtpush
    li 1 a0
    add a0 s9 a0
"));
save();

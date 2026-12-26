# cxxnew.pl: C++'s new and delete expressions as the user chose them (lane
# A-cxx, Q10 "b" of 2026-12-16, FINAL), after cxxnrv.pl. csema writes a new
# or delete expression as a node of its own word, and ttpc makes its calls:
#
#   new / Buf int / 7         operator new (the size), then Buf (int) built
#                             there (a variant's name, or the class's name
#                             and its constructor's arguments); of a C type
#                             (new / int / 5) the value stored there, none
#                             without one; its value the object's address
#   new array / Buf / 3 / Buf int / 1 / Buf int / 2
#                             operator new[] (count * size, and the count's
#                             cookie for a class with a destructor: 8 bytes
#                             before the array, holding the count on
#                             riscv64, x86_64 and aarch64, the element's
#                             size then the count, 4 bytes each, on arm);
#                             the items built first to last as class values
#                             (or stored, of a C type), the rest by the
#                             default constructor (zeroed, of a C type with
#                             items); its value the first element's address
#   new in / place / Buf int / 9
#                             nothing allocated: built at the address place
#   delete / b                nothing where b is 0; else b's destructor, then
#                             operator delete (b)
#   delete array / a          nothing where a is 0; else its destructors
#                             last to first (the count read from the
#                             cookie), then operator delete[] (the cookie's
#                             address, or a without one)
#
# The operator function called (cxnop): the class's own, flat on the page by
# its full name (Pool::operator new, the user's (a)), where the page has it;
# else operator new, operator new[], operator delete, operator delete[] (the
# program's own replacement, else the C++ runtime's that csema writes).
# primary compiles a node of these words that names nothing else (no
# variable, no function: before cxmvlit); its values live in a room of the
# statement's frame area (3 slots: the address, the count, the index) that
# tscan keeps for it (cxnroom, after cxmvtsz). A C program has no such node
# (it would name nothing and stop ttpc), so C is as before.
# Tests: src/cxx tests/m1/newdelete (ff-check on 4 targets, -O too).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . join('', map { ' ' x ($ind + 4) . "$_\n" } split /\n/, $text);
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}

# ---- the texts: the words, the operator functions' names, the messages
my @words = (['new', 'new'], ['newa', 'new array'], ['newin', 'new in'], ['del', 'delete'],
    ['dela', 'delete array'], ['on', 'operator new'], ['ona', 'operator new[]'],
    ['od', 'operator delete'], ['oda', 'operator delete[]'], ['cc', '::'],
    ['mform', 'ttpc: not yet: this new or delete:\x20'],
    ['mop', 'ttpc: no operator function for:\x20']);
my (%off, %len);
my ($o, $data) = (0, "      cxn_s:\n");
for my $w (@words) {
    (my $plain = $w->[1]) =~ s/\\x20/ /g;
    (my $text = $w->[1]) =~ s/:/\\x3a/g;
    $off{$w->[0]} = $o; $len{$w->[0]} = length $plain; $o += length $plain;
    $data .= "        ascii\n          $text\n";
}
$data .= "      align\n        8\n";
sub str { my ($w, $r, $l) = @_; "la cxn_s $r\naddi $off{$w} $r $r\nli $len{$w} $l\n" }
sub die_msg { my ($m, $node) = @_; "la cxn_s a1\naddi $off{$m} a1 a1\nli $len{$m} a2\nld NODE_content $node a3\nlbu NODE_content_len $node a4\ncall die_name\n" }
sub is { my ($w, $n) = @_; "mv $n a0\n" . str($w, 'a1', 'a2') . "call is_named\n" }

my $p = cfn('cxnkind', "a node a0 of a new or delete word (at least one child): 1 new, 2 new array, 3 new in, 4 delete, 5 delete array; else 0", "
    enter2
    mv a0 s4
    li 0 s5
    lbu NODE_children_len s4 t0
    beqz NK9 t0
    li 1 s5
" . is('new', 's4') . "
    bnez NK9 a0
    li 2 s5
" . is('newa', 's4') . "
    bnez NK9 a0
    li 3 s5
" . is('newin', 's4') . "
    bnez NK9 a0
    li 4 s5
" . is('del', 's4') . "
    bnez NK9 a0
    li 5 s5
" . is('dela', 's4') . "
    bnez NK9 a0
    li 0 s5
NK9:
    mv s5 a0
    leave2
", 6)
. cfn('cxnroom', "the room tscan keeps for the node a0 that names nothing: of a new or delete word (cxnkind) that names no variable either, 3 slots; else 0", "
    enter1
    mv a0 s4
    call cxnkind
    beqz NR9 a0
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    call vfind
    bnez NR0 a0
    call slot
    li 3 t0
    mul t0 a0 a0
    leave1
NR0:
    li 0 a0
NR9:
    leave1
", 6)
. cfn('cxntake', "a new or delete's room, as tscan kept it: a0 its offset (its slots at s0 - a0 up)", "
    enter1
    call slot
    li 3 t0
    mul t0 a0 a0
    la ccs t0
    ld CC_tnext t0 t1
    add a0 t1 t1
    sd CC_tnext t1 t0
    mv t1 a0
    leave1
", 6)
. cfn('cxnoff', "the offset of slot a1 of the room at offset a0", "
    enter2
    mv a0 s4
    mv a1 s5
    call slot
    mul a0 s5 t0
    sub t0 s4 a0
    leave2
", 6)
. cfn('cxnld', "emits a0 = slot a1 of the room at offset a0 (a word)", "
    enter1
    call cxnoff
    li 1 a1
    call cxmeaddr
    leave1
", 6)
. cfn('cxnst', "emits slot a1 of the room at offset a0 = a0 (a word), a0 kept", "
    enter1
    call cxnoff
    neg a0 a0
    li R_t0 a1
    call li
    la cc_add_t0_s0 a0
    call seq
    li TY_LONG a0
    call store
    leave1
", 6)
. cfn('cxnaddk', "emits a0 += a0 (a number)", "
    enter1
    beqz NA9 a0
    li R_t1 a1
    call li
    la cc_add_t1 a0
    call seq
NA9:
    leave1
", 6)
. cfn('cxnmulk', "emits a0 *= a0 (a number)", "
    enter1
    li R_t1 a1
    call li
    la cc_mul_a0_t1 a0
    call seq
    leave1
", 6)
. cfn('cxnelem', "emits a0 = the address of element a1 (a number) of size a2 of the array whose address slot 0 of the room at offset a0 holds", "
    enter2
    mul a1 a2 s4
    li 0 a1
    call cxnld
    mv s4 a0
    call cxnaddk
    leave2
", 6)
. cfn('cxnexpr', "emits the expression of the siblings a0 up to a1 (CC_cur there after)", "
    enter1
    la ccs t0
    ld CC_end t0 s4
    sd CC_cur a0 t0
    sd CC_end a1 t0
    li 1 a0
    call expr
    la ccs t0
    sd CC_end s4 t0
    leave1
", 6)
. cfn('cxnitem', "the end of a1 items (items) of the siblings a0 up to a2", "
    enter5
    mv a0 s4
    mv a1 s6
    mv a2 s5
    mv s4 s7
NI1:
    bgeu rel:NI9 s5 s7
    addi 8 s7 a1
    mv s4 a0
    call items
    bltu rel:NI9 a0 s6
    addi 8 s7 s7
    j NI1
NI9:
    mv s7 a0
    leave5
", 6)
. cfn('cxnconv', "emits V converted to the type a0 (V's type a0 then)", "
    enter1
    mv a0 s4
    call getty
    mv s4 a1
    call fcvt
    mv s4 a0
    call narrow
    mv s4 a0
    call setty
    leave1
", 6)
. cfn('cxnstore', "emits *t0 = V, a value of the type a0: stored, or copied where the type keeps its values in memory (a double on arm: V its address), as C's = does", "
    enter1
    mv a0 s4
    call inmem
    mv a0 t0
    mv s4 a0
    bnez L1 t0
    call store
    leave1
L1:
    call copytype
    leave1
", 6)
. cfn('cxnptr', "V's type set to an address of the type a0", "
    enter1
    mv a0 a1
    li TY_ADDRESS a0
    li 0 a2
    call newtype
    call setty
    leave1
", 6)
. cfn('cxntype', "a new's object, the siblings a0 up to a1 (the node a2 its expression): a constructor's variant (Buf int, then its arguments) or a type run (then a constructor's arguments, or a C type's value):\na0 the type (-1 if none), a1 its constructor (0 if none), a2 where the arguments or the value start", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    bgeu rel:NT8 s5 s4
    ld 0 s4 s7
    lbu NODE_children_len s7 t0
    bnez NT5 t0
    lbu NODE_content_len s7 s8
    ld NODE_content s7 s9
    li 1 s10
NT1:
    bgeu rel:NT5 s8 s10
    add s9 s10 t0
    lbu 0 t0 t1
    li 32 t2
    bne rel:NT3 t2 t1
    mv s9 a0
    mv s10 a1
    mv s7 a2
    call cxmvfind
    beqz NT3 a0
    mv a0 s11
    mv s9 a0
    mv s10 a1
    mv s7 a2
    call cfind
    beqz NT8 a0
    call struct
    bltz NT8 a0
    mv s11 a1
    addi 8 s4 a2
    leave8
NT3:
    addi 1 s10 s10
    j NT1
NT5:
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    mv s4 a0
    mv s5 a1
    call typerun
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
    bltz NT8 a0
    mv a0 s8
    mv a1 s9
    li 0 s11
    mv s8 a0
    call isstruct
    beqz NT6 a0
    mv s8 a0
    li 0 a1
    call cxmsfind
    mv a0 s11
NT6:
    mv s8 a0
    mv s11 a1
    mv s9 a2
    leave8
NT8:
    li -1 a0
    li 0 a1
    mv s4 a2
    leave8
", 6)
. cfn('cxnop', "the operator function a new or delete of the type a0 calls (a1: 0 new, 1 new[], 2 delete, 3 delete[]; a2 the node): a struct's own (S::operator new), else the page's operator new", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
" . str('on', 's7', 's8') . "
    li 1 t0
    bne rel:NO1 t0 s5
" . str('ona', 's7', 's8') . "
NO1:
    li 2 t0
    bne rel:NO2 t0 s5
" . str('od', 's7', 's8') . "
NO2:
    li 3 t0
    bne rel:NO3 t0 s5
" . str('oda', 's7', 's8') . "
NO3:
    lui TY_REC t0
    bgeu rel:NO7 s4 t0
    mv s4 a0
    call isstruct
    beqz NO7 a0
    ld TY_base s4 t0
    lbu NODE_content_len t0 s9
    addi -1 s9 s9
    ld NODE_content t0 s10
    addi 2 s9 s11
    add s8 s11 s11
    li 255 t0
    bltu rel:NO7 s11 t0
    addi -256 sp sp
    mv sp t5
    mv s10 t4
    mv s9 t1
NO4:
    beqz NO5 t1
    lbu 0 t4 t6
    sb 0 t6 t5
    addi 1 t4 t4
    addi 1 t5 t5
    addi -1 t1 t1
    j NO4
NO5:
    li 58 t6
    sb 0 t6 t5
    sb 1 t6 t5
    addi 2 t5 t5
    mv s7 t4
    mv s8 t1
NO6:
    beqz NO8 t1
    lbu 0 t4 t6
    sb 0 t6 t5
    addi 1 t4 t4
    addi 1 t5 t5
    addi -1 t1 t1
    j NO6
NO8:
    mv sp a0
    mv s11 a1
    mv s6 a2
    call cxnfind
    addi 256 sp sp
    bnez NO9 a0
NO7:
    mv s7 a0
    mv s8 a1
    mv s6 a2
    call cxnfind
    bnez NO9 a0
    addi -64 sp sp
    sd NODE_content s7 sp
    sb NODE_content_len s8 sp
" . die_msg('mop', 'sp') . "
NO9:
    leave8
", 6)
. cfn('cxnfind', "the function named a0 (a1 bytes) of the page (a2 the node it is for): its definition, else 0", "
    enter3
    mv a0 s4
    mv a1 s5
    call cfind
    beqz NF9 a0
    mv a0 s6
    lbu NODE_content_len a0 t0
    addi -1 t0 t0
    bne rel:NF8 t0 s5
    ld NODE_content a0 a0
    mv s5 a1
    mv s4 a2
    mv s5 a3
    call streq
    beqz NF8 a0
    mv s6 a0
NF9:
    leave3
NF8:
    li 0 a0
    leave3
", 6)
. cfn('cxncall', "emits a call of the function a0 whose one argument is V, of the type a1", "
    enter1
    mv a0 s4
    mv a1 a0
    call setty
    addi -64 sp sp
    sd 0 zero sp
    sd 8 zero sp
    sd 16 zero sp
    sd 24 zero sp
    sd 32 zero sp
    sd 40 zero sp
    sd 48 zero sp
    sd 56 zero sp
    sd NODE_children sp sp
    ld NODE_content s4 t1
    sd NODE_content t1 sp
    lbu NODE_content_len s4 t1
    addi -1 t1 t1
    sb NODE_content_len t1 sp
    la cxm_arg t0
    li 1 t1
    sd 0 t1 t0
    mv sp a0
    mv s4 a1
    call call
    addi 64 sp sp
    leave1
", 6)
. cfn('cxnctor', "emits the constructor a1 of the struct type a0 called on the object at V, its arguments the siblings a2 up to a3", "
    enter1
    la ccs t0
    sd CC_cur a2 t0
    mv a3 a4
    li 0 a2
    li 0 a3
    call cxmcall
    leave1
", 6)
. cfn('cxnnew', "new (a2 0) or new in (a2 1) of the node a0, its children the siblings, its room at offset a1: emits the object made and built, V its address", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    la ccs t0
    ld CC_cur t0 s7
    ld CC_end t0 s8
    beqz NN1 s6
    mv s7 a0
    li 1 a1
    mv s8 a2
    call cxnitem
    mv a0 s9
    mv s7 a0
    mv s9 a1
    call cxnexpr
    mv s5 a0
    li 0 a1
    call cxnst
    mv s9 s7
NN1:
    mv s7 a0
    mv s8 a1
    mv s4 a2
    call cxntype
    bltz NNX a0
    mv a0 s9
    mv a1 s10
    mv a2 s11
    bnez NN2 s6
    mv s9 a0
    call tsize
    li R_a0 a1
    call li
    mv s9 a0
    li 0 a1
    mv s4 a2
    call cxnop
    li TY_U64 a1
    call cxncall
    mv s5 a0
    li 0 a1
    call cxnst
NN2:
    beqz NN3 s10
    mv s9 a0
    mv s10 a1
    mv s11 a2
    mv s8 a3
    call cxnctor
    j NN8
NN3:
    bgeu rel:NN8 s8 s11
    mv s9 a0
    call isstruct
    bnez NNX a0
    mv s5 a0
    li 0 a1
    call cxnld
    call push
    mv s11 a0
    mv s8 a1
    call cxnexpr
    mv s9 a0
    call cxnconv
    call popt0
    mv s9 a0
    call cxnstore
NN8:
    mv s5 a0
    li 0 a1
    call cxnld
    mv s9 a0
    call cxnptr
    la ccs t0
    sd CC_cur s8 t0
    leave8
NNX:
" . die_msg('mform', 's4') . "
", 6)
. cfn('cxnarr', "new array of the node a0, its children the siblings, its room at offset a1: emits the array made (its cookie: cxncookie) and its elements built (cxnelems), V its first element's address", "
    enter8
    mv a0 s4
    mv a1 s5
    la ccs t0
    ld CC_cur t0 s7
    ld CC_end t0 s8
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    mv s7 a0
    mv s8 a1
    call typerun
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
    bltz NAX a0
    mv a0 s9
    mv a1 s10
    mv s10 a0
    li 1 a1
    mv s8 a2
    call cxnitem
    mv a0 s11
    mv s10 a0
    mv s11 a1
    call cxnexpr
    li TY_U64 a0
    call cxnconv
    mv s5 a0
    li 1 a1
    call cxnst
    mv s9 a0
    call tsize
    call cxnmulk
    li 0 s6
    mv s9 a0
    call isstruct
    beqz NA1 a0
    mv s9 a0
    li 1 a1
    call cxmsfind
    mv a0 s6
NA1:
    beqz NA2 s6
    li 8 a0
    call cxnaddk
NA2:
    mv s9 a0
    li 1 a1
    mv s4 a2
    call cxnop
    li TY_U64 a1
    call cxncall
    mv s5 a0
    li 0 a1
    call cxnst
    beqz NA4 s6
    mv s5 a0
    mv s9 a1
    call cxncookie
NA4:
    mv s9 a0
    mv s5 a1
    mv s11 a2
    mv s8 a3
    mv s4 a4
    call cxnelems
    mv s5 a0
    li 0 a1
    call cxnld
    mv s9 a0
    call cxnptr
    la ccs t0
    sd CC_cur s8 t0
    leave8
NAX:
" . die_msg('mform', 's4') . "
", 6)
. cfn('cxncookie', "emits the cookie of a new array whose room is at offset a0 (slot 0 the memory's address, slot 1 the count) of elements of the type a1: the count in 8 bytes (arm: the element's size, then the count, 4 bytes each);\nslot 0 then the first element's address, 8 bytes on", "
    enter2
    mv a0 s4
    mv a1 s5
    la targ_abi t0
    ld 0 t0 t0
    li 1 t1
    bne rel:NC1 t1 t0
    mv s4 a0
    li 0 a1
    call cxnld
    call push
    mv s5 a0
    call tsize
    li R_a0 a1
    call li
    call popt0
    li TY_LONG a0
    call store
    mv s4 a0
    li 0 a1
    call cxnld
    li 4 a0
    call cxnaddk
    j NC2
NC1:
    mv s4 a0
    li 0 a1
    call cxnld
NC2:
    call push
    mv s4 a0
    li 1 a1
    call cxnld
    call popt0
    li TY_LONG a0
    call store
    mv s4 a0
    li 0 a1
    call cxnld
    li 8 a0
    call cxnaddk
    mv s4 a0
    li 0 a1
    call cxnst
    leave2
", 6)
. cfn('cxnelems', "emits a new array's elements of the type a0 built (its room at offset a1: slot 0 the first's address, slot 1 the count), the items the siblings a2 up to a3 (a4 the node):\neach item first to last (a class value, or a C type's value), the rest by the default constructor (a C type with items: each stored 0)", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    mv a4 s8
    li 0 s10
    mv s4 a0
    call tsize
    mv a0 s9
    mv s4 a0
    call isstruct
    mv a0 s11
NE1:
    bgeu rel:NE5 s7 s6
    beqz NE3 s11
    mv s6 a0
    mv s7 a1
    mv s8 a2
    call cxntype
    beqz NEX a1
    addi -32 sp sp
    sd 0 a1 sp
    sd 8 a2 sp
    mv a1 a0
    call cxmlitn
    mv a0 a1
    ld 8 sp a0
    mv s7 a2
    call cxnitem
    sd 16 a0 sp
    mv s5 a0
    mv s10 a1
    mv s9 a2
    call cxnelem
    mv s4 a0
    ld 0 sp a1
    ld 8 sp a2
    ld 16 sp a3
    call cxnctor
    ld 16 sp s6
    addi 32 sp sp
    j NE4
NE3:
    mv s6 a0
    li 1 a1
    mv s7 a2
    call cxnitem
    addi -16 sp sp
    sd 0 a0 sp
    mv s5 a0
    mv s10 a1
    mv s9 a2
    call cxnelem
    call push
    mv s6 a0
    ld 0 sp a1
    call cxnexpr
    mv s4 a0
    call cxnconv
    call popt0
    mv s4 a0
    call cxnstore
    ld 0 sp s6
    addi 16 sp sp
NE4:
    addi 1 s10 s10
    j NE1
NE5:
    li 0 s6
    beqz NE6 s11
    mv s4 a0
    li 0 a1
    call cxmsfind
    beqz NE9 a0
    mv a0 s11
    call cxmlitn
    bnez NE9 a0
    j NE7
NE6:
    beqz NE9 s10
    li 1 s6
NE7:
    mv s10 a0
    li R_a0 a1
    call li
    mv s5 a0
    li 2 a1
    call cxnst
    call newlabel
    mv a0 s10
    call newlabel
    mv a0 s8
    mv s10 a0
    call osmark
    mv s10 a0
    call label
    call syncsp
    mv s5 a0
    li 1 a1
    call cxnld
    call push
    mv s5 a0
    li 2 a1
    call cxnld
    call popt0
    la cc_sub_t0 a0
    call seq
    li TY_LONG a0
    call setty
    mv s8 a0
    call jzv
    mv s5 a0
    li 2 a1
    call cxnld
    mv s9 a0
    call cxnmulk
    call push
    mv s5 a0
    li 0 a1
    call cxnld
    call popt0
    la cc_add_t0 a0
    call seq
    bnez NE8 s6
    la ccs t0
    ld CC_cur t0 a3
    mv a3 a2
    mv s4 a0
    mv s11 a1
    call cxnctor
    j NE10
NE8:
    call push
    li 0 a0
    li R_a0 a1
    call li
    li TY_INT a0
    call setty
    mv s4 a0
    call cxnconv
    call popt0
    mv s4 a0
    call cxnstore
NE10:
    mv s5 a0
    li 2 a1
    call cxnld
    li 1 a0
    call cxnaddk
    mv s5 a0
    li 2 a1
    call cxnst
    mv s10 a0
    call jump
    mv s8 a0
    call label
    call syncsp
NE9:
    la ccs t0
    sd CC_cur s7 t0
    leave8
NEX:
" . die_msg('mform', 's8') . "
", 6)
. cfn('cxndel', "delete (a2 0) or delete array (a2 1) of the node a0, its children the siblings, its room at offset a1: emits nothing where the address is 0, else the destructor(s) and the operator delete's call", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    la ccs t0
    ld CC_cur t0 s7
    ld CC_end t0 s8
    mv s7 a0
    mv s8 a1
    call cxnexpr
    call getty
    call tbase
    bltz NDX a0
    mv a0 s9
    mv s5 a0
    li 0 a1
    call cxnst
    li TY_LONG a0
    call setty
    call newlabel
    mv a0 s10
    call jzv
    li 0 s11
    mv s9 a0
    call isstruct
    beqz ND1 a0
    mv s9 a0
    li 1 a1
    call cxmsfind
    mv a0 s11
ND1:
    bnez ND3 s6
    beqz ND2 s11
    mv s5 a0
    li 0 a1
    call cxnld
    mv s9 a0
    mv s11 a1
    mv s8 a2
    mv s8 a3
    call cxnctor
ND2:
    mv s5 a0
    li 0 a1
    call cxnld
    mv s9 a0
    li 2 a1
    mv s4 a2
    call cxnop
    mv a0 s7
    mv s9 a0
    call cxnptr
    call getty
    mv a0 a1
    mv s7 a0
    call cxncall
    j ND8
ND3:
    beqz ND6 s11
    mv s5 a0
    li 0 a1
    call cxnld
    li -8 a0
    la targ_abi t0
    ld 0 t0 t0
    li 1 t1
    bne rel:ND4 t1 t0
    li -4 a0
ND4:
    call cxnaddk
    li TY_LONG a0
    call load
    mv s5 a0
    li 2 a1
    call cxnst
    call newlabel
    mv a0 s6
    call newlabel
    mv a0 s7
    mv s6 a0
    call osmark
    mv s6 a0
    call label
    call syncsp
    mv s5 a0
    li 2 a1
    call cxnld
    li TY_LONG a0
    call setty
    mv s7 a0
    call jzv
    mv s5 a0
    li 2 a1
    call cxnld
    li -1 a0
    call cxnaddk
    mv s5 a0
    li 2 a1
    call cxnst
    mv s9 a0
    call tsize
    call cxnmulk
    call push
    mv s5 a0
    li 0 a1
    call cxnld
    call popt0
    la cc_add_t0 a0
    call seq
    mv s9 a0
    mv s11 a1
    mv s8 a2
    mv s8 a3
    call cxnctor
    mv s6 a0
    call jump
    mv s7 a0
    call label
    call syncsp
    mv s5 a0
    li 0 a1
    call cxnld
    li -8 a0
    call cxnaddk
    j ND7
ND6:
    mv s5 a0
    li 0 a1
    call cxnld
ND7:
    mv s9 a0
    li 3 a1
    mv s4 a2
    call cxnop
    mv a0 s7
    mv s9 a0
    call cxnptr
    call getty
    mv a0 a1
    mv s7 a0
    call cxncall
ND8:
    mv s10 a0
    call label
    call syncsp
    li TY_LONG a0
    call setty
    la ccs t0
    sd CC_cur s8 t0
    leave8
NDX:
" . die_msg('mform', 's4') . "
", 6)
. cfn('cxnew', "the node a0 that names nothing else (primary): of a new or delete word (cxnkind) compiled (its children the siblings, its room taken: cxntake): 1; else 0", "
    enter8
    mv a0 s4
    call cxnkind
    beqz NW0 a0
    mv a0 s5
    mv s4 a0
    call open
    mv a0 s10
    mv a1 s11
    call cxntake
    mv a0 s6
    li 1 t0
    beq rel:NW1 t0 s5
    li 2 t0
    beq rel:NW2 t0 s5
    li 3 t0
    beq rel:NW3 t0 s5
    li 4 t0
    beq rel:NW4 t0 s5
    mv s4 a0
    mv s6 a1
    li 1 a2
    call cxndel
    j NW8
NW1:
    mv s4 a0
    mv s6 a1
    li 0 a2
    call cxnnew
    j NW8
NW2:
    mv s4 a0
    mv s6 a1
    call cxnarr
    j NW8
NW3:
    mv s4 a0
    mv s6 a1
    li 1 a2
    call cxnnew
    j NW8
NW4:
    mv s4 a0
    mv s6 a1
    li 0 a2
    call cxndel
NW8:
    call getty
    mv a0 s7
    mv s10 a0
    mv s11 a1
    call close
    mv s7 a0
    call setty
    li 1 a0
    leave8
NW0:
    li 0 a0
    leave8
", 6);
# in cc's layer 1 (its layer 4, cxmsfind's, is full)
once(\$t, "\n    2:\n", "\n$p$data    2:\n", 'cc layer 2');
# primary: a node of a new or delete word that names nothing else, before cxmvlit
edit(\$t, 'cc/primary', "          bnez\n            L16\n            a0\n          mv\n            s4\n            a0\n          call\n            cxmvlit\n" => "          bnez\n            L16\n            a0\n" . asm(10, "
    mv s4 a0
    call cxnew
    bnez L9 a0
") . "          mv\n            s4\n            a0\n          call\n            cxmvlit\n");
# tscan: its room, where cfind finds nothing (MT, after cxmvtsz)
edit(\$t, 'cc/tscan', asm(10, "
    mv s4 a0
    call cxmvtsz
    add a0 s5 s5
") => asm(10, "
    mv s4 a0
    call cxmvtsz
    add a0 s5 s5
    mv s4 a0
    call cxnroom
    add a0 s5 s5
"));
save();

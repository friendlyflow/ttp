# cxxrtti.pl: C++'s RTTI, the Itanium ABI's (lane A-cxx, batch 4 item 4, Q23:
# the user's (a) of 2027-01-01 for the words, the name and the runtime;
# the master's word array form), after cxxvcall.pl. Where the program has
# dynamic cast or typeid, csema reads the runtime's unit after the program's
# (std::type_info, __cxxabiv1's three class type_infos, __dynamic_cast) and
# writes each class that gets a type_info with its Itanium name:
#
#   S1 struct prog:
#     struct
#     typeinfo name
#       2S1
#     base
#       A
#
# ttpc takes the text as it stands (no mangler of its own). Before anything
# else of compile_page (P0, cxmmeth) it takes that child out of each class
# and notes the class, its name and its bases as written (cxtipre: before
# cxzvb moves a class's virtual bases); each vtable's RTTI word, today 0,
# becomes the class's type_info, S::typeinfo for S, in its own vtable and in
# its groups' (cxtirtti: cxvtab, cxtgroup; a construction vtable is a copy
# of C's, so C's); after the vtables (cxtipost) each noted class gets two
# static members, moved to the page as the vtable is (cxmpage):
#
#   typeinfo name for S:      static / array / char / n + 1 / the name
#   typeinfo for S:           static / array / void / * pointer / n / words:
#     : / K::vtable for K / + / 2, S::typeinfo name for S, then
#     K __class_type_info: no base
#     K __si_class_type_info: one public base, not virtual, at 0 (a dynamic
#       base, or a class with no vptr): B::typeinfo for B
#     K __vmi_class_type_info: an array of one of its own type, as the ABI
#       lays it out (an array, so that its name is its address where the
#       others' are: cxtipseudo, nested in S: cxypage moves it out before S as
#       S::__vmi_class_type_info_pseudo:, the master's of 2027-01-02):
#         typeinfo for S: / static / array / S::__vmi_class_type_info_pseudo / 1
#         S::__vmi_class_type_info_pseudo: / struct / w: array / void /
#           * pointer / 2, flags: u32, count: u32, b: array / void / * pointer /
#           2 count
#       and its item : / : / vptr / name, the flags (2 a virtual base reached
#       twice), the count, : / each base's B::typeinfo for B and its offset
#       and flags, offset << 8 | 1 virtual | 2 public: a virtual base's offset
#       the place of its vbase offset in the vtable, : / -(3 + i) / * / : /
#       cast / long / sizeof / void / * pointer, another's : / cast / long /
#       (: cast / B / * pointer / (: cast / S / * pointer / 4096)) / - / 4096,
#       then << / 8 / | / flags (ttpc folds both where the static is
#       compiled: P1 needs no word size, the target's comes in by itself)
#
# A class the runtime needs one of and has no name of (a dynamic class, a
# base, a class dynamic cast or typeid names) stops ttpc with its name. In
# the code (P2):
#
#   dynamic cast / D / * pointer, then p
#         __dynamic_cast (p, S::typeinfo for S, D::typeinfo for D, -1), S
#         p's class; to void * (dynamic cast / void / * pointer)
#         __csema_dynamic_whole (p): the whole object's address; 0 gives 0
#   typeid / T     * (cast / std::type_info / * pointer, T::typeinfo for T)
#   typeid / p / * pointer
#         * __csema_typeid (p): the type_info of the object's vtable
#
# each a call of the runtime's functions made as nodes and compiled as any
# (the operand's run found as a cast's, compiled for its end only: cxtiop,
# as cxutry; its end kept in cxti_end, not in s5: s5rec's register came
# back changed from it, found 2027-01-01). A program without the words has no typeinfo name and no
# word: nothing is made, the vtables' words stay 0, its output as before.
# Tests: src/cxx tests/m1/rtti, rttiwords, tinames, dyncast, dynconsvb (ff-check on 4
# targets), tests/m1/newnest (byte-identical without the words).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . join('', map { ' ' x ($ind + 4) . "$_\n" } split /\n/, $text);
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
sub at {
    my ($fn, $src, $new, $where) = @_;
    my ($from, $to) = find(\$t, $fn);
    my $e = substr($t, $from, $to - $from);
    my @hit;
    for my $n (4, 6, 8, 10, 12, 14, 16) {
        my $a = asm($n, $src);
        my $c = () = $e =~ /^\Q$a\E/mg;
        die "cxxrtti: $fn: $src found $c times\n" if $c > 1;
        push @hit, [$n, $a] if $c == 1;
    }
    die "cxxrtti: $fn: $src not found once\n" unless @hit == 1;
    my ($n, $a) = @{$hit[0]};
    my $b = asm($n, $new);
    my $r = $where eq 'before' ? "$b$a" : $where eq 'after' ? "$a$b" : $b;
    $e =~ s/^\Q$a\E/$r/m;
    substr($t, $from, $to - $from) = $e;
}

# ---- the texts -------------------------------------------------------------------
my @words = (['tn', 'typeinfo name'], ['tif', 'typeinfo for '], ['tinf', 'typeinfo name for '],
    ['ccti', '::typeinfo for '], ['cctn', '::typeinfo name for '], ['ccvt', '::vtable for '], ['vtf', 'vtable for '],
    ['k0', '__cxxabiv1::__class_type_info'], ['k1', '__cxxabiv1::__si_class_type_info'],
    ['k2', '__cxxabiv1::__vmi_class_type_info'], ['colon', ':'], ['plus', '+'], ['two', '2'], ['zero', '0'],
    ['shl', '<<'], ['or', '|'], ['n32', '32'], ['n8', '8'], ['n4096', '4096'], ['minus', '-'], ['static', 'static'],
    ['array', 'array'], ['void', 'void'], ['ptr', '* pointer'], ['char', 'char'], ['long', 'long'], ['cast', 'cast'],
    ['dc', '__dynamic_cast'], ['dw', '__csema_dynamic_whole'], ['dt', '__csema_typeid'], ['sti', 'std::type_info'],
    ['m1', '-1'], ['dyn', 'dynamic cast'], ['tid', 'typeid'], ['private', 'private'], ['protected', 'protected'],
    ['mnone', 'ttpc: a class without its typeinfo name (csema writes it where the program has dynamic cast or typeid):\x20'],
    ['mtab', 'ttpc: more than 16384 classes with a type_info, or 512 virtual bases in one:\x20'],
    ['mvb', 'ttpc: a virtual base that is not among its class\'s:\x20'],
    ['mmany', 'ttpc: more than 255 children in a class with its type_info:\x20'],
    ['mform', 'ttpc: not yet: this dynamic cast or typeid:\x20'],
    ['pseudoc', '__vmi_class_type_info_pseudo:'], ['ccpseudo', '::__vmi_class_type_info_pseudo'], ['fw', 'w:'],
    ['fflags', 'flags:'], ['fcount', 'count:'], ['fb', 'b:'], ['u32', 'u32'], ['struct', 'struct'], ['mul', '*'], ['sizeof', 'sizeof']);
my (%off, %len);
my ($o, $body) = (0, '');
for my $w (@words) {
    (my $plain = $w->[1]) =~ s/\\x20/ /g;
    (my $text = $w->[1]) =~ s/:/\\x3a/g;
    $text =~ s/ /\\x20/g;
    $off{$w->[0]} = $o; $len{$w->[0]} = length $plain; $o += length $plain;
    $body .= "        ascii\n          $text\n";
}
die "cxxrtti: the texts are $o bytes, over addi's 2047\n" if $o > 2047;
sub data { my ($l) = @_; "      $l:\n$body      align\n        8\n" }
# P0's table (cxti_s, in cxmmeth's group) and P2's (cxtj_s, in cc's layer 5): the same words
sub txt { my ($w, $p, $l, $s) = @_; $s //= 'cxti_s'; "la $s $p\naddi $off{$w} $p $p\nli $len{$w} $l\n" }
sub tj { my ($w, $p, $l) = @_; txt($w, $p, $l, 'cxtj_s') }
sub msg { my ($m, $node, $s) = @_; $s //= 'cxti_s'; "la $s a1\naddi $off{$m} a1 a1\nli $len{$m} a2\nld NODE_content $node a3\nlbu NODE_content_len $node a4\ncall die_name\n" }
sub mj { my ($m, $node) = @_; msg($m, $node, 'cxtj_s') }
# a leaf of the word w added to the node in the register r (P0)
sub leaf { my ($w, $r) = @_; txt($w, 'a0', 'a1') . "call cxvleaf\nmv a0 a1\nmv $r a0\ncall cxvadd\n" }
sub lj { my ($w, $r) = @_; tj($w, 'a0', 'a1') . "call cxtjleaf\nmv a0 a1\nmv $r a0\ncall cxtjadd\n" }
# a0, a1: the name of the struct node in the register r (its text without the colon)
sub sname { my ($r, $p, $l) = @_; "ld NODE_content $r $p\nlbu NODE_content_len $r $l\naddi -1 $l $l\n" }

# the words (cc_cxxwords: declared on the shared page, make decls)
once(\$t, "virtual\\x00pure\\x00\\x00\n", "virtual\\x00pure\\x00dynamic cast\\x00typeid\\x00typeinfo name\\x00\\x00\n", 'cc_cxxwords');
# dynamic cast is a cast by name (cxxcast.pl's cxckw: 12 bytes too)
at('cxckw', "li 16 t1\nbne rel:KC9 t0 t1", "li 16 t1\nbeq rel:KC1 t0 t1\nli 12 t1\nbne rel:KC9 t0 t1", 'replace');
once(\$t, "cxc_s:\n        ascii\n          static cast\\x00", "cxc_s:\n        ascii\n          dynamic cast\\x00static cast\\x00", 'cxc_s');

# ---- the tables: cxti_tab, 40 bytes a class with a type_info (its node, its name's text and length, its bases as
# written: their nodes' pointers and count); cxti_at: the class being worked (cxvcat's node for its message);
# cxti_seen: the virtual bases cxtidv has met; cxti_dia: 2 where one was met twice
once(\$t, "\n4:\n", "\n4:\n  cxti_n:\n    reserve\n      8\n  cxti_end:\n    reserve\n      8\n  cxti_done:\n    reserve\n      8\n  cxti_tab:\n    reserve\n      655360\n  cxti_at:\n    reserve\n      8\n  cxti_ns:\n    reserve\n      8\n  cxti_seen:\n    reserve\n      4096\n  cxti_dia:\n    reserve\n      8\n  cxti_st:\n    reserve\n      8\n  cxti_se:\n    reserve\n      8\n", 'layer 4');

# ---- P0: in cxmmeth's group ----------------------------------------------------
my $p0 = cfn('cxtiname', "the name csema writes into the struct a0 (typeinfo name / the name: C++'s RTTI, Q23): a0 its text, a1 its length, a2 its child's index; a0 0 where none", "
    enter5
    mv a0 s4
    lbu NODE_children_len s4 s5
    ld NODE_children s4 s6
    li 0 s7
TN1:
    bgeu rel:TN9 s5 s7
    slli 3 s7 t0
    add t0 s6 t0
    ld 0 t0 s8
    lbu NODE_children_len s8 t0
    li 1 t1
    bne rel:TN2 t1 t0
    mv s8 a0
    la cxti_s a1
    addi $off{tn} a1 a1
    li $len{tn} a2
    call cxmword
    beqz TN2 a0
    ld NODE_children s8 t0
    ld 0 t0 t1
    lbu NODE_children_len t1 t2
    bnez TN2 t2
    ld NODE_content t1 a0
    lbu NODE_content_len t1 a1
    mv s7 a2
    leave5
TN2:
    addi 1 s7 s7
    j TN1
TN9:
    li 0 a0
    leave5
", 6)
. cfn('cxtipre', "a0 a page, a layer or a struct: each struct on it, or nested in one, with its typeinfo name noted (cxtipre1)", "
    enter5
    mv a0 s4
    lbu NODE_children_len s4 s5
    ld NODE_children s4 s6
    li 0 s7
TP1:
    bgeu rel:TP9 s5 s7
    slli 3 s7 t0
    add t0 s6 t0
    ld 0 t0 s8
    mv s8 a0
    call is_layer
    bnez TP2 a0
    mv s8 a0
    call cxmisst
    beqz TP3 a0
    mv s8 a0
    call cxtipre1
TP2:
    mv s8 a0
    call cxtipre
TP3:
    addi 1 s7 s7
    j TP1
TP9:
    leave5
", 6)
. cfn('cxtipre1', "the struct a0: where it has its typeinfo name, the child taken out and the struct noted in cxti_tab with the name and its base nodes as written", "
    enter8
    mv a0 s4
    call cxtiname
    beqz TQ9 a0
    mv a0 s5
    mv a1 s6
    mv a2 s7
    mv s4 a0
    mv s7 a1
    call cxydel
    lbu NODE_children_len s4 s8
    ld NODE_children s4 s9
    li 0 s10
    li 0 s11
TQB:
    bgeu rel:TQD s8 s11
    slli 3 s11 t0
    add t0 s9 t0
    ld 0 t0 a0
    call cxtisbn
    add a0 s10 s10
    addi 1 s11 s11
    j TQB
TQD:
    slli 3 s10 a0
    addi 8 a0 a0
    call cxmptrs
    mv a0 s7
    addi -16 sp sp
    sd 0 s10 sp
    li 0 s10
    li 0 s11
TQE:
    bgeu rel:TQF s8 s11
    slli 3 s11 t0
    add t0 s9 t0
    ld 0 t0 a0
    call cxtisbn
    beqz TQE2 a0
    slli 3 s11 t0
    add t0 s9 t0
    ld 0 t0 t1
    slli 3 s10 t0
    add t0 s7 t0
    sd 0 t1 t0
    addi 1 s10 s10
TQE2:
    addi 1 s11 s11
    j TQE
TQF:
    ld 0 sp s10
    addi 16 sp sp
    la cxti_n t0
    ld 0 t0 t1
    li32 16384 t2
    bgeu rel:TQX t2 t1
    la cxti_tab t2
    li 40 t3
    mul t3 t1 t3
    add t3 t2 t2
    sd 0 s4 t2
    sd 8 s5 t2
    sd 16 s6 t2
    sd 24 s7 t2
    sd 32 s10 t2
    addi 1 t1 t1
    sd 0 t1 t0
TQ9:
    leave8
TQX:
" . msg('mtab', 's4'), 6)
. cfn('cxtifind', "the entry in cxti_tab of the struct node a0, else 0", "
    la cxti_n t0
    ld 0 t0 t1
    la cxti_tab t2
TF1:
    beqz TF8 t1
    ld 0 t2 t3
    beq rel:TF9 t3 a0
    addi 40 t2 t2
    addi -1 t1 t1
    j TF1
TF8:
    li 0 a0
    ret
TF9:
    mv t2 a0
    ret
", 6)
. cfn('cxticat', "a0 the texts a0 (a1 bytes), a2 (a3) and a4 (a5) one after the other in the trees' text, a1 its length (cxvcat's, cxti_at the node a too long one is named by)", "
    enter5
    mv a4 s4
    mv a5 s5
    la cxti_at t0
    ld 0 t0 a4
    call cxvcat
    mv s4 a2
    mv s5 a3
    la cxti_at t0
    ld 0 t0 a4
    call cxvcat
    leave5
", 6)
. cfn('cxtirtti', "a0 a new leaf, the RTTI word of the struct node a0's vtable: S::typeinfo for S where it has a type_info (cxti_tab), else 0; a dynamic class of a program with type_infos without one stops", "
    enter2
    mv a0 s4
    call cxtifind
    beqz TR1 a0
" . sname('s4', 'a0', 'a1') . txt('ccti', 'a2', 'a3') . sname('s4', 'a4', 'a5') . "
    la cxti_at t0
    sd 0 s4 t0
    call cxticat
    call cxvleaf
    leave2
TR1:
    la cxti_n t0
    ld 0 t0 t0
    bnez TRX t0
" . txt('zero', 'a0', 'a1') . "
    call cxvleaf
    leave2
TRX:
" . msg('mnone', 's4'), 6)
. cfn('cxtidyn', "1 if the struct node a0 is dynamic (its vtable for S: a child of it, cxvdyn's), else 0", "
    enter2
    mv a0 s4
" . txt('vtf', 'a0', 'a1') . sname('s4', 'a2', 'a3') . "
    mv s4 a4
    call cxvcat
    mv a1 a2
    mv a0 a1
    mv s4 a0
    call cxtchild
    beqz TD9 a0
    li 1 a0
TD9:
    leave2
", 6)
. cfn('cxtipub', "1 if the base node a0 is public (no private nor protected among its marks), else 0", "
    enter3
    mv a0 s4
    lbu NODE_children_len s4 s5
    ld NODE_children s4 s6
TW1:
    beqz TW9 s5
    ld 0 s6 a0
" . txt('private', 'a1', 'a2') . "
    call cxmword
    bnez TW8 a0
    ld 0 s6 a0
" . txt('protected', 'a1', 'a2') . "
    call cxmword
    bnez TW8 a0
    addi 8 s6 s6
    addi -1 s5 s5
    j TW1
TW8:
    li 0 a0
    leave3
TW9:
    li 1 a0
    leave3
", 6)
. cfn('cxtivbi', "the index of the virtual base named a1 (a2 bytes) among the struct node a0's virtual base nodes (cxzvb's, the order of its vbase offsets), else -1", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    lbu NODE_children_len s4 s7
    ld NODE_children s4 s8
    li 0 s9
    li 0 s10
TV1:
    bgeu rel:TV8 s7 s9
    slli 3 s9 t0
    add t0 s8 t0
    ld 0 t0 s11
    mv s11 a0
    call cxzisv
    beqz TV2 a0
    lbu NODE_children_len s11 t0
    ld NODE_children s11 t1
    slli 3 t0 t0
    add t0 t1 t1
    ld -8 t1 t1
    lbu NODE_content_len t1 a1
    bne rel:TV3 s6 a1
    ld NODE_content t1 a0
    mv s5 a2
    mv s6 a3
    call streq
    bnez TV9 a0
TV3:
    addi 1 s10 s10
TV2:
    addi 1 s9 s9
    j TV1
TV8:
    li -1 a0
    leave8
TV9:
    mv s10 a0
    leave8
", 6)
. cfn('cxtinum', "a0 a new leaf of the number a0 (signed) in decimal", "
    enter3
    mv a0 s4
    li 24 a0
    call cxmbytes
    mv a0 s5
    li 0 s6
    bgez TU1 s4
    li 45 t0
    sb 0 t0 s5
    li 1 s6
    neg s4 s4
TU1:
    addi -32 sp sp
    li 0 t1
TU2:
    li 10 t0
    remu t0 s4 t2
    addi 48 t2 t2
    add t1 sp t3
    sb 0 t2 t3
    addi 1 t1 t1
    divu t0 s4 s4
    bnez TU2 s4
TU3:
    addi -1 t1 t1
    add t1 sp t3
    lbu 0 t3 t2
    add s6 s5 t3
    sb 0 t2 t3
    addi 1 s6 s6
    bnez TU3 t1
    addi 32 sp sp
    mv s5 a0
    mv s6 a1
    call cxvleaf
    leave3
", 6)
. cfn('cxtiarr', "a0 a new node array / void / * pointer / a0 (a1 0), or array / char / a0 (a1 1)", "
    enter3
    mv a0 s4
    mv a1 s5
" . txt('array', 'a0', 'a1') . "
    li 3 a2
    call cxvnode
    mv a0 s6
    bnez TA1 s5
" . leaf('void', 's6') . leaf('ptr', 's6') . "
    j TA2
TA1:
" . leaf('char', 's6') . "
TA2:
    mv s4 a0
    call cxtinum
    mv a0 a1
    mv s6 a0
    call cxvadd
    mv s6 a0
    leave3
", 6)
. cfn('cxticast', "a0 a new node cast / X (the text a0, a1 bytes), then * pointer where a2 is 1", "
    enter5
    mv a0 s4
    mv a1 s5
    mv a2 s6
" . txt('cast', 'a0', 'a1') . "
    li 2 a2
    call cxvnode
    mv a0 s7
    mv s4 a0
    mv s5 a1
    call cxvleaf
    mv a0 a1
    mv s7 a0
    call cxvadd
    beqz TX9 s6
" . leaf('ptr', 's7') . "
TX9:
    mv s7 a0
    leave5
", 6)
. cfn('cxtibti', "a0 a new leaf B::typeinfo for B of the base node a0 (B its last child); a base without a type_info stops", "
    enter3
    mv a0 s4
    lbu NODE_children_len s4 t0
    ld NODE_children s4 t1
    slli 3 t0 t0
    add t0 t1 t1
    ld -8 t1 s5
    mv s4 a0
    call cxtbnode
    beqz TB8 a0
    call cxtifind
    beqz TB8 a0
    ld NODE_content s5 a0
    lbu NODE_content_len s5 a1
" . txt('ccti', 'a2', 'a3') . "
    ld NODE_content s5 a4
    lbu NODE_content_len s5 a5
    call cxticat
    call cxvleaf
    leave3
TB8:
" . msg('mnone', 's5'), 6)
. cfn('cxtiof', "a0 a new item, the offset and flags of the base node a1 in the struct node a0 (its __base_class_type_info's second word):
a virtual one's the place of its vbase offset, : / -(3 + i) / * / : / cast / long / sizeof / void / * pointer / << / 8 / | / flags (1, a public one's | 2:
the target's word folded where the static is compiled); another's : / offset / << / 8 / | / flags", "
    enter8
    mv a0 s4
    mv a1 s5
    mv s5 a0
    call cxtipub
    slli 1 a0 s6
    mv s5 a0
    call cxzisv
    beqz TO5 a0
    lbu NODE_children_len s5 t0
    ld NODE_children s5 t1
    slli 3 t0 t0
    add t0 t1 t1
    ld -8 t1 s7
    mv s4 a0
    ld NODE_content s7 a1
    lbu NODE_content_len s7 a2
    call cxtivbi
    bltz TO8 a0
    addi 3 a0 a0
    neg a0 a0
    call cxtinum
    mv a0 s8
" . txt('colon', 'a0', 'a1') . "
    li 7 a2
    call cxvnode
    mv a0 s9
    mv s8 a1
    mv s9 a0
    call cxvadd
" . leaf('mul', 's9') . txt('colon', 'a0', 'a1') . "
    li 2 a2
    call cxvnode
    mv a0 s10
" . txt('long', 'a0', 'a1') . "
    li 0 a2
    call cxticast
    mv a0 a1
    mv s10 a0
    call cxvadd
" . txt('sizeof', 'a0', 'a1') . "
    li 2 a2
    call cxvnode
    mv a0 s11
" . leaf('void', 's11') . leaf('ptr', 's11') . "
    mv s11 a1
    mv s10 a0
    call cxvadd
    mv s10 a1
    mv s9 a0
    call cxvadd
" . leaf('shl', 's9') . leaf('n8', 's9') . leaf('or', 's9') . "
    addi 1 s6 a0
    call cxtinum
    mv a0 a1
    mv s9 a0
    call cxvadd
    mv s9 a0
    leave8
TO5:
" . txt('colon', 'a0', 'a1') . "
    li 2 a2
    call cxvnode
    mv a0 s7
" . sname('s4', 'a0', 'a1') . "
    li 1 a2
    call cxticast
    mv a0 a1
    mv s7 a0
    call cxvadd
" . leaf('n4096', 's7') . txt('colon', 'a0', 'a1') . "
    li 2 a2
    call cxvnode
    mv a0 s8
    lbu NODE_children_len s5 t0
    ld NODE_children s5 t1
    slli 3 t0 t0
    add t0 t1 t1
    ld -8 t1 t1
    ld NODE_content t1 a0
    lbu NODE_content_len t1 a1
    li 1 a2
    call cxticast
    mv a0 a1
    mv s8 a0
    call cxvadd
    mv s7 a1
    mv s8 a0
    call cxvadd
" . txt('colon', 'a0', 'a1') . "
    li 4 a2
    call cxvnode
    mv a0 s9
" . txt('long', 'a0', 'a1') . "
    li 0 a2
    call cxticast
    mv a0 a1
    mv s9 a0
    call cxvadd
    mv s8 a1
    mv s9 a0
    call cxvadd
" . leaf('minus', 's9') . leaf('n4096', 's9') . txt('colon', 'a0', 'a1') . "
    li 5 a2
    call cxvnode
    mv a0 s10
    mv s9 a1
    mv s10 a0
    call cxvadd
" . leaf('shl', 's10') . leaf('n8', 's10') . leaf('or', 's10') . "
    mv s6 a0
    call cxtinum
    mv a0 a1
    mv s10 a0
    call cxvadd
    mv s10 a0
    leave8
TO8:
" . msg('mvb', 's7'), 6)
. cfn('cxtidia', "the __vmi flags of the struct node a0: 2 where a virtual base is reached twice in its bases as written (cxtidv), else 0", "
    enter1
    la cxti_ns t0
    sd 0 zero t0
    la cxti_dia t0
    sd 0 zero t0
    call cxtidv
    la cxti_dia t0
    ld 0 t0 a0
    leave1
", 6)
. cfn('cxtidv', "the bases of the struct node a0 as written (cxti_tab), each walked, a virtual one once: cxti_dia 2 where one comes again", "
    enter8
    mv a0 s4
    call cxtifind
    beqz TG8 a0
    ld 32 a0 s5
    ld 24 a0 s6
    li 0 s7
TG1:
    bgeu rel:TG9 s5 s7
    slli 3 s7 t0
    add t0 s6 t0
    ld 0 t0 s8
    mv s8 a0
    call cxtbnode
    mv a0 s9
    beqz TG8 s9
    mv s8 a0
    call cxzisv
    beqz TG5 a0
    la cxti_ns t0
    ld 0 t0 t1
    la cxti_seen t2
TG2:
    beqz TG3 t1
    ld 0 t2 t3
    beq rel:TG4 t3 s9
    addi 8 t2 t2
    addi -1 t1 t1
    j TG2
TG4:
    li 2 t1
    la cxti_dia t0
    sd 0 t1 t0
    j TG6
TG3:
    la cxti_ns t0
    ld 0 t0 t1
    li 512 t4
    bgeu rel:TGX t4 t1
    la cxti_seen t2
    slli 3 t1 t3
    add t3 t2 t2
    sd 0 s9 t2
    addi 1 t1 t1
    sd 0 t1 t0
TG5:
    mv s9 a0
    call cxtidv
TG6:
    addi 1 s7 s7
    j TG1
TG9:
    leave8
TG8:
" . msg('mnone', 's4') . "
TGX:
" . msg('mtab', 's4'), 6)
. cfn('cxtiempty', "1 if the struct node a0 is empty, C++'s empty class, at offset 0 as a base of a dynamic class (cxtlay's size 0): not dynamic, no data member (its children methods, deleted ones, marks, or static ones), each base not virtual and empty; else 0", "
    enter5
    mv a0 s4
    call cxtidyn
    bnez TE0 a0
    lbu NODE_children_len s4 s5
    ld NODE_children s4 s6
    li 1 s7
TE1:
    bgeu rel:TE9 s5 s7
    slli 3 s7 t0
    add t0 s6 t0
    ld 0 t0 s8
    mv s8 a0
    call cxtisbn
    beqz TE3 a0
    mv s8 a0
    call cxzisv
    bnez TE0 a0
    mv s8 a0
    call cxtbnode
    beqz TE0 a0
    call cxtiempty
    beqz TE0 a0
    j TE5
TE3:
    lbu NODE_content_len s8 t0
    beqz TE0 t0
    ld NODE_content s8 t1
    add t0 t1 t1
    lbu -1 t1 t1
    li CH_colon t2
    bne rel:TE5 t2 t1
    mv s8 a0
    call cxmdelm
    bnez TE5 a0
    mv s8 a0
    mv s4 a1
    call cxmismeth
    bnez TE5 a0
    lbu NODE_children_len s8 t0
    beqz TE0 t0
    ld NODE_children s8 t0
    ld 0 t0 a0
    lbu NODE_children_len a0 t0
    bnez TE0 t0
" . txt('static', 'a1', 'a2') . "
    call cxmword
    beqz TE0 a0
TE5:
    addi 1 s7 s7
    j TE1
TE9:
    li 1 a0
    leave5
TE0:
    li 0 a0
    leave5
", 6)
. cfn('cxtipseudo', "a0 a new leaf S::__vmi_class_type_info_pseudo, the type of __vmi's type_info of the struct node a0 with a1 bases, as the ABI lays it out:
the nested struct __vmi_class_type_info_pseudo: / struct / w: array / void / * pointer / 2, flags: u32, count: u32, b: array / void / * pointer / 2 a1 added to it
(cxypage moves it out before its struct, after cxtipost): cxtimk's fewer than 253 children leave it room", "
    enter8
    mv a0 s4
    mv a1 s5
" . txt('pseudoc', 'a0', 'a1') . "
    li 5 a2
    call cxvnode
    mv a0 s6
" . leaf('struct', 's6') . txt('fw', 'a0', 'a1') . "
    li 1 a2
    call cxvnode
    mv a0 s7
    li 2 a0
    li 0 a1
    call cxtiarr
    mv a0 a1
    mv s7 a0
    call cxvadd
    mv s7 a1
    mv s6 a0
    call cxvadd
" . txt('fflags', 'a0', 'a1') . "
    li 1 a2
    call cxvnode
    mv a0 s7
" . leaf('u32', 's7') . "
    mv s7 a1
    mv s6 a0
    call cxvadd
" . txt('fcount', 'a0', 'a1') . "
    li 1 a2
    call cxvnode
    mv a0 s7
" . leaf('u32', 's7') . "
    mv s7 a1
    mv s6 a0
    call cxvadd
" . txt('fb', 'a0', 'a1') . "
    li 1 a2
    call cxvnode
    mv a0 s7
    slli 1 s5 a0
    li 0 a1
    call cxtiarr
    mv a0 a1
    mv s7 a0
    call cxvadd
    mv s7 a1
    mv s6 a0
    call cxvadd
    mv s4 a0
    mv s6 a1
    call cxtadd
" . sname('s4', 'a0', 'a1') . txt('ccpseudo', 'a2', 'a3') . "
    li 0 a5
    call cxticat
    call cxvleaf
    leave8
", 6)
. cfn('cxtimk', "the type_info of the class of the entry a0 of cxti_tab, two new static members of its struct: typeinfo name for S (its name as csema wrote it) and typeinfo for S
(__class_type_info's or __si's words; __vmi's an array of one of its struct, cxtipseudo's, as the others an address where named: : / : / vptr / name, flags, count, : / the bases' words)", "
    enter8
    mv a0 s5
    ld 0 s5 s4
    la cxti_at t0
    sd 0 s4 t0
    lbu NODE_children_len s4 t0
    li 253 t1
    bgeu rel:TKX t1 t0
    ld 32 s5 s8
    ld 24 s5 s9
    li 0 s7
    beqz TK2 s8
    li 2 s7
    li 1 t0
    bne rel:TK2 t0 s8
    ld 0 s9 s11
    mv s11 a0
    call cxzisv
    bnez TK2 a0
    mv s11 a0
    call cxtipub
    beqz TK2 a0
    li 1 s7
    mv s11 a0
    call cxtbnode
    beqz TK2 a0
    mv a0 s10
    call cxtidyn
    bnez TK2 a0
    li 2 s7
    mv s4 a0
    call cxtidyn
    beqz TKS a0
    mv s10 a0
    call cxtiempty
    beqz TK2 a0
TKS:
    li 1 s7
TK2:
    li 2 s10
    beqz TK3 s7
    li 3 s10
    li 1 t0
    beq rel:TK3 t0 s7
    li 1 s10
TK3:
" . txt('tif', 'a0', 'a1') . sname('s4', 'a2', 'a3') . txt('colon', 'a4', 'a5') . "
    call cxticat
    addi 2 s10 a2
    call cxvnode
    mv a0 s6
" . leaf('static', 's6') . "
    li 2 t0
    beq rel:TKP t0 s7
    mv s10 a0
    li 0 a1
    call cxtiarr
    mv a0 a1
    mv s6 a0
    call cxvadd
    j TKQ
TKP:
" . txt('array', 'a0', 'a1') . "
    li 2 a2
    call cxvnode
    mv a0 s11
    mv s4 a0
    mv s8 a1
    call cxtipseudo
    mv a0 a1
    mv s11 a0
    call cxvadd
    li 1 a0
    call cxtinum
    mv a0 a1
    mv s11 a0
    call cxvadd
    mv s11 a1
    mv s6 a0
    call cxvadd
    la cxti_st t0
    sd 0 s6 t0
" . txt('colon', 'a0', 'a1') . "
    li 4 a2
    call cxvnode
    mv a0 s11
    mv s11 a1
    mv s6 a0
    call cxvadd
    la cxti_se t0
    sd 0 s11 t0
" . txt('colon', 'a0', 'a1') . "
    li 2 a2
    call cxvnode
    mv a0 s6
    mv s6 a1
    mv s11 a0
    call cxvadd
TKQ:
" . txt('colon', 'a0', 'a1') . "
    li 3 a2
    call cxvnode
    mv a0 s11
    li 1 t0
    beq rel:TKA t0 s7
    li 2 t0
    beq rel:TKB t0 s7
" . txt('k0', 'a0', 'a1') . txt('ccvt', 'a2', 'a3') . txt('k0', 'a4', 'a5') . "
    j TKC
TKA:
" . txt('k1', 'a0', 'a1') . txt('ccvt', 'a2', 'a3') . txt('k1', 'a4', 'a5') . "
    j TKC
TKB:
" . txt('k2', 'a0', 'a1') . txt('ccvt', 'a2', 'a3') . txt('k2', 'a4', 'a5') . "
TKC:
    call cxticat
    call cxvleaf
    mv a0 a1
    mv s11 a0
    call cxvadd
" . leaf('plus', 's11') . leaf('two', 's11') . "
    mv s11 a1
    mv s6 a0
    call cxvadd
" . sname('s4', 'a0', 'a1') . txt('cctn', 'a2', 'a3') . sname('s4', 'a4', 'a5') . "
    call cxticat
    call cxvleaf
    mv a0 a1
    mv s6 a0
    call cxvadd
    li 2 t0
    bne rel:TKR t0 s7
    la cxti_se t0
    ld 0 t0 s6
TKR:
    beqz TK8 s7
    li 1 t0
    bne rel:TK5 t0 s7
    ld 0 s9 a0
    call cxtibti
    mv a0 a1
    mv s6 a0
    call cxvadd
    j TK8
TK5:
    mv s4 a0
    call cxtidia
    call cxtinum
    mv a0 a1
    mv s6 a0
    call cxvadd
    mv s8 a0
    call cxtinum
    mv a0 a1
    mv s6 a0
    call cxvadd
" . txt('colon', 'a0', 'a1') . "
    slli 1 s8 a2
    call cxvnode
    mv a0 s11
    mv s11 a1
    mv s6 a0
    call cxvadd
    mv s11 s6
TK7:
    li 0 s10
TK71:
    bgeu rel:TK8 s8 s10
    slli 3 s10 t0
    add t0 s9 t0
    ld 0 t0 a0
    call cxtibti
    mv a0 a1
    mv s6 a0
    call cxvadd
    slli 3 s10 t0
    add t0 s9 t0
    ld 0 t0 a1
    mv s4 a0
    call cxtiof
    mv a0 a1
    mv s6 a0
    call cxvadd
    addi 1 s10 s10
    j TK71
TK8:
    li 2 t0
    bne rel:TK9 t0 s7
    la cxti_st t0
    ld 0 t0 s6
TK9:
" . txt('tinf', 'a0', 'a1') . sname('s4', 'a2', 'a3') . txt('colon', 'a4', 'a5') . "
    call cxticat
    li 3 a2
    call cxvnode
    mv a0 s11
" . leaf('static', 's11') . "
    ld 16 s5 a0
    addi 1 a0 a0
    li 1 a1
    call cxtiarr
    mv a0 a1
    mv s11 a0
    call cxvadd
    ld 8 s5 a0
    ld 16 s5 a1
    call cxvleaf
    mv a0 a1
    mv s11 a0
    call cxvadd
    mv s4 a0
    mv s11 a1
    call cxtadd
    mv s4 a0
    mv s6 a1
    call cxtadd
    leave8
TKX:
" . msg('mmany', 's4'), 6)
. cfn('cxtipost', "each class of cxti_tab its type_info (cxtimk), after the vtables (cxvpage): those noted since the last time only (cxti_done: compile_page runs P1 again on the same page, whose classes have theirs)", "
    enter2
    la cxti_done t0
    ld 0 t0 s4
TZ1:
    la cxti_n t0
    ld 0 t0 t1
    bgeu rel:TZ9 t1 s4
    la cxti_tab t0
    li 40 t1
    mul t1 s4 t1
    add t1 t0 a0
    call cxtimk
    addi 1 s4 s4
    j TZ1
TZ9:
    la cxti_done t0
    sd 0 s4 t0
    leave2
", 6) . data('cxti_s');
once(\$t, "\n      cxtallb:\n", "\n$p0      cxtallb:\n", 'cxtallb');
# cxmmeth: the names noted before anything moves a class's children (cxkwalk, cxypage, cxvpage's cxzvb); the type_infos
# after the vtables, before cxmpage moves the static members out
at('cxmmeth', "li 1 a1\ncall cxkwalk", "mv s4 a0\ncall cxtipre\nmv s4 a0\n", 'before');
at('cxmmeth', "call cxvpage\nmv s4 a0\ncall cxmpage", "call cxvpage\ncall cxtipost\nmv s4 a0\ncall cxypage\nmv s4 a0\ncall cxmpage", 'replace');
# the RTTI word of a class's own vtable (cxvtab: its fourth child, after static, the array and the offset to top) and
# of each of its groups (cxtgroup: the most derived class's, cxt_ps's level 0)
at('cxvtab', "li 0 s7\nVT1:", "ld 0 s4 a0\ncall cxtirtti\nld NODE_children s5 t0\nsd 24 a0 t0\n", 'before');
at('cxtgroup', "call cxtadd\nla cxt_s a0\naddi 42 a0 a0\nli 1 a1\ncall cxvleaf", "call cxtadd\nla cxt_ps t0\nld 0 t0 a0\ncall cxtirtti", 'replace');

# ---- P2: in cc's layer 5 --------------------------------------------------------------
# cxtiop: cxutry's way (the state saved, the value compiled for its type only, the state put back), of the operand of a
# cast at CC_cur (operandv), its end kept: a0 its type, a1 its end
{
    my ($from, $to) = find(\$t, 'cxutry');
    my $u = substr($t, $from, $to - $from);
    $u =~ /^( *)cxutry:\n/ or die "cxxrtti: cxutry\n";
    my $i = length($1) + 2;
    $u =~ s/^( *)cxutry:\n/$1cxtiop:\n/;
    $u =~ s/^( *comment\n *)the type of the value a0\.\.a1 \(a run of nodes\) as a variable takes it, compiled for its type only \(as generic's x\), the state put back\n/$1the operand of a cast at CC_cur (operandv), compiled for its type and its end only, the state put back (cxutry's way): a0 its type, a1 its end (CC_cur after it)\n/m
        or die "cxxrtti: cxutry's comment\n";
    once(\$u, asm($i, "addi 224 sp a0\nsb NODE_content_len zero a0\nsub s4 s5 t0\nsrli 3 t0 t0\nsb NODE_children_len t0 a0\nsd NODE_children s4 a0\ncall exprof\ncall getty\nmv a0 s6\n"),
        asm($i, "call operandv\ncall getty\nmv a0 s6\nla ccs t0\nld CC_cur t0 t1\nla cxti_end t0\nsd 0 t1 t0\n"), 'cxtiop');
    # (in_bss put back too: cxutry's s5rec form leaves it)
    once(\$u, asm($i, "ld 216 sp t1\n"), asm($i, "ld 216 sp t1\nla in_bss t0\nsd 0 t1 t0\n"), 'cxtiop in_bss');
    once(\$u, asm($i, "mv s6 a0\ncall cxuconv\nleave3\n"), asm($i, "mv s6 a0\nla cxti_end t0\nld 0 t0 a1\nleave3\n"), 'cxtiop end');
    $u =~ s/^ {$i}/    /mg if 0;
    # at cc's layer 5's level (indent 6, as cxncall)
    my $d = 6 - ($i - 2);
    if ($d) { my @l = split /\n/, $u; $u = join("\n", map { $d > 0 ? (' ' x $d) . $_ : substr($_, -$d) } @l) . "\n" }
    our $cxtiop = $u;
}
our $cxtiop;
my $p2 = $cxtiop . cfn('cxtjnode', "a0 a new node, zero, from the trees' room (cxmnode's, at P2)", "
    la bstate t0
    ld BS_nodes t0 a0
    addi NODE_size a0 t1
    la ptrs t2
    bgtu NF t2 t1
    sd BS_nodes t1 t0
" . join('', map { "sd $_ zero a0\n" } map { 8 * $_ } 0 .. 7) . "
    ret
NF:
    call nodes_full
", 6)
. cfn('cxtjptrs', "a0 room for a0 bytes of child pointers, from the trees' room (cxmptrs's, at P2)", "
    la bstate t0
    ld BS_ptrs t0 t1
    add a0 t1 t2
    la va_node t3
    bgtu PF t3 t2
    sd BS_ptrs t2 t0
    mv t1 a0
    ret
PF:
    call nodes_full
", 6)
. cfn('cxtjbytes', "a0 room for a0 bytes of names, after the trees' text in buf (cxmbytes's, at P2)", "
    la bstate t0
    ld BS_buf t0 t1
    add a0 t1 t2
    la buf t3
    lui BUF_SIZE t4
    add t4 t3 t3
    bgtu BF t3 t2
    sd BS_buf t2 t0
    mv t1 a0
    ret
BF:
    call too_large
", 6)
. cfn('cxtjleaf', "a0 a new leaf of the text a0 (a1 bytes)", "
    enter2
    mv a0 s4
    mv a1 s5
    call cxtjnode
    sd NODE_content s4 a0
    sb NODE_content_len s5 a0
    leave2
", 6)
. cfn('cxtjnew', "a0 a new node of the text a0 (a1 bytes) with room for a2 children (none yet)", "
    enter3
    mv a2 s6
    call cxtjleaf
    mv a0 s4
    slli 3 s6 a0
    call cxtjptrs
    sd NODE_children a0 s4
    mv s4 a0
    leave3
", 6)
. cfn('cxtjadd', "a1 added as the last child of a0 (cxtjnew's room)", "
    lbu NODE_children_len a0 t0
    ld NODE_children a0 t1
    slli 3 t0 t2
    add t2 t1 t1
    sd 0 a1 t1
    addi 1 t0 t0
    sb NODE_children_len t0 a0
    ret
", 6)
. cfn('cxtjgrp', "a0 a new node : whose children are the a1 nodes at a0 (the same, not copied)", "
    enter2
    mv a0 s4
    mv a1 s5
" . tj('colon', 'a0', 'a1') . "
    call cxtjleaf
    sd NODE_children s4 a0
    sb NODE_children_len s5 a0
    leave2
", 6)
. cfn('cxtjfind', "the entry in cxti_tab of the struct node a0 (by its name: the type's node), else 0", "
    enter3
    mv a0 s4
    la cxti_n t0
    ld 0 t0 s5
    la cxti_tab s6
TF1:
    beqz TF8 s5
    ld 0 s6 t0
    ld NODE_content t0 a0
    lbu NODE_content_len t0 a1
    ld NODE_content s4 a2
    lbu NODE_content_len s4 a3
    bne rel:TF2 a3 a1
    call streq
    bnez TF9 a0
TF2:
    addi 40 s6 s6
    addi -1 s5 s5
    j TF1
TF8:
    li 0 a0
    leave3
TF9:
    mv s6 a0
    leave3
", 6)
. cfn('cxtjcopy', "a2 bytes from a0 to a1; a1 past them (cxmcopy's, at P2)", "
XC1:
    beqz XC9 a2
    lbu 0 a0 t0
    sb 0 t0 a1
    addi 1 a0 a0
    addi 1 a1 a1
    addi -1 a2 a2
    j XC1
XC9:
    ret
", 6)
. cfn('cxtjti', "a0 a new leaf S::typeinfo for S of the struct node a0; one without a type_info stops", "
    enter5
    mv a0 s4
    call cxtjfind
    beqz TJX a0
" . sname('s4', 's5', 's6') . "
    add s6 s6 a0
    addi $len{ccti} a0 a0
    call cxtjbytes
    mv a0 s7
    mv s5 a0
    mv s7 a1
    mv s6 a2
    call cxtjcopy
    la cxtj_s a0
    addi $off{ccti} a0 a0
    li $len{ccti} a2
    call cxtjcopy
    mv s5 a0
    mv s6 a2
    call cxtjcopy
    mv s7 a0
    add s6 s6 a1
    addi $len{ccti} a1 a1
    li 255 t0
    bltu rel:TJY a1 t0
    call cxtjleaf
    leave5
TJX:
" . mj('mnone', 's4') . "
TJY:
" . mj('mmany', 's4'), 6)
. cfn('cxtidc', "the cast node a0, of the type a1 (its type run's): where it is dynamic cast (Q23),
the call of the runtime's __dynamic_cast (p, S's type_info, D's, -1) of its operand p at CC_cur, or __csema_dynamic_whole (p) to void *, compiled, CC_cur after the operand, a0 1; else 0", "
    enter8
    mv a0 s4
    mv a1 s5
    lbu NODE_content_len s4 t0
    li $len{dyn} t1
    bne rel:TC0 t1 t0
    ld NODE_content s4 a0
    li $len{dyn} a1
" . tj('dyn', 'a2', 'a3') . "
    call streq
    beqz TC0 a0
    call cxtiop
    mv a0 s6
    mv a1 s7
    la ccs t0
    ld CC_cur t0 s8
    sub s8 s7 a1
    srli 3 a1 a1
    mv s8 a0
    call cxtjgrp
    mv a0 s9
    lbu NODE_children_len s4 t0
    li 2 t1
    bne rel:TC2 t1 t0
    ld NODE_children s4 t0
    ld 0 t0 t1
    ld NODE_content t1 a0
    lbu NODE_content_len t1 a1
" . tj('void', 'a2', 'a3') . "
    call streq
    beqz TC2 a0
" . tj('dw', 'a0', 'a1') . "
    li 1 a2
    call cxtjnew
    mv a0 s10
    mv s9 a1
    mv s10 a0
    call cxtjadd
    j TC5
TC2:
    mv s6 a0
    call cxtsptr
    beqz TCX a0
    ld TY_base a0 s11
    mv s5 a0
    call cxtsptr
    beqz TCX a0
    ld TY_base a0 s4
" . tj('dc', 'a0', 'a1') . "
    li 4 a2
    call cxtjnew
    mv a0 s10
    mv s9 a1
    mv s10 a0
    call cxtjadd
    mv s11 a0
    call cxtjti
    mv a0 a1
    mv s10 a0
    call cxtjadd
    mv s4 a0
    call cxtjti
    mv a0 a1
    mv s10 a0
    call cxtjadd
" . lj('m1', 's10') . "
TC5:
" . tj('colon', 'a0', 'a1') . "
    li 1 a2
    call cxtjnew
    mv a0 s9
    mv s10 a1
    mv s9 a0
    call cxtjadd
    mv s9 a0
    call exprof
    la ccs t0
    sd CC_cur s7 t0
    li 1 a0
    leave8
TC0:
    li 0 a0
    leave8
TCX:
" . mj('mform', 's4'), 6)
. cfn('cxtitid', "the node a0: where it is typeid (Q23), its std::type_info compiled (a1 0), or its address as addr's is (a1 1: & address of it, the type std::type_info), a0 1:
of a type (typeid / T) T's, * (cast / std::type_info / * pointer, T::typeinfo for T); of an object reached through an address (typeid / p / * pointer) * __csema_typeid (p), its vtable's; else 0", "
    enter8
    mv a0 s4
    mv a1 s11
    lbu NODE_content_len s4 t0
    li $len{tid} t1
    bne rel:TI0 t1 t0
    ld NODE_content s4 a0
    li $len{tid} a1
" . tj('tid', 'a2', 'a3') . "
    call streq
    beqz TI0 a0
    lbu NODE_children_len s4 s5
    beqz TIX s5
    ld NODE_children s4 s6
    li 1 t0
    bne rel:TI3 t0 s5
    ld 0 s6 t1
    lbu NODE_children_len t1 t2
    bnez TI3 t2
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    mv s6 a0
    addi 8 s6 a1
    call typerun
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
    bltz TIX a0
    mv a0 s7
    call isstruct
    beqz TIX a0
    ld TY_base s7 s8
" . tj('colon', 'a0', 'a1') . "
    li 2 a2
    call cxtjnew
    mv a0 s9
" . tj('cast', 'a0', 'a1') . "
    li 2 a2
    call cxtjnew
    mv a0 s10
" . lj('sti', 's10') . lj('ptr', 's10') . "
    mv s10 a1
    mv s9 a0
    call cxtjadd
    mv s8 a0
    call cxtjti
    mv a0 a1
    mv s9 a0
    call cxtjadd
    j TI7
TI3:
    slli 3 s5 t0
    add t0 s6 t0
    ld -8 t0 t1
    ld NODE_content t1 a0
    lbu NODE_content_len t1 a1
" . tj('ptr', 'a2', 'a3') . "
    call streq
    beqz TIX a0
    mv s6 a0
    addi -1 s5 a1
    call cxtjgrp
    mv a0 s8
" . tj('dt', 'a0', 'a1') . "
    li 1 a2
    call cxtjnew
    mv a0 s9
    mv s8 a1
    mv s9 a0
    call cxtjadd
TI7:
" . tj('colon', 'a0', 'a1') . "
    li 2 a2
    call cxtjnew
    mv a0 s10
    mv s9 a1
    mv s10 a0
    call cxtjadd
    bnez TI8 s11
" . lj('ptr', 's10') . "
    mv s10 a0
    call exprof
    li 1 a0
    leave8
TI8:
    mv s10 a0
    call exprof
    call getty
    call tbase
    call setty
    li 1 a0
    leave8
TI0:
    li 0 a0
    leave8
TIX:
" . mj('mform', 's4'), 6) . data('cxtj_s');
once(\$t, "\n      cxncall:\n", "\n$p2      cxncall:\n", 'cxncall');
# unary: a cast by name that is dynamic cast compiles its call (cxtidc) in place of the operand and its conversion
at('unary', "UO:\ncall operandv", "UO:\nmv s4 a0\nmv s6 a1\ncall cxtidc\nbnez UVV a0\ncall operandv", 'replace');
# primary: a node typeid (cxtitid) before the names it could be
at('primary', "L81:\nmv s4 a0\ncall ctfirst", "L81:\nmv s4 a0\nli 0 a1\ncall cxtitid\nbnez L9 a0\nmv s4 a0\ncall ctfirst", 'replace');
# addr: & address of a typeid (typeid / T / & address, as operator== takes its argument) its type_info's address
at('addr', "L3:\nmv s4 a0\ncall kwof\nli KW_weak t0", "L3:\nmv s4 a0\nli 1 a1\ncall cxtitid\nbnez L9 a0\nmv s4 a0\ncall kwof\nli KW_weak t0", 'replace');
save();

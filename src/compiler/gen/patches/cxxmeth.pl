# cxxmeth.pl: C++'s methods as the user chose them (lane A-cxx, Q1, 2026-12-05:
# "a, a, a, keep"; fields first, 2026-12-06): a method is a child of its
# struct, after the fields, with its body there; a call of one is the path
# shape of a call through a field (s / add / 1, p / add / 2, s / get / .);
# inside a method a member is bare (n, get), looked up after the method's
# locals and parameters and before the outside; const first under the
# method's name; this the object's address.
#
#   S:
#     struct
#     n:
#       int
#     get:
#       const
#       int
#       return
#         n
#
# P1, before anything else of compile_page (cxmmeth): on the
# program page and its layers each method of a struct (a child of it that is
# a definition and has const first, or a void type run alone, or a child
# with children that is not data: array, vector, :, sizeof, alignof, cast,
# align) moves out of the struct's children to the page, right after the
# struct, as a function of its own: its name S::get: (the struct's name,
# ::, its own), const dropped, this: (S, * pointer) its first parameter,
# after the type run (the base type and its * pointers). The struct keeps
# its fields, so its layout is as before. The new names, nodes and child
# arrays come from the trees' room (bstate); a page or layer that would hold
# more than 255 children stops ttpc with a message. cxm_this then holds the
# address of the text this: that each this: param is named by: the mark of
# a method's own this; cxm_tab notes each method (its node, its own name),
# so that tscan keeps room for a call's result in memory (cxmtemp) where a
# name names no function but methods.
#
# P2, in cc (cxmfind, cxmcall, cxmbare): a path step that names no field
# but a method (S::step, cfind) of the struct, in index (a struct value or
# an address of one) is a call of it: the object's address (as S * pointer)
# its first argument (args pushes it first while cxm_arg is set), the
# path's steps up to a . the others; after that . the path goes on from the
# call's value (a / f / . / g / . / n). The . right after a method's call
# without arguments is that call's own (s / get / .: dotted cuts the path
# there, the call marks it in cxm_last, and the path ends or goes on after
# it), so a trailing . ends the path only there: C's f / . still calls
# through f. In a method
# (a local this that is P1's) a leaf or a node that names no local but a
# field or a method of this's struct is this / name (/ its children): in
# leafval and primary its value, in addr its place. C is as before: with no
# method on the page (cxm_this 0) no hook does anything.
# sp is copied by mv before a compare or a sub (bne, sub): on an aarch64 host register 31
# there is xzr, not sp, where sp is not their first source (chello-aarch64 lost cnullary's calls).
# Tests: progs/cmethods (ctest), src/cxx tests/m1/methods (ff-check on 4
# targets, with -O too).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}

# ---- the texts P1 compares and names with --------------------------------
my @words = (['this', 'this:'], ['ptr', '* pointer'], ['const', 'const'], ['void', 'void'],
    ['struct', 'struct'], ['array', 'array'], ['vector', 'vector'], ['group', ':'],
    ['sizeof', 'sizeof'], ['alignof', 'alignof'], ['cast', 'cast'], ['align', 'align']);
my @msgs = (['mpage', 'ttpc: more than 255 children with the methods of its structs:\x20'],
    ['mlong', 'ttpc: a method\'s name with its struct\'s is over 255 bytes:\x20'],
    ['mmany', 'ttpc: a method with this has more than 255 children:\x20'],
    ['mtab', 'ttpc: more than 16384 methods:\x20']);
my (%off, %len, $blob);
my $o = 0;
for my $w (@words) { $off{$w->[0]} = $o; $len{$w->[0]} = length $w->[1]; $o += length $w->[1] }
die "cxxmeth: this: is not first\n" unless $off{this} == 0;
my $words = join '', map { $_->[1] } @words;
(my $wtext = $words) =~ s/:/\\x3a/g;
my $data = "    cxm_s:\n      ascii\n        $wtext\n";
for my $m (@msgs) {
    (my $plain = $m->[1]) =~ s/\\x20/ /g;
    $off{$m->[0]} = $o; $len{$m->[0]} = length $plain; $o += length $plain;
    $data .= "      ascii\n        $m->[1]\n";
}
$data .= "    align\n      8\n";
sub word { my ($w, $reg) = @_; "mv $reg a0\nla cxm_s a1\naddi $off{$w} a1 a1\nli $len{$w} a2\ncall cxmword\n" }
sub msg { my ($m, $node) = @_; "la cxm_s a1\naddi $off{$m} a1 a1\nli $len{$m} a2\nld NODE_content $node a3\nlbu NODE_content_len $node a4\ncall die_name\n" }

# ---- the marks: P1's this: text, the first argument pending ----------------
once(\$t, "\n  opt_on:\n", "\n  cxm_this:\n    reserve\n      8\n  cxm_arg:\n    reserve\n      8\n  cxm_last:\n    reserve\n      8\n  cxm_n:\n    reserve\n      8\n  cxm_tab:\n    reserve\n      393216\n  opt_on:\n", 'opt_on');

# ---- P1: first in compile_page --------------------------------------------------
edit(\$t, 'compile_page', "    call\n      collect_syms\n" => asm(4, "
    call cxmmeth
    mv s6 a0
    call collect_syms
"));

my $p1 = cfn('cxmmeth', "the methods of the program page's structs (a0 the root) out to the page, each after its struct: S::m: with this: first", "
    enter1
    lbu NODE_children_len a0 t0
    beqz MM9 t0
    ld NODE_children a0 t1
    slli 3 t0 t0
    add t0 t1 t1
    ld -8 t1 a0
    call cxmpage
MM9:
    leave1
", 2)
. cfn('cxmpage', "a0 a page or a layer: its layers first, then its structs' methods after each struct", "
    enter8
    mv a0 s4
    lbu NODE_children_len s4 s5
    ld NODE_children s4 s6
    li 0 s7
    li 0 s8
CP1:
    bgeu rel:CP3 s5 s7
    slli 3 s7 t0
    add t0 s6 t0
    ld 0 t0 s9
    mv s9 a0
    call is_layer
    beqz CP2 a0
    mv s9 a0
    call cxmpage
    j CP4
CP2:
    mv s9 a0
    call cxmcount
    add a0 s8 s8
CP4:
    addi 1 s7 s7
    j CP1
CP3:
    beqz CP9 s8
    add s5 s8 s10
    li 255 t0
    bltu rel:CPX s10 t0
    slli 3 s10 a0
    call cxmptrs
    mv a0 s11
    mv a0 s9
    li 0 s7
CP5:
    bgeu rel:CP6 s5 s7
    slli 3 s7 t0
    add t0 s6 t0
    ld 0 t0 a0
    sd 0 a0 s9
    addi 8 s9 s9
    mv s9 a1
    call cxmsplit
    slli 3 a0 a0
    add a0 s9 s9
    addi 1 s7 s7
    j CP5
CP6:
    sd NODE_children s11 s4
    sb NODE_children_len s10 s4
    la cxm_this t0
    la cxm_s t1
    sd 0 t1 t0
CP9:
    leave8
CPX:
" . msg('mpage', 's4'), 4)
. cfn('cxmisst', "1 if a0 is a struct's definition (struct its first child, a leaf), else 0", "
    enter1
    mv a0 s4
    lbu NODE_children_len s4 t0
    beqz IS0 t0
    ld NODE_children s4 t0
    ld 0 t0 a0
    lbu NODE_children_len a0 t1
    bnez IS0 t1
" . word('struct', 'a0') . "
    leave1
IS0:
    li 0 a0
    leave1
", 4)
. cfn('cxmcount', "how many methods the struct a0 holds (0 if a0 is no struct)", "
    enter5
    mv a0 s4
    call cxmisst
    beqz CC9 a0
    lbu NODE_children_len s4 s5
    li 1 s6
    li 0 s7
CC1:
    bgeu rel:CC8 s5 s6
    ld NODE_children s4 t0
    slli 3 s6 t1
    add t1 t0 t0
    ld 0 t0 a0
    call cxmismeth
    add a0 s7 s7
    addi 1 s6 s6
    j CC1
CC8:
    mv s7 a0
    leave5
CC9:
    li 0 a0
    leave5
", 4)
. cfn('cxmismeth', "1 if the struct's child a0 is a method: a definition with const first, or void alone as its type, or a child with children that is not data", "
    enter5
    mv a0 s4
    lbu NODE_content_len s4 t0
    li 2 t1
    bltu rel:IM0 t1 t0
    ld NODE_content s4 t1
    add t0 t1 t1
    lbu -1 t1 t1
    li CH_colon t2
    bne rel:IM0 t2 t1
    lbu NODE_children_len s4 s5
    beqz IM0 s5
    ld NODE_children s4 t0
    ld 0 t0 s7
    lbu NODE_children_len s7 t0
    bnez IM2 t0
" . word('const', 's7') . "
    bnez IM1 a0
" . word('void', 's7') . "
    beqz IM2 a0
    li 1 t0
    beq rel:IM1 t0 s5
    ld NODE_children s4 t0
    ld 8 t0 s7
    lbu NODE_children_len s7 t0
    bnez IM1 t0
" . word('ptr', 's7') . "
    beqz IM1 a0
IM2:
    li 0 s6
IM3:
    bgeu rel:IM0 s5 s6
    ld NODE_children s4 t0
    slli 3 s6 t1
    add t1 t0 t0
    ld 0 t0 s7
    addi 1 s6 s6
    lbu NODE_children_len s7 t0
    beqz IM3 t0
" . join('', map { word($_, 's7') . "bnez IM3 a0\n" } qw(array vector group sizeof alignof cast align)) . "
IM1:
    li 1 a0
    leave5
IM0:
    li 0 a0
    leave5
", 4)
. cfn('cxmword', "1 if the node a0's name is the text a1 (a2 bytes), else 0", "
    mv a1 t0
    mv a2 t1
    lbu NODE_content_len a0 a1
    ld NODE_content a0 a0
    mv t0 a2
    mv t1 a3
    j streq
", 4)
. cfn('cxmsplit', "a0 a node, a1 room for its methods: a struct's methods made functions (cxmfix) and put there, its fields kept in its children; a0 how many", "
    enter8
    mv a0 s4
    mv a1 s5
    call cxmisst
    beqz SP9 a0
    lbu NODE_children_len s4 s6
    ld NODE_children s4 s7
    li 1 s8
    li 1 s9
    li 0 s10
SP1:
    bgeu rel:SP8 s6 s8
    slli 3 s8 t0
    add t0 s7 t0
    ld 0 t0 s11
    mv s11 a0
    call cxmismeth
    beqz SP2 a0
    mv s4 a0
    mv s11 a1
    call cxmfix
    slli 3 s10 t0
    add t0 s5 t0
    sd 0 s11 t0
    addi 1 s10 s10
    j SP3
SP2:
    slli 3 s9 t0
    add t0 s7 t0
    sd 0 s11 t0
    addi 1 s9 s9
SP3:
    addi 1 s8 s8
    j SP1
SP8:
    sb NODE_children_len s9 s4
    mv s10 a0
    leave8
SP9:
    li 0 a0
    leave8
", 4)
. cfn('cxmfix', "the method a1 of struct a0 made a function: named S::m:, const dropped, this: after its type run", "
    enter8
    mv a0 s4
    mv a1 s5
    lbu NODE_content_len s4 s6
    addi -1 s6 s6
    lbu NODE_content_len s5 s7
    add s6 s7 s8
    addi 2 s8 s8
    li 255 t0
    bltu rel:FXL s8 t0
    mv s8 a0
    call cxmbytes
    mv a0 s9
    ld NODE_content s4 a0
    mv s9 a1
    mv s6 a2
    call cxmcopy
    li 58 t0
    sb 0 t0 a1
    sb 1 t0 a1
    addi 2 a1 a1
    ld NODE_content s5 a0
    mv s7 a2
    call cxmcopy
    sd NODE_content s9 s5
    sb NODE_content_len s8 s5
    la cxm_n t0
    ld 0 t0 t1
    li32 16384 t2
    bgeu rel:FXN t2 t1
    li 24 t2
    mul t2 t1 t3
    la cxm_tab t4
    add t3 t4 t4
    sd 0 s5 t4
    add s9 s6 t3
    addi 2 t3 t3
    sd 8 t3 t4
    addi -1 s7 t3
    sd 16 t3 t4
    addi 1 t1 t1
    sd 0 t1 t0
    lbu NODE_children_len s5 s6
    ld NODE_children s5 s7
    li 0 s8
    beqz FX1 s6
    ld 0 s7 a0
    lbu NODE_children_len a0 t0
    bnez FX1 t0
" . word('const', 'a0') . "
    beqz FX1 a0
    li 1 s8
FX1:
    li 0 s9
    bgeu rel:FX3 s6 s8
    slli 3 s8 t0
    add t0 s7 t0
    ld 0 t0 a0
    lbu NODE_children_len a0 t1
    bnez FX3 t1
    li 1 s9
FX2:
    add s8 s9 t2
    bgeu rel:FX3 s6 t2
    slli 3 t2 t0
    add t0 s7 t0
    ld 0 t0 a0
    lbu NODE_children_len a0 t1
    bnez FX3 t1
" . word('ptr', 'a0') . "
    beqz FX3 a0
    addi 1 s9 s9
    j FX2
FX3:
    sub s8 s6 s10
    addi 1 s10 s10
    li 255 t0
    bltu rel:FXM s10 t0
    slli 3 s10 a0
    call cxmptrs
    mv a0 s11
    slli 3 s8 t0
    add t0 s7 a0
    mv s11 a1
    slli 3 s9 a2
    call cxmcopy
    addi -16 sp sp
    sd 0 a1 sp
    mv s4 a0
    call cxmthis
    ld 0 sp a1
    addi 16 sp sp
    sd 0 a0 a1
    addi 8 a1 a1
    add s8 s9 t0
    slli 3 t0 t1
    add t1 s7 a0
    sub t0 s6 a2
    slli 3 a2 a2
    call cxmcopy
    sd NODE_children s11 s5
    sb NODE_children_len s10 s5
    leave8
FXL:
" . msg('mlong', 's5') . "
FXM:
" . msg('mmany', 's5') . "
FXN:
" . msg('mtab', 's5'), 4)
. cfn('cxmthis', "a new parameter this: of the struct a0, a0: this: holding the struct's name and * pointer", "
    enter2
    mv a0 s4
    call cxmnode
    mv a0 s5
    la cxm_s t0
    sd NODE_content t0 s5
    li 5 t0
    sb NODE_content_len t0 s5
    li 16 a0
    call cxmptrs
    sd NODE_children a0 s5
    li 2 t0
    sb NODE_children_len t0 s5
    call cxmnode
    ld NODE_children s5 t0
    sd 0 a0 t0
    ld NODE_content s4 t1
    sd NODE_content t1 a0
    lbu NODE_content_len s4 t1
    addi -1 t1 t1
    sb NODE_content_len t1 a0
    call cxmnode
    ld NODE_children s5 t0
    sd 8 a0 t0
    la cxm_s t1
    addi $off{ptr} t1 t1
    sd NODE_content t1 a0
    li $len{ptr} t1
    sb NODE_content_len t1 a0
    mv s5 a0
    leave2
", 4)
. cfn('cxmcopy', "a2 bytes from a0 to a1; a1 past them", "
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
", 4)
. cfn('cxmnode', "a0 a new node, zero, from the trees' room", "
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
", 4)
. cfn('cxmptrs', "a0 room for a0 bytes of child pointers, from the trees' room", "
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
", 4)
. cfn('cxmbytes', "a0 room for a0 bytes of names, after the trees' text in buf", "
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
", 4)
. $data;
# (a top-level function of its own, its helpers nested in it, at the end of
# the root's layer 0: in compile_page they took _start's bgt usage out of range)
once(\$t, "\n1:\n", "\n" . $p1 . "1:\n", 'layer 1');

# ---- P2: in cc --------------------------------------------------------------
my $zero64 = join '', map { "sd $_ zero sp\n" } map { 8 * $_ } 0 .. 7;
my $p2 = cfn('cxmfind', "the method S::name of the struct type a0, a1 the node naming it: its definition (named so exactly: a library's lookup may answer printf for S::printf), else 0", "
    enter3
    mv a0 s4
    mv a1 s5
    li 0 a0
    la cxm_this t0
    ld 0 t0 t0
    beqz MF9 t0
    addi -256 sp sp
    ld TY_base s4 t0
    lbu NODE_content_len t0 t1
    addi -1 t1 t1
    lbu NODE_content_len s5 t2
    add t1 t2 s6
    addi 2 s6 s6
    li 255 t3
    bltu rel:MF8 s6 t3
    ld NODE_content t0 t4
    mv sp t5
MF1:
    beqz MF2 t1
    lbu 0 t4 t6
    sb 0 t6 t5
    addi 1 t4 t4
    addi 1 t5 t5
    addi -1 t1 t1
    j MF1
MF2:
    li 58 t6
    sb 0 t6 t5
    sb 1 t6 t5
    addi 2 t5 t5
    ld NODE_content s5 t4
MF3:
    beqz MF4 t2
    lbu 0 t4 t6
    sb 0 t6 t5
    addi 1 t4 t4
    addi 1 t5 t5
    addi -1 t2 t2
    j MF3
MF4:
    mv sp a0
    mv s6 a1
    mv s5 a2
    call cfind
    beqz MF7 a0
    mv a0 t6
    lbu NODE_content_len a0 t0
    addi -1 t0 t0
    bne rel:MF6 t0 s6
    ld NODE_content a0 a0
    mv s6 a1
    mv sp a2
    mv s6 a3
    call streq
    beqz MF6 a0
    mv t6 a0
MF7:
    addi 256 sp sp
    leave3
MF6:
    li 0 a0
    j MF7
MF8:
    li 0 a0
    addi 256 sp sp
MF9:
    leave3
", 6)
. cfn('cxmcall', "the call of method a1 of struct type a0 on the object whose address V holds (a2 1: its step still to take; a3 the path), the path's steps up to a . its arguments: 2 if the path goes on after that ., else 1 (and cxm_last the path if it had none)", "
    enter5
    mv a0 s4
    mv a1 s5
    mv a3 s7
    beqz MC1 a2
    call next
MC1:
    li TY_ADDRESS a0
    mv s4 a1
    li 0 a2
    call newtype
    call setty
    la ccs t0
    ld CC_cur t0 t1
    ld CC_end t0 t2
    li 0 s6
MC2:
    slli 3 s6 t3
    add t3 t1 t3
    bgeu rel:MC4 t2 t3
    ld 0 t3 t4
    lbu NODE_children_len t4 t5
    bnez MC3 t5
    lbu NODE_content_len t4 t5
    li 1 t6
    bne rel:MC3 t6 t5
    ld NODE_content t4 t5
    lbu 0 t5 t5
    li 46 t6
    beq rel:MC4 t6 t5
MC3:
    addi 1 s6 s6
    j MC2
MC4:
    addi -64 sp sp
$zero64
    sd NODE_children t1 sp
    sb NODE_children_len s6 sp
    ld NODE_content s5 t1
    sd NODE_content t1 sp
    lbu NODE_content_len s5 t1
    addi -1 t1 t1
    sb NODE_content_len t1 sp
    la cxm_arg t0
    li 1 t1
    sd 0 t1 t0
    mv sp a0
    mv s5 a1
    call call
    addi 64 sp sp
    la ccs t0
    ld CC_cur t0 t1
    ld CC_end t0 t2
    slli 3 s6 t3
    add t3 t1 t1
    bgeu rel:MC8 t2 t1
    addi 8 t1 t1
    sd CC_cur t1 t0
    bgeu rel:MC8 t2 t1
    li 2 a0
    leave5
MC8:
    bnez MC9 s6
    la cxm_last t0
    sd 0 s7 t0
MC9:
    li 1 a0
    leave5
", 6)
. cfn('cxmtemp', "the room a call of a method named a0 may need for its result (tscan: the name names no function), the most of the methods of that name whose result is in memory; 0 if none", "
    enter8
    mv a0 s4
    li 0 s5
    la cxm_this t0
    ld 0 t0 t0
    beqz MTX t0
    la cxm_n t0
    ld 0 t0 s6
    la cxm_tab s7
MT1:
    beqz MTX s6
    ld 8 s7 a0
    ld 16 s7 a1
    ld NODE_content s4 a2
    lbu NODE_content_len s4 a3
    call streq
    beqz MT3 a0
    ld 0 s7 a0
    lbu NODE_children_len a0 t0
    beqz MT3 t0
    ld NODE_children a0 t1
    slli 3 t0 t0
    add t0 t1 a1
    mv t1 a0
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    call typerun
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
    bltz MT3 a0
    mv a0 s8
    call inmem
    beqz MT3 a0
    mv s8 a0
    call tsize
    mv a0 s9
    call slot
    add a0 s9 s9
    addi -1 s9 s9
    neg a0 a0
    and a0 s9 s9
    bgeu rel:MT3 s9 s5
    mv s9 s5
MT3:
    addi 24 s7 s7
    addi -1 s6 s6
    j MT1
MTX:
    mv s5 a0
    leave8
", 6)
. cfn('cxmbare', "a0 a node naming no local, in a method (P1's this): a field or method of this's struct is this / a0 (/ its children where a1 is 1), compiled as a value (a1 0 a leaf or a path's head, 1 a node) or a place (a1 2): 1; else 0", "
    enter5
    mv a0 s4
    mv a1 s5
    la cxm_this t0
    ld 0 t0 s6
    beqz XB9 s6
    mv s6 a0
    li 4 a1
    call vfind
    beqz XB9 a0
    ld VAR_name a0 t0
    bne rel:XB9 t0 s6
    ld VAR_type a0 s6
    mv s6 a0
    call isaddr
    beqz XB9 a0
    mv s6 a0
    call tbase
    mv a0 s6
    call isstruct
    beqz XB9 a0
    ld TY_base s6 a0
    ld NODE_content s4 a1
    lbu NODE_content_len s4 a2
    call fields
    bnez XB2 a2
    mv s6 a0
    mv s4 a1
    call cxmfind
    beqz XB9 a0
XB2:
    addi -2032 sp sp
    addi -272 sp sp
$zero64
    la cxm_this t0
    ld 0 t0 t1
    sd NODE_content t1 sp
    li 4 t1
    sb NODE_content_len t1 sp
    li 0 s7
    li 1 t0
    bne rel:XB1 t0 s5
    lbu NODE_children_len s4 s7
XB1:
    addi 1 s7 t1
    sb NODE_children_len t1 sp
    addi 128 sp t1
    sd NODE_children t1 sp
" . join('', map { "ld $_ s4 t0\nsd " . (64 + $_) . " t0 sp\n" } map { 8 * $_ } 0 .. 7) . "
    sb 96 zero sp
    addi 64 sp t0
    sd 128 t0 sp
    ld NODE_children s4 t1
    addi 136 sp t2
    mv s7 t3
XB3:
    beqz XB4 t3
    ld 0 t1 t4
    sd 0 t4 t2
    addi 8 t1 t1
    addi 8 t2 t2
    addi -1 t3 t3
    j XB3
XB4:
    li 2 t0
    beq rel:XB6 t0 s5
    mv sp a0
    call index
    la cxm_last t0
    ld 0 t0 t1
    mv sp t2
    bne rel:XB7 t1 t2
    sd 0 s4 t0
XB7:
    bnez XB5 a1
    call rvalue
XB5:
    addi 2032 sp sp
    addi 272 sp sp
    li 1 a0
    leave5
XB6:
    mv sp a0
    call addr
    j XB5
XB9:
    li 0 a0
    leave5
", 6);
{
    my ($f, $e) = find(\$t, 'cc/rvnamed');
    substr($t, $e, 0) = $p2;
}

# index: a step that is no field of the struct (L3) or of the struct an
# address points at (L1, before indexing) may be a method; a path that
# ends in its dot is the value before it.
edit(\$t, 'cc/index',
    "          call\n            fields\n          beqz\n            L8\n            a2\n" =>
    "          call\n            fields\n          beqz\n            MS\n            a2\n",
    "          call\n            fields\n          beqz\n            L2\n            a2\n" =>
    "          call\n            fields\n          beqz\n            MP\n            a2\n",
    "          mv\n            sp\n            a0\n          call\n            primary\n" => asm(10, "
    la cxm_last t0
    sd 0 zero t0
    mv sp a0
    call primary
    la cxm_last t0
    ld 0 t0 t1
    sd 0 zero t0
    mv sp t2
    sub t2 t1 t2
    seqz t2 s8
"),
    "          j\n            L1\n        W1:\n" => asm(10, "
    beqz L1 s8
    call more
    bnez L1 a0
    j MD
") . asm(8, "
MS:
    la ccs t0
    ld CC_cur t0 t1
    ld -8 t1 a1
    mv s7 a0
    call cxmfind
    beqz L8 a0
    mv a0 a1
    mv s7 a0
    li 0 a2
    mv s4 a3
    call cxmcall
    li 2 t0
    beq rel:L1 t0 a0
    j MD
MP:
    call peek
    mv a0 a1
    mv s8 a0
    call cxmfind
    beqz L2 a0
    mv a0 a1
    mv s8 a0
    li 1 a2
    mv s4 a3
    call cxmcall
    li 2 t0
    beq rel:L1 t0 a0
MD:
    mv s5 a0
    mv s6 a1
    call close
    li 1 a1
    leave5
") . "        W1:\n");

# tscan: a name that names no function may name methods: room for their results
edit(\$t, 'cc/tscan',
    "          cfind\n        la\n          tscan_quiet\n          t0\n        sd\n          0\n          zero\n          t0\n        beqz\n          L2\n          a0\n" =>
    "          cfind\n        la\n          tscan_quiet\n          t0\n        sd\n          0\n          zero\n          t0\n        beqz\n          MT\n          a0\n",
    "        TL:\n" => asm(8, "
MT:
    mv s4 a0
    call cxmtemp
    add a0 s5 s5
    j L2
") . "        TL:\n");

# args: the object's address first, when a method's call asks for it
# (manyargs3.pl's frame holds a record per child of the call: room for one
# more, the object's, which is no child)
my ($as, $ae) = find(\$t, 'cc/args');
if (substr($t, $as, $ae - $as) =~ /^        addi\n          47\n          t2\n          t2\n/m) {
    edit(\$t, 'cc/args', asm(8, "addi 47 t2 t2\n") => asm(8, "addi 63 t2 t2\n"));
}
edit(\$t, 'cc/args',
    "          s9\n        L1:\n" => "          s9\n" . asm(8, "
    la cxm_arg t0
    ld 0 t0 t1
    bnez AX t1
") . "        L1:\n",
    "        LV:\n" => asm(8, "
AX:
    sd 0 zero t0
    mv s6 a0
    mv sp a1
    call argpush
    addi 1 s6 s6
    j L1
") . "        LV:\n");

# a bare member in a method: after the locals, before the outside
edit(\$t, 'cc/leafval',
    "        L2:\n          mv\n            s4\n            a0\n          call\n            xreg\n" => asm(8, "
L2:
    mv s4 a0
    li 0 a1
    call cxmbare
    bnez L9 a0
    mv s4 a0
    call xreg
"));
edit(\$t, 'cc/primary',
    "            vfind\n          bnez\n            L15\n            a0\n" =>
    "            vfind\n          bnez\n            L15\n            a0\n" . asm(10, "
    mv s4 a0
    li 1 a1
    call cxmbare
    bnez L9 a0
"));
edit(\$t, 'cc/addr', "        L1:\n" => "        L1:\n" . asm(10, "
    mv s4 a0
    li 2 a1
    call cxmbare
    bnez L9 a0
"));
save();

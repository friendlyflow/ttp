# cxxvcall.pl: C++'s virtual bases, step (c) (M2 Q22, batch 3, the user's
# choices of 2026-12-30, provisional; the master: thunks through a virtual
# base as Itanium does them), after cxxvtt.pl: the vcall offsets and the
# virtual thunks. A function of a virtual base L that a class P overrides
# (P the class most derived, or one of its bases that holds L as a virtual
# base: the final overrider, cxjfo) is in L's vtable group, in each class
# that holds L, P's virtual thunk, a method of P that ttpc makes:
#
#   virtual thunk W scroll:     (the thunk of noscroll::scroll for its
#     static                     virtual base W: noscroll::virtual thunk W
#     int                        scroll; as P::thunk L f, but self moved by
#     self:                      the vcall offset its vtable holds, not by
#       void                     an offset known while compiling)
#       * pointer
#     n:
#       int
#     return
#       noscroll::scroll
#         :
#           cast
#             noscroll
#             * pointer
#           :
#             cast
#               char
#               * pointer
#             :
#               self
#             +
#             :
#               :
#                 :
#                   :
#                     cast
#                       long
#                       * pointer
#                       * pointer
#                     self
#                   * pointer
#                 -
#                 4
#               * pointer
#         n
#
# A deleting virtual thunk (cmd::virtual thunk W deleting ~cmd) moves self
# once, self / = / (: ...) first, its body then : / (cast / cmd / *
# pointer) / self: the destructor it runs sets the vptr to W's own, whose
# group holds no vcall offsets.
#
# L's group starts with a vcall offset for each of L's virtual functions
# (a destructor's two slots one), before its vbase offsets: the first
# function's next to them, as Itanium has them (function j at the address
# point - (3 + vbase offsets + j) slots): its final overrider's offset less
# L's, : / (cxtott of L's) / - / (cxtott of P's) (cxzvbx), 0 where L's
# own function is the final one. A construction vtable C-in-S has them for
# C's place in S (cxjcv). A virtual base with a second dynamic base (its
# parts' groups) is not yet: csema stops. A method of a virtual base
# called through a class that holds it (n / box / ., box W's) moves the
# object to the virtual base by its vbase offset (cxtthis: cxjvadj), but
# for the virtual base's constructor and destructor (the vptr not set).
# Tests: src/cxx tests/m1/vbaseover, vbaseboth, vbasethunk, vbasepath,
# vbasector (ff-check), tests/stop/vbasetwo (stop-check).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . join('', map { ' ' x ($ind + 4) . "$_\n" } split /\n/, $text);
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
# $new put before (after, or in place of) the instructions $src in function $fn: they are there once, at one level
sub at {
    my ($fn, $src, $new, $where) = @_;
    my ($from, $to) = find(\$t, $fn);
    my $e = substr($t, $from, $to - $from);
    my @hit;
    for my $n (4, 6, 8, 10, 12, 14, 16) {
        my $a = asm($n, $src);
        my $c = () = $e =~ /^\Q$a\E/mg;
        die "cxxvcall: $fn: $src found $c times\n" if $c > 1;
        push @hit, [$n, $a] if $c == 1;
    }
    die "cxxvcall: $fn: $src not found once\n" unless @hit == 1;
    my ($n, $a) = @{$hit[0]};
    my $b = asm($n, $new);
    my $r = $where eq 'before' ? "$b$a" : $where eq 'after' ? "$a$b" : $b;
    $e =~ s/^\Q$a\E/$r/m;
    substr($t, $from, $to - $from) = $e;
}

# ---- the texts -----------------------------------------------------------------
my @words = (['virt', 'virtual '], ['cc', '::'], ['colon', ':'], ['cast', 'cast'], ['ptr', '* pointer'], ['long', 'long'],
    ['char', 'char'], ['self', 'self'], ['plus', '+'], ['minus', '-'], ['zero', '0'], ['del', 'deleting '],
    ['pv', '__cxa_pure_virtual'], ['assign', '=']);
my (%off, %len);
my $o = 0;
for my $w (@words) { $off{$w->[0]} = $o; $len{$w->[0]} = length $w->[1]; $o += length $w->[1] }
my $wtext = join '', map { $_->[1] } @words;
$wtext =~ s/:/\\x3a/g;
$wtext =~ s/ /\\x20/g;
my $data = "      cxj_s:\n        ascii\n          $wtext\n      align\n        8\n";
sub txt { my ($w, $p, $l) = @_; "la cxj_s $p\naddi $off{$w} $p $p\nli $len{$w} $l\n" }
# a leaf of the text $w added to the node in $reg
sub addleaf { my ($w, $reg) = @_; txt($w, 'a0', 'a1') . "call cxvleaf\nmv a0 a1\nmv $reg a0\ncall cxvadd\n" }

# cxj_cur: the thunk cxtmk makes: 0 a thunk, else a virtual thunk's vcall offset's index below its address point
once(\$t, "\n4:\n", "\n4:\n  cxj_cur:\n    reserve\n      8\n", 'layer 4');

# ---- P0 --------------------------------------------------------------------------
my $p0 = cfn('cxjfo', "a0 the final overrider of the struct S a0 of its virtual base L a1's function named a2 (a3 bytes; a destructor's ~..., a4 1 its\ndeleting one): S where it declares it, else the first of its bases, not virtual, that hold L as a virtual base (each so); 0 where none does", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    mv a4 s8
    mv s4 a0
    call cxvinfo
    mv a0 a1
    mv s4 a0
    mv s6 a2
    mv s7 a3
    mv s8 a4
    call cxtover
    bgez JF9 a0
    ld NODE_children s4 s9
    lbu NODE_children_len s4 s10
JF1:
    beqz JF8 s10
    ld 0 s9 a0
    call cxtisbn
    beqz JF2 a0
    ld 0 s9 a0
    call cxzisv
    bnez JF2 a0
    ld 0 s9 a0
    call cxtbnode
    mv a0 s11
    mv s11 a0
    mv s5 a1
    call cxyisvb
    beqz JF2 a0
    mv s11 a0
    mv s5 a1
    mv s6 a2
    mv s7 a3
    mv s8 a4
    call cxjfo
    bnez JF7 a0
JF2:
    addi 8 s9 s9
    addi -1 s10 s10
    j JF1
JF7:
    leave8
JF8:
    li 0 a0
    leave8
JF9:
    mv s4 a0
    leave8
", 6)
. cfn('cxjfi', "a0 the index j of the function named a1 (a2 bytes; a destructor's ~... or deleting ~...) among the virtual functions of the struct of entry\na0 in its slots' order, a destructor once (its deleting one's slot not counted), the vcall offset's place in its group; -1 where none", "
    ld 24 a0 t0
    ld 16 a0 t1
    li 0 a0
    li 0 t2
    li 0 a3
    lbu 0 a1 t3
    li 126 t4
    beq rel:JI1 t4 t3
    li 9 t4
    bltu rel:JI2 t4 a2
    li 0 t5
JIA:
    li 9 t4
    bgeu rel:JI1 t4 t5
    add t5 a1 t6
    lbu 0 t6 t6
    la cxj_s a4
    addi $off{del} a4 a4
    add t5 a4 a4
    lbu 0 a4 a4
    bne rel:JI2 a4 t6
    addi 1 t5 t5
    j JIA
JI1:
    li 1 a3
JI2:
    bgeu rel:JI9 t1 t2
    li 24 t3
    mul t3 t2 t3
    add t3 t0 t3
    ld 16 t3 t4
    beqz JI8 t4
    ld 8 t3 t5
    beqz JI3 a3
    lbu 0 t5 t6
    li 126 a4
    beq rel:JI7 a4 t6
    j JI6
JI3:
    bne rel:JI6 t4 a2
    li 0 t6
JI4:
    bgeu rel:JI7 t4 t6
    add t6 t5 a4
    lbu 0 a4 a4
    add t6 a1 a5
    lbu 0 a5 a5
    bne rel:JI6 a4 a5
    addi 1 t6 t6
    j JI4
JI6:
    addi 1 a0 a0
JI8:
    addi 1 t2 t2
    j JI2
JI7:
    ret
JI9:
    li -1 a0
    ret
", 6);
$p0 .= cfn('cxjnf', "a0 the count of the virtual functions of the struct of entry a0 (its slots, a destructor's two one)", "
    ld 24 a0 t0
    ld 16 a0 t1
    li 0 a0
JN1:
    beqz JN9 t1
    ld 16 t0 t2
    beqz JN2 t2
    addi 1 a0 a0
JN2:
    addi 24 t0 t0
    addi -1 t1 t1
    j JN1
JN9:
    ret
", 6)
. cfn('cxjvth', "a0 the leaf P::virtual thunk L f of the struct P a0's virtual thunk for its virtual base L a1, of its method f (a2, a3 bytes): cxtthunk's,\nits name and the noted thunk's virtual thunk ...", "
    enter5
    mv a0 s4
    call cxtthunk
    mv a0 s5
    la cxt_np t0
    ld 0 t0 t1
    addi -1 t1 t1
    la cxt_pt t2
    li 48 t3
    mul t3 t1 t3
    add t3 t2 s6
" . txt('virt', 'a0', 'a1') . "
    ld 32 s6 a2
    ld 40 s6 a3
    mv s5 a4
    call cxvcat
    sd 32 a0 s6
    sd 40 a1 s6
    mv a0 s7
    mv a1 s8
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    addi -1 a1 a1
" . txt('cc', 'a2', 'a3') . "
    mv s5 a4
    call cxvcat
    mv s7 a2
    mv s8 a3
    mv s5 a4
    call cxvcat
    sd NODE_content a0 s5
    sb NODE_content_len a1 s5
    mv s5 a0
    leave5
", 6)
. cfn('cxjslot', "a0 the leaf of slot a1 of the subobject at the level a0 of cxt_ps where it is a virtual base L of the class most derived S (level 1):\nL's own function where it is the final one (cxjfo), else its final overrider P's virtual thunk (P's slot __cxa_pure_virtual: that);\nelse 0 (cxtslot's walk then)", "
    enter8
    mv a0 s4
    mv a1 s5
    li 1 t0
    bne rel:JS0 t0 s4
    la cxt_ps t0
    ld 0 t0 s6
    ld 16 t0 s7
    mv s6 a0
    mv s7 a1
    call cxyisvb
    beqz JS0 a0
    la cxt_ps t0
    ld 24 t0 t1
    ld 24 t1 t0
    li 24 t2
    mul t2 s5 t2
    add t2 t0 s8
    ld 8 s8 s9
    ld 16 s8 s10
    li 0 s11
    bnez JS1 s10
    ld -16 s8 s9
    ld -8 s8 s10
    li 1 s11
JS1:
    mv s6 a0
    mv s7 a1
    mv s9 a2
    mv s10 a3
    mv s11 a4
    call cxjfo
    beqz JS8 a0
    mv a0 s4
    call cxvinfo
    mv a0 s5
    mv s4 a0
    mv s5 a1
    mv s9 a2
    mv s10 a3
    mv s11 a4
    call cxtover
    ld 24 s5 t1
    li 24 t2
    mul t2 a0 t2
    add t2 t1 s8
    ld 0 s8 s10
    ld NODE_content s10 a0
    lbu NODE_content_len s10 a1
" . txt('pv', 'a2', 'a3') . "
    call streq
    bnez JS7 a0
    ld 8 s8 a2
    ld 16 s8 a3
    beqz JS2 s11
" . txt('del', 'a0', 'a1') . "
    ld -16 s8 a2
    ld -8 s8 a3
    mv s4 a4
    call cxvcat
    mv a0 a2
    mv a1 a3
JS2:
    mv s4 a0
    mv s7 a1
    call cxjvth
    leave8
JS7:
    mv s10 a0
    leave8
JS8:
    ld 0 s8 a0
    leave8
JS0:
    li 0 a0
    leave8
", 6)
. cfn('cxjvc', "the vcall offsets of the vtable group at the level a0 of cxt_ps where it is a virtual base L of the class most derived S (level 1),\nadded to cxt_cv: for each of L's virtual functions, the last first, its final overrider P's offset less L's (cxzvbx), 0 where L's own is", "
    enter8
    li 1 t0
    bne rel:JV9 t0 a0
    la cxt_ps t0
    ld 0 t0 s4
    ld 16 t0 s5
    ld 24 t0 s6
    mv s4 a0
    mv s5 a1
    call cxyisvb
    beqz JV9 a0
    la cxt_cv t0
    ld 0 t0 s7
    ld 16 s6 s8
JV1:
    beqz JV9 s8
    addi -1 s8 s8
    ld 24 s6 t0
    li 24 t1
    mul t1 s8 t1
    add t1 t0 s9
    ld 16 s9 t0
    beqz JV1 t0
    mv s4 a0
    mv s5 a1
    ld 8 s9 a2
    ld 16 s9 a3
    li 0 a4
    call cxjfo
    beqz JV2 a0
    call cxvinfo
    ld 32 a0 a2
    mv s4 a0
    ld 32 s6 a1
    call cxzvbx
    j JV3
JV2:
" . txt('zero', 'a0', 'a1') . "
    call cxvleaf
JV3:
    mv a0 a1
    mv s7 a0
    call cxtadd
    j JV1
JV9:
    leave8
", 6)
. cfn('cxjcv', "the vcall offsets of the row a3 of cxt_tab (the struct C a1's group) in the construction vtable a2 of C in the struct S a0 (C's vptr the\nstruct a4 holds): where the group is a virtual base L of C's, each offset not 0 (C's override) C's place in S less L's (cxzvbx)", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    mv a4 s8
    la cxy_l t0
    slli 3 s7 t1
    add t1 t0 t0
    ld 0 t0 s9
    la cxy_p t0
    add t1 t0 t0
    ld 0 t0 t0
    bne rel:JC9 t0 s9
    mv s5 a0
    mv s9 a1
    call cxyisvb
    beqz JC9 a0
    mv s9 a0
    call cxvinfo
    call cxjnf
    mv a0 s10
    mv s9 a0
    call cxznvb
    la cxt_tab t0
    li 24 t1
    mul t1 s7 t1
    add t1 t0 s7
    ld 16 s7 t1
    neg a0 t2
    add t2 t1 s11
    neg s10 t2
    add t2 s11 s10
JC1:
    bgeu rel:JC9 s11 s10
    ld NODE_children s6 t0
    slli 3 s10 t1
    add t1 t0 s9
    ld 0 s9 t0
    lbu NODE_children_len t0 t1
    beqz JC2 t1
    mv s4 a0
    ld 8 s7 a1
    mv s8 a2
    call cxzvbx
    sd 0 a0 s9
JC2:
    addi 1 s10 s10
    j JC1
JC9:
    leave8
", 6)
. cfn('cxjmode', "cxj_cur for the thunk a3 (a4 bytes) of the struct L a0's function a1 (a2 bytes) that cxtmk makes: a virtual thunk's (its name virtual ...)\nvcall offset's index below the address point, 3 + L's vbase offsets + the function's (cxjfi); else 0", "
    enter5
    mv a0 s4
    mv a1 s5
    mv a2 s6
    la cxj_cur t0
    sd 0 zero t0
    li 8 t0
    bltu rel:JM9 t0 a4
    li 0 t1
JM1:
    bgeu rel:JM2 t0 t1
    add t1 a3 t2
    lbu 0 t2 t2
    la cxj_s t3
    addi $off{virt} t3 t3
    add t1 t3 t3
    lbu 0 t3 t3
    bne rel:JM9 t3 t2
    addi 1 t1 t1
    j JM1
JM2:
    mv s4 a0
    call cxvinfo
    mv s5 a1
    mv s6 a2
    call cxjfi
    bltz JM9 a0
    mv a0 s7
    mv s4 a0
    call cxznvb
    add s7 a0 a0
    addi 3 a0 a0
    la cxj_cur t0
    sd 0 a0 t0
JM9:
    leave5
", 6)
. cfn('cxjself', "a0 self's value as the struct P a1's in cxtmk's thunk, a0 the thunk's (L's address converted): a virtual thunk's (cxj_cur k) self plus\nthe vcall offset k slots below its vptr's address point: : / (cast / P / * pointer) / : (cast / char / * pointer) / (: / self) / + / ...
(a leaf after cast / char / * pointer is text: self in a :)", "
    enter8
    mv a1 s4
    la cxj_cur t0
    ld 0 t0 s5
    beqz JX9 s5
" . txt('colon', 'a0', 'a1') . "
    li 2 a2
    call cxvnode
    mv a0 s8
" . txt('cast', 'a0', 'a1') . "
    li 3 a2
    call cxvnode
    mv a0 s7
" . addleaf('long', 's7') . addleaf('ptr', 's7') . addleaf('ptr', 's7') . "
    mv s8 a0
    mv s7 a1
    call cxvadd
" . addleaf('self', 's8') . txt('colon', 'a0', 'a1') . "
    li 2 a2
    call cxvnode
    mv a0 s6
    mv s6 a0
    mv s8 a1
    call cxvadd
" . addleaf('ptr', 's6') . txt('colon', 'a0', 'a1') . "
    li 3 a2
    call cxvnode
    mv a0 s7
    mv s7 a0
    mv s6 a1
    call cxvadd
" . addleaf('minus', 's7') . "
    mv s5 a0
    call cxvnum
    mv a0 a1
    mv s7 a0
    call cxvadd
" . txt('colon', 'a0', 'a1') . "
    li 2 a2
    call cxvnode
    mv a0 s6
    mv s6 a0
    mv s7 a1
    call cxvadd
" . addleaf('ptr', 's6') . txt('colon', 'a0', 'a1') . "
    li 4 a2
    call cxvnode
    mv a0 s7
" . txt('cast', 'a0', 'a1') . "
    li 2 a2
    call cxvnode
    mv a0 s8
" . addleaf('char', 's8') . addleaf('ptr', 's8') . "
    mv s7 a0
    mv s8 a1
    call cxvadd
" . txt('colon', 'a0', 'a1') . "
    li 1 a2
    call cxvnode
    mv a0 s8
" . addleaf('self', 's8') . "
    mv s7 a0
    mv s8 a1
    call cxvadd
" . addleaf('plus', 's7') . "
    mv s7 a0
    mv s6 a1
    call cxvadd
" . txt('colon', 'a0', 'a1') . "
    li 2 a2
    call cxvnode
    mv a0 s6
" . txt('cast', 'a0', 'a1') . "
    li 2 a2
    call cxvnode
    mv a0 s8
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    addi -1 a1 a1
    call cxvleaf
    mv a0 a1
    mv s8 a0
    call cxvadd
" . addleaf('ptr', 's8') . "
    mv s6 a0
    mv s8 a1
    call cxvadd
    mv s6 a0
    mv s7 a1
    call cxvadd
    mv s6 a0
JX9:
    leave8
", 6);
$p0 .= cfn('cxjdel', "a0 self's value as the struct P a1's in a deleting thunk that cxtmk makes, a2 cxjself's: for a virtual thunk (cxj_cur) self / = / a2 added\nto the method a0 first and : / (cast / P / * pointer) / self (its body reads the vptr after the destructor ran: the vcall offset once), else a2", "
    enter5
    mv a0 s4
    mv a1 s5
    mv a2 s6
    la cxj_cur t0
    ld 0 t0 t0
    beqz JD9 t0
" . txt('self', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s4 a0
    call cxtadd
" . txt('assign', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s4 a0
    call cxtadd
    mv s4 a0
    mv s6 a1
    call cxtadd
" . txt('colon', 'a0', 'a1') . "
    li 2 a2
    call cxvnode
    mv a0 s6
" . txt('cast', 'a0', 'a1') . "
    li 2 a2
    call cxvnode
    mv a0 s7
    ld NODE_content s5 a0
    lbu NODE_content_len s5 a1
    addi -1 a1 a1
    call cxvleaf
    mv a0 a1
    mv s7 a0
    call cxvadd
" . addleaf('ptr', 's7') . "
    mv s6 a0
    mv s7 a1
    call cxvadd
" . addleaf('self', 's6') . "
JD9:
    mv s6 a0
    leave5
", 6);
once(\$t, "\n      cxtallb:\n", "\n$p0$data      cxtallb:\n", 'cxtallb');
# a slot of a virtual base's group: its final overrider's, through a virtual thunk (cxjslot), before cxtslot's walk
at('cxtslot', "enter8\nmv a0 s4\nmv a1 s5", "enter8\nmv a0 s4\nmv a1 s5\nmv s4 a0\nmv s5 a1\ncall cxjslot\nmv a0 s10\nbnez TS7 s10", 'replace');
# a virtual base's group: its vcall offsets before its vbase offsets
at('cxtgroup', "la cxt_ps t0\nld 0 t0 a0\nmv s5 a1\nld 32 s6 a2\nmv s8 a3\nli 0 a4\ncall cxzvbe", "mv s4 a0\ncall cxjvc", 'before');
# a construction vtable's vcall offsets for C's place in S
at('cxycv', "ld 16 s9 t1\nld NODE_children s6 t0\nslli 3 t1 t1\nadd t1 t0 t0\nsd 0 a0 t0", "mv s4 a0\nmv s5 a1\nmv s6 a2\nmv s11 a3\nmv s7 a4\ncall cxjcv", 'after');
# the thunk's kind (cxjmode) and a virtual thunk's self (cxjself)
at('cxtmk', "mv a4 s8\nmv a5 s9", "mv a4 s8\nmv a5 s9\nmv s5 a0\nmv s6 a1\nmv s7 a2\nmv s8 a3\nmv s9 a4\ncall cxjmode", 'replace');
at('cxtmk', "mv s5 a1\ncall cxvadd\nsd 64 s9 sp", "mv s5 a1\ncall cxvadd\nsd 64 s9 sp\nld 64 sp a0\nmv s4 a1\ncall cxjself\nsd 64 a0 sp", 'replace');
# a deleting virtual thunk: self moved once, before the destructor's body
at('cxtmk', "ld 16 sp t1\nsd 56 t1 sp", "ld 32 sp a0\nmv s4 a1\nld 64 sp a2\ncall cxjdel\nsd 64 a0 sp", 'before');
my $adj = cfn('cxjvadj', "cxtthis's move of V to the subobject at offset a0 (its type a1, kept) for the method a2: through a virtual base (cxz_vbi)\nby the vbase offset V's vtable holds (cxzadj), but for the virtual base's own constructor or destructor (cxjstr: a2 named C::C, or C::~C,\nits class's methods named so here), which the most derived class calls before its vptr is set or after: there the offset of the class itself is right", "
    enter5
    mv a0 s4
    mv a1 s5
    la cxz_vbi t0
    ld 0 t0 t1
    beqz JA9 t1
    ld TY_base s5 t0
    lbu NODE_content_len t0 t1
    lbu NODE_content_len a2 t2
    addi 1 t1 t3
    bgeu rel:JA7 t2 t3
    ld NODE_content a2 t4
    add t3 t4 a0
    neg t3 t5
    add t5 t2 a1
    ld NODE_content t0 a2
    mv t1 a3
    call cxjstr
    bnez JA8 a0
JA7:
    mv s4 a0
    mv s5 a1
    call cxzadj
    j JA9
JA8:
    la cxz_vbi t0
    sd 0 zero t0
JA9:
    mv s4 a0
    mv s5 a1
    leave5
", 6);
$adj .= cfn('cxjstr', "cxmstructor's on texts, seen here: 1 if the text a0 (a1 bytes) is the struct's name a2 (a3 bytes, its : too), or its name, a space and\nmore (its constructor), 2 if ~ and its name (its destructor), else 0", "
    mv a1 t0
    mv a3 t1
    mv a0 t2
    mv a2 t3
    beq rel:JR1 t1 t0
    addi 2 t1 t4
    bltu rel:JR3 t4 t0
    add t2 t1 t4
    lbu -1 t4 t4
    li 32 t5
    bne rel:JR3 t5 t4
    addi -1 t1 t1
    j JR1
JR3:
    addi 1 t1 t4
    bne rel:JR9 t4 t0
    lbu 0 t2 t4
    li 126 t5
    bne rel:JR9 t5 t4
    addi 1 t2 t2
    li 2 a2
    j JR2
JR1:
    li 1 a2
JR2:
    beqz JR8 t1
    lbu 0 t2 t4
    lbu 0 t3 t5
    bne rel:JR9 t5 t4
    addi 1 t2 t2
    addi 1 t3 t3
    addi -1 t1 t1
    j JR2
JR8:
    mv a2 a0
    ret
JR9:
    li 0 a0
    ret
", 6);
# (next to cxtthis, where cxzadj is seen)
once(\$t, "\n      cxtthis:\n", "\n$adj      cxtthis:\n", 'cxtthis');
# a method found in a virtual base (cxtthis, n / box / . with box W's): the object moved to it by the vbase offset its vtable
# holds (cxzadj, as a field's and a conversion's), not by the offset of the class laid out alone (step (a) took that)
at('cxtthis', "call cxtoffn\nblez TT9 a0\nmv a1 s9", "call cxtoffn\nblez TT9 a0\nmv s5 a2\ncall cxjvadj\nmv a1 s9", 'replace');
save();

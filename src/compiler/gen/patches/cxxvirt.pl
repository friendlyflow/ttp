# cxxvirt.pl: C++'s virtual functions as the user chose them (M2 Q19 (a),
# 2026-12-20), after cxxbase.pl. csema writes the mark virtual first under
# every virtual function, an override's too, which has its base function's
# name (the variant name of overloads):
#
#   Shape:
#     struct
#     id:
#       int
#     area:
#       virtual
#       const
#       int
#       return
#         0
#
# P0, before P1 (cxvpage, in cxmmeth): each struct with a virtual function,
# or whose base has one, is dynamic. Its slots are its base's first (a
# dynamic base's, cxvinfo), an override (a virtual method of a slot's own
# name) in its base's slot, its new virtuals after, in their order; the mark
# virtual goes (the method's children start one later). Its struct gets:
#   where it is the first dynamic one of its chain (its base has none, or
#   it has none), the vptr: the field _vptr.S: / void / * pointer /
#   * pointer, after struct and base (an empty base stays at 0, csema stops
#   on a base with fields: Q21);
#   its vtable as the Itanium ABI lays it out, a static member (Q13: P1
#   puts it on the page as S::vtable for S): vtable for S: / static /
#   array of void * pointer, 0 (the offset to top), 0 (the RTTI, Q23), then
#   each slot's function's address, : / X::f / & address;
#   in each of its constructors, after the base's constructor's call (or
#   first, after the parameters), the store : / _vptr.R / = / vtable for S
#   / + / 2 (R the struct that holds the vptr), so a virtual call in the
#   base's constructor runs the base's own, as g++.
# The slot of each virtual method (its node) is noted in cxv_tab.
#
# P2, in cxmcall: a call of a virtual method (cxvslot) not named by its class
# (Shape::area, cxv_step from cxmfind) goes through the object's vtable
# (cxvcall): the callee *(*(this) + slot * word), called as a function
# pointer whose type is the method's own (index's call through a pointer:
# abicall, a result in memory in its room), this its first argument. A call
# on an object goes through the vtable too: the object's vptr is its own
# class's, so it calls what g++'s direct call calls.
#
# Without the mark virtual nothing is new.
# Tests: progs/cvirt (ctest), src/cxx tests/m1/virtuals (ff-check), abi.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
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
        die "cxxvirt: $fn: $src found $c times\n" if $c > 1;
        push @hit, [$n, $a] if $c == 1;
    }
    die "cxxvirt: $fn: $src not found once\n" unless @hit == 1;
    my ($n, $a) = @{$hit[0]};
    my $b = asm($n, $new);
    my $r = $where eq 'before' ? "$b$a" : $where eq 'after' ? "$a$b" : $b;
    $e =~ s/^\Q$a\E/$r/m;
    substr($t, $from, $to - $from) = $e;
}

# ---- the texts (P0's in cxmmeth's group: its names are its own) -------------
my @words = (['virtual', 'virtual'], ['base', 'base'], ['vptr', '_vptr.'], ['vtab', 'vtable for '],
    ['cc', '::'], ['set', '='], ['plus', '+'], ['two', '2'], ['zero', '0'], ['static', 'static'],
    ['array', 'array'], ['void', 'void'], ['ptr', '* pointer'], ['addr', '& address'], ['group', ':'],
    ['comment', 'comment'], ['line', 'line'], ['private', 'private'], ['protected', 'protected'],
    ['implicit', 'implicit'], ['default', 'default'], ['explicit', 'explicit'], ['constexpr', 'constexpr'],
    ['colon', ':']);
my @msgs = (['vmany', 'ttpc: more than 255 children in a class with its vptr and vtable:\x20'],
    ['vnob', 'ttpc: a class whose base is not on the page:\x20'],
    ['vloop', 'ttpc: a class that is its own base:\x20'],
    ['vlong', 'ttpc: a name of a class\'s virtual function or vtable over 255 bytes:\x20'],
    ['vslots', 'ttpc: more than 251 virtual functions in a class (its vtable):\x20'],
    ['vtab', 'ttpc: more than 16384 virtual functions or classes with them:\x20'],
    ['vctor', 'ttpc: a constructor with more than 254 children:\x20']);
my (%off, %len);
my $o = 0;
for my $w (@words) { $off{$w->[0]} = $o; $len{$w->[0]} = length $w->[1]; $o += length $w->[1] }
my $wtext = join '', map { $_->[1] } @words;
$wtext =~ s/:/\\x3a/g;
$wtext =~ s/ /\\x20/g;
my $data = "      cxv_s:\n        ascii\n          $wtext\n";
for my $m (@msgs) {
    (my $plain = $m->[1]) =~ s/\\x20/ /g;
    $off{$m->[0]} = $o; $len{$m->[0]} = length $plain; $o += length $plain;
    $data .= "        ascii\n          $m->[1]\n";
}
$data .= "      align\n        8\n";
sub word { my ($w, $reg) = @_; "mv $reg a0\nla cxv_s a1\naddi $off{$w} a1 a1\nli $len{$w} a2\ncall cxmword\n" }
sub txt { my ($w, $p, $l) = @_; "la cxv_s $p\naddi $off{$w} $p $p\nli $len{$w} $l\n" }
sub msg { my ($m, $node) = @_; "la cxv_s a1\naddi $off{$m} a1 a1\nli $len{$m} a2\nld NODE_content $node a3\nlbu NODE_content_len $node a4\ncall die_name\n" }

# ---- the tables -----------------------------------------------------------------
# cxv_st: 40 bytes a struct: its node, its state (1 being worked out, 2 done),
# its slots' count, its slots (24 bytes each: the leaf X::f, the own name f
# and its length), the struct holding its vptr. cxv_tab: 16 bytes a virtual
# method: its node, its slot. cxv_step: 1 where the name cxmfind was last asked for holds :: (Shape::area),
# read there (a node a call makes up may be gone by the call: cxnctor's), taken back to 0 by the call's cxvslot.
# the word (cc_cxxwords: declared on the shared page, make decls)
once(\$t, "base\\x00whole\\x00\\x00\n", "base\\x00whole\\x00virtual\\x00\\x00\n", 'cc_cxxwords');

once(\$t, "\n4:\n", "\n4:\n  cxv_root:\n    reserve\n      8\n  cxv_nst:\n    reserve\n      8\n  cxv_st:\n    reserve\n      655360\n  cxv_ntab:\n    reserve\n      8\n  cxv_tab:\n    reserve\n      262144\n  cxv_step:\n    reserve\n      8\n", 'layer 4');

# ---- P0: in cxmmeth, before cxmpage ----------------------------------------------------
at('cxmmeth', "mv s4 a0\ncall cxmpage", "la cxv_root t0\nsd 0 s4 t0\nmv s4 a0\ncall cxvpage\n", 'before');

my $p0 = cfn('cxvpage', "a0 a page or a layer: its layers, and the structs on it with their virtual functions (cxvinfo)", "
    enter5
    mv a0 s4
    lbu NODE_children_len s4 s5
    ld NODE_children s4 s6
    li 0 s7
VP1:
    bgeu rel:VP9 s5 s7
    slli 3 s7 t0
    add t0 s6 t0
    ld 0 t0 a0
    mv a0 s4
    call is_layer
    beqz VP2 a0
    mv s4 a0
    call cxvpage
    j VP3
VP2:
    mv s4 a0
    call cxmisst
    beqz VP3 a0
    mv s4 a0
    call cxvany
    beqz VP3 a0
    mv s4 a0
    call cxvinfo
VP3:
    slli 3 s7 t0
    add t0 s6 t0
    ld 0 t0 s4
    addi 1 s7 s7
    j VP1
VP9:
    leave5
", 6)
. cfn('cxvany', "1 where the struct a0 has a base or a method marked virtual, else 0: only those get an entry in cxv_st (cxvinfo; a base's on demand), so a page of many plain structs (ctime's cmanytypes, 70000) fills no table", "
    enter5
    mv a0 s4
    call cxvbase
    bnez VY8 a0
    li 1 s5
VY1:
    lbu NODE_children_len s4 t0
    bgeu rel:VY9 t0 s5
    ld NODE_children s4 t0
    slli 3 s5 t1
    add t1 t0 t0
    ld 0 t0 s6
    lbu NODE_children_len s6 t0
    beqz VY7 t0
    ld NODE_children s6 t0
    ld 0 t0 s7
    lbu NODE_children_len s7 t1
    bnez VY7 t1
" . word('virtual', 's7') . "
    bnez VY8 a0
VY7:
    addi 1 s5 s5
    j VY1
VY8:
    li 1 a0
    leave5
VY9:
    li 0 a0
    leave5
", 6)
. cfn('cxvent', "cxv_st's entry of the struct a0: its own, else a new one (state 0)", "
    enter2
    mv a0 s4
    la cxv_nst t0
    ld 0 t0 t1
    la cxv_st t2
    li 0 t3
VE1:
    bgeu rel:VE2 t1 t3
    ld 0 t2 t4
    beq rel:VE9 t4 s4
    addi 40 t2 t2
    addi 1 t3 t3
    j VE1
VE2:
    li32 16384 t4
    bgeu rel:VEX t4 t1
    addi 1 t1 t1
    sd 0 t1 t0
    sd 0 s4 t2
    sd 8 zero t2
    sd 16 zero t2
    sd 24 zero t2
    sd 32 zero t2
VE9:
    mv t2 a0
    leave2
VEX:
" . msg('vtab', 's4'), 6)
. cfn('cxvfind', "the struct named a0 (a1 bytes, no colon) on the page or layer a2 (or a layer of it), else 0", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    lbu NODE_children_len s6 s7
    ld NODE_children s6 s8
    li 0 s9
VF1:
    bgeu rel:VF8 s7 s9
    slli 3 s9 t0
    add t0 s8 t0
    ld 0 t0 s10
    mv s10 a0
    call is_layer
    beqz VF2 a0
    mv s4 a0
    mv s5 a1
    mv s10 a2
    call cxvfind
    bnez VF9 a0
    j VF3
VF2:
    mv s10 a0
    call cxmisst
    beqz VF3 a0
    lbu NODE_content_len s10 t0
    addi 1 s5 t1
    bne rel:VF3 t1 t0
    ld NODE_content s10 a0
    mv s5 a1
    mv s4 a2
    mv s5 a3
    call streq
    beqz VF3 a0
    mv s10 a0
    leave8
VF3:
    addi 1 s9 s9
    j VF1
VF8:
    li 0 a0
VF9:
    leave8
", 6)
. cfn('cxvbase', "the base struct of the struct a0 (its child base / (whole /) B): B's node on the page, else 0 where it has no base", "
    enter3
    mv a0 s4
    lbu NODE_children_len s4 t0
    li 2 t1
    bltu rel:VB0 t1 t0
    ld NODE_children s4 t0
    ld 8 t0 s5
    lbu NODE_children_len s5 t0
    beqz VB0 t0
" . word('base', 's5') . "
    beqz VB0 a0
    lbu NODE_children_len s5 t0
    ld NODE_children s5 t1
    slli 3 t0 t0
    add t0 t1 t1
    ld -8 t1 s6
    ld NODE_content s6 a0
    lbu NODE_content_len s6 a1
    la cxv_root t0
    ld 0 t0 a2
    call cxvfind
    beqz VBX a0
    leave3
VB0:
    li 0 a0
    leave3
VBX:
" . msg('vnob', 's4'), 6)
. cfn('cxvcat', "a0 the text a0 (a1 bytes) then a2 (a3 bytes), a1 its length, in the trees' text (a4 the node a too long one is named by)", "
    enter5
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    mv a4 s8
    add s5 s7 t0
    li 255 t1
    bltu rel:VCX t0 t1
    mv t0 a0
    call cxmbytes
    mv a0 t0
    addi -16 sp sp
    sd 0 t0 sp
    mv s4 a0
    mv t0 a1
    mv s5 a2
    call cxmcopy
    mv s6 a0
    mv s7 a2
    call cxmcopy
    ld 0 sp a0
    addi 16 sp sp
    add s5 s7 a1
    leave5
VCX:
" . msg('vlong', 's8'), 6)
. cfn('cxvleaf', "a0 a new leaf of the text a0 (a1 bytes)", "
    enter2
    mv a0 s4
    mv a1 s5
    call cxmnode
    sd NODE_content s4 a0
    sb NODE_content_len s5 a0
    leave2
", 6)
. cfn('cxvnode', "a0 a new node of the text a0 (a1 bytes) with room for a2 children (none yet)", "
    enter3
    mv a2 s6
    call cxvleaf
    mv a0 s4
    slli 3 s6 a0
    call cxmptrs
    sd NODE_children a0 s4
    mv s4 a0
    leave3
", 6)
. cfn('cxvadd', "a1 added as the last child of a0 (cxvnode's room)", "
    lbu NODE_children_len a0 t0
    ld NODE_children a0 t1
    slli 3 t0 t2
    add t2 t1 t1
    sd 0 a1 t1
    addi 1 t0 t0
    sb NODE_children_len t0 a0
    ret
", 6)
. cfn('cxvnum', "a0 a new leaf of the number a0 (0 to 999) in decimal", "
    enter2
    mv a0 s4
    li 4 a0
    call cxmbytes
    mv a0 s5
    li 0 t2
    li 100 t0
    bltu rel:VN1 t0 s4
    divu t0 s4 t1
    addi 48 t1 t1
    sb 0 t1 s5
    addi 1 t2 t2
    remu t0 s4 s4
VN1:
    li 10 t0
    bnez VN2 t2
    bltu rel:VN3 t0 s4
VN2:
    divu t0 s4 t1
    addi 48 t1 t1
    add t2 s5 t3
    sb 0 t1 t3
    addi 1 t2 t2
    remu t0 s4 s4
VN3:
    addi 48 s4 t1
    add t2 s5 t3
    sb 0 t1 t3
    addi 1 t2 t2
    mv s5 a0
    mv t2 a1
    call cxvleaf
    leave2
", 6)
. cfn('cxvinfo', "the struct a0's entry in cxv_st, worked out (its base's first): its slots, the struct holding its vptr; virtual dropped; a dynamic struct given its vptr, vtable and stores (cxvdyn)", "
    enter8
    mv a0 s4
    call cxvent
    mv a0 s5
    ld 8 s5 t0
    li 2 t1
    beq rel:VI9 t1 t0
    li 1 t1
    beq rel:VIX t1 t0
    sd 8 t1 s5
    li 0 s6
    mv s4 a0
    call cxvbase
    beqz VI1 a0
    call cxvinfo
    mv a0 s6
VI1:
    li 0 s9
    mv s4 s10
    lbu NODE_children_len s4 t0
    beqz VI2 s6
    ld 16 s6 s9
    beqz VI2 s9
    ld 32 s6 s10
VI2:
    add s9 t0 a0
    li 24 t1
    mul t1 a0 a0
    addi 8 a0 a0
    call cxmptrs
    mv a0 s7
    beqz VI3 s9
    ld 24 s6 a0
    mv s7 a1
    li 24 t0
    mul t0 s9 a2
    call cxmcopy
VI3:
    sd 16 s9 s5
    sd 24 s7 s5
    sd 32 s10 s5
    li 1 s8
VI4:
    lbu NODE_children_len s4 t0
    bgeu rel:VI8 t0 s8
    ld NODE_children s4 t0
    slli 3 s8 t1
    add t1 t0 t0
    ld 0 t0 s11
    lbu NODE_children_len s11 t0
    beqz VI7 t0
    ld NODE_children s11 t0
    ld 0 t0 a0
    lbu NODE_children_len a0 t1
    bnez VI7 t1
    mv a0 s6
" . word('virtual', 's6') . "
    beqz VI7 a0
    ld NODE_children s11 t0
    addi 8 t0 t0
    sd NODE_children t0 s11
    lbu NODE_children_len s11 t0
    addi -1 t0 t0
    sb NODE_children_len t0 s11
    mv s5 a0
    mv s11 a1
    call cxvslotin
VI7:
    addi 1 s8 s8
    j VI4
VI8:
    li 2 t0
    sd 8 t0 s5
    ld 16 s5 t0
    beqz VI9 t0
    mv s4 a0
    mv s5 a1
    call cxvdyn
VI9:
    mv s5 a0
    leave8
VIX:
" . msg('vloop', 's4'), 6)
. cfn('cxvslotin', "the virtual method a1 of the struct of entry a0 put in its slots: a slot of its own name taken (an override), else a new one; its slot noted in cxv_tab", "
    enter8
    mv a0 s4
    mv a1 s5
    ld 0 s4 t0
    ld NODE_content t0 s10
    lbu NODE_content_len t0 s11
    addi -1 s11 s11
    ld NODE_content s5 s6
    lbu NODE_content_len s5 s7
    addi -1 s7 s7
    ld 16 s4 s9
    li 0 s8
VS1:
    bgeu rel:VS5 s9 s8
    ld 24 s4 t0
    li 24 t1
    mul t1 s8 t1
    add t1 t0 t0
    ld 16 t0 t1
    bne rel:VS2 s7 t1
    ld 8 t0 a0
    mv s7 a1
    mv s6 a2
    mv s7 a3
    call streq
    bnez VS6 a0
VS2:
    addi 1 s8 s8
    j VS1
VS5:
    addi 1 s9 s9
    sd 16 s9 s4
VS6:
    mv s10 a0
    mv s11 a1
" . txt('cc', 'a2', 'a3') . "
    mv s5 a4
    call cxvcat
    mv s5 a4
    mv s6 a2
    mv s7 a3
    call cxvcat
    call cxvleaf
    ld 24 s4 t0
    li 24 t1
    mul t1 s8 t1
    add t1 t0 t0
    sd 0 a0 t0
    sd 8 s6 t0
    sd 16 s7 t0
    la cxv_ntab t0
    ld 0 t0 t1
    li32 16384 t2
    bgeu rel:VSX t2 t1
    la cxv_tab t2
    slli 4 t1 t3
    add t3 t2 t2
    sd 0 s5 t2
    sd 8 s8 t2
    addi 1 t1 t1
    sd 0 t1 t0
    leave8
VSX:
" . msg('vtab', 's5'), 6)
. cfn('cxvdyn', "the dynamic struct a0 (its entry a1): its vptr field where it holds it, its vtable a static member, a vptr store in each of its constructors", "
    enter8
    mv a0 s4
    mv a1 s5
    ld 16 s5 t0
    li 251 t1
    bltu rel:VDY t0 t1
    ld NODE_content s4 s10
    lbu NODE_content_len s4 s11
    addi -1 s11 s11
    lbu NODE_children_len s4 s6
    addi 2 s6 a0
    li 255 t0
    bltu rel:VDX a0 t0
    slli 3 a0 a0
    call cxmptrs
    mv a0 s7
    ld NODE_children s4 s8
    li 0 s9
    ld 0 s8 t0
    sd 0 t0 s7
    li 1 t3
    li 1 s9
    li 2 t0
    bltu rel:VD1 t0 s6
    ld 8 s8 a0
    lbu NODE_children_len a0 t0
    beqz VD1 t0
" . word('base', 'a0') . "
    beqz VD1 a0
    ld 8 s8 t0
    sd 8 t0 s7
    li 2 s9
VD1:
    mv s9 s8
    ld 32 s5 t0
    bne rel:VD3 s4 t0
" . txt('vptr', 'a0', 'a1') . "
    mv s10 a2
    mv s11 a3
    mv s4 a4
    call cxvcat
    la cxv_s a2
    addi $off{colon} a2 a2
    li 1 a3
    mv s4 a4
    call cxvcat
    li 3 a2
    call cxvnode
    mv a0 s6
" . txt('void', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s6 a0
    call cxvadd
" . txt('ptr', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s6 a0
    call cxvadd
" . txt('ptr', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s6 a0
    call cxvadd
    slli 3 s8 t0
    add t0 s7 t0
    sd 0 s6 t0
    addi 1 s8 s8
VD3:
    lbu NODE_children_len s4 t2
    ld NODE_children s4 t3
VD4:
    bgeu rel:VD5 t2 s9
    slli 3 s9 t0
    add t0 t3 t0
    ld 0 t0 t1
    slli 3 s8 t0
    add t0 s7 t0
    sd 0 t1 t0
    addi 1 s9 s9
    addi 1 s8 s8
    j VD4
VD5:
    mv s5 a0
    call cxvtab
    slli 3 s8 t0
    add t0 s7 t0
    sd 0 a0 t0
    addi 1 s8 s8
    sd NODE_children s7 s4
    sb NODE_children_len s8 s4
    li 1 s9
VD6:
    bgeu rel:VD9 s8 s9
    slli 3 s9 t0
    add t0 s7 t0
    ld 0 t0 a0
    mv s4 a1
    call cxmstructor
    li 1 t0
    bne rel:VD7 t0 a0
    slli 3 s9 t0
    add t0 s7 t0
    ld 0 t0 a0
    mv s4 a1
    mv s5 a2
    call cxvstore
VD7:
    addi 1 s9 s9
    j VD6
VD9:
    leave8
VDX:
" . msg('vmany', 's4') . "
VDY:
" . msg('vslots', 's4'), 6)
. cfn('cxvtab', "the vtable of the struct of entry a0, a new child: vtable for S: / static / array / void / * pointer / n + 2 / 0 / 0 / : / X::f / & address ... (its slots)", "
    enter8
    mv a0 s4
    ld 0 s4 t0
    ld NODE_content t0 s10
    lbu NODE_content_len t0 s11
    addi -1 s11 s11
" . txt('vtab', 'a0', 'a1') . "
    mv s10 a2
    mv s11 a3
    ld 0 s4 a4
    call cxvcat
    la cxv_s a2
    addi $off{colon} a2 a2
    li 1 a3
    ld 0 s4 a4
    call cxvcat
    ld 16 s4 a2
    addi 4 a2 a2
    call cxvnode
    mv a0 s5
" . txt('static', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s5 a0
    call cxvadd
" . txt('array', 'a0', 'a1') . "
    li 3 a2
    call cxvnode
    mv a0 s6
    mv s6 a1
    mv s5 a0
    call cxvadd
" . txt('void', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s6 a0
    call cxvadd
" . txt('ptr', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s6 a0
    call cxvadd
    ld 16 s4 a0
    addi 2 a0 a0
    call cxvnum
    mv a0 a1
    mv s6 a0
    call cxvadd
" . txt('zero', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s5 a0
    call cxvadd
" . txt('zero', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s5 a0
    call cxvadd
    li 0 s7
VT1:
    ld 16 s4 t0
    bgeu rel:VT9 t0 s7
" . txt('group', 'a0', 'a1') . "
    li 2 a2
    call cxvnode
    mv a0 s6
    mv s6 a1
    mv s5 a0
    call cxvadd
    ld 24 s4 t0
    li 24 t1
    mul t1 s7 t1
    add t1 t0 t0
    ld 0 t0 a1
    mv s6 a0
    call cxvadd
" . txt('addr', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s6 a0
    call cxvadd
    addi 1 s7 s7
    j VT1
VT9:
    mv s5 a0
    leave8
", 6)
. cfn('cxvmark', "1 if the leaf a0 is a mark csema writes first under a method (private, protected, implicit, default, explicit, constexpr), else 0", "
    enter1
    mv a0 s4
" . join('', map { word($_, 's4') . "    bnez VM1 a0\n" } qw(private protected implicit default explicit constexpr)) . "
    li 0 a0
    leave1
VM1:
    li 1 a0
    leave1
", 6)
. cfn('cxvstore', "the constructor a0 of the struct a1 (its entry a2): the store of its vptr after the base's constructor's call, else after its marks and parameters", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    lbu NODE_children_len s4 s7
    ld NODE_children s4 s8
    li 254 t0
    bltu rel:VRX s7 t0
    li 0 s9
VR1:
    bgeu rel:VR2 s7 s9
    slli 3 s9 t0
    add t0 s8 t0
    ld 0 t0 a0
    lbu NODE_children_len a0 t1
    bnez VR2 t1
    call cxvmark
    beqz VR2 a0
    addi 1 s9 s9
    j VR1
VR2:
    bgeu rel:VR3 s7 s9
    slli 3 s9 t0
    add t0 s8 t0
    ld 0 t0 a0
    lbu NODE_children_len a0 t1
    beqz VR3 t1
    lbu NODE_content_len a0 t1
    beqz VR3 t1
    ld NODE_content a0 t2
    add t1 t2 t2
    lbu -1 t2 t2
    li 58 t3
    bne rel:VR3 t3 t2
    addi 1 s9 s9
    j VR2
VR3:
    mv s9 s10
VR4:
    bgeu rel:VR8 s7 s10
    slli 3 s10 t0
    add t0 s8 t0
    ld 0 t0 s11
    lbu NODE_children_len s11 t0
    beqz VR5 t0
" . word('comment', 's11') . "
    bnez VR6 a0
" . word('line', 's11') . "
    bnez VR6 a0
VR5:
    mv s5 a0
    call cxvbase
    beqz VR8 a0
    lbu NODE_content_len a0 t0
    addi -1 t0 t0
    lbu NODE_content_len s11 t1
    bltu rel:VR8 t0 t1
    beq rel:VR7 t1 t0
    ld NODE_content s11 t2
    add t0 t2 t2
    lbu 0 t2 t2
    li 32 t3
    bne rel:VR8 t3 t2
VR7:
    ld NODE_content a0 a0
    mv t0 a1
    ld NODE_content s11 a2
    mv t0 a3
    call streq
    beqz VR8 a0
    addi 1 s10 s9
    j VR8
VR6:
    addi 1 s10 s10
    j VR4
VR8:
    call cxvset
    mv a0 s10
    addi 1 s7 a0
    slli 3 a0 a0
    call cxmptrs
    mv a0 s11
    li 0 t0
VR9:
    bgeu rel:VRA s9 t0
    slli 3 t0 t1
    add t1 s8 t2
    ld 0 t2 t2
    add t1 s11 t3
    sd 0 t2 t3
    addi 1 t0 t0
    j VR9
VRA:
    slli 3 s9 t1
    add t1 s11 t3
    sd 0 s10 t3
VRB:
    bgeu rel:VRC s7 t0
    slli 3 t0 t1
    add t1 s8 t2
    ld 0 t2 t2
    addi 8 t1 t1
    add t1 s11 t3
    sd 0 t2 t3
    addi 1 t0 t0
    j VRB
VRC:
    sd NODE_children s11 s4
    addi 1 s7 s7
    sb NODE_children_len s7 s4
    leave8
VRX:
" . msg('vctor', 's4'), 6)
. cfn('cxvset', "s6 the entry of a struct S: a0 a new node : / _vptr.R / = / vtable for S / + / 2 (R the struct holding its vptr)", "
    enter5
    mv s6 s4
" . txt('group', 'a0', 'a1') . "
    li 5 a2
    call cxvnode
    mv a0 s5
    ld 32 s4 t0
    ld NODE_content t0 a2
    lbu NODE_content_len t0 a3
    addi -1 a3 a3
" . txt('vptr', 'a0', 'a1') . "
    ld 32 s4 a4
    call cxvcat
    call cxvleaf
    mv a0 a1
    mv s5 a0
    call cxvadd
" . txt('set', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s5 a0
    call cxvadd
    ld 0 s4 t0
    ld NODE_content t0 a2
    lbu NODE_content_len t0 a3
    addi -1 a3 a3
" . txt('vtab', 'a0', 'a1') . "
    ld 0 s4 a4
    call cxvcat
    call cxvleaf
    mv a0 a1
    mv s5 a0
    call cxvadd
" . txt('plus', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s5 a0
    call cxvadd
" . txt('two', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s5 a0
    call cxvadd
    mv s5 a0
    leave5
", 6);
once(\$t, "\n      cxmisst:\n", "\n$p0$data      cxmisst:\n", 'cxmisst');

# ---- P2: a virtual method's call through the vtable ------------------------------------
# cxmfind notes whether the name it is asked for is qualified (Shape::area calls directly)
at('cc/cxmfind', "enter3\nmv a0 s4\nmv a1 s5", "la cxv_step t0\nli 0 t1\nsd 0 t1 t0\nbeqz CXQ9 a1\nld NODE_content a1 t1\nlbu NODE_content_len a1 t2\nCXQ1:\nli 2 t3\nbltu rel:CXQ9 t3 t2\nlbu 0 t1 t3\nli 32 t4\nbeq rel:CXQ9 t4 t3\nli 58 t4\nbne rel:CXQ2 t4 t3\nlbu 1 t1 t3\nbne rel:CXQ2 t4 t3\nli 1 t3\nsd 0 t3 t0\nj CXQ9\nCXQ2:\naddi 1 t1 t1\naddi -1 t2 t2\nj CXQ1\nCXQ9:\n", 'before');
my $p2 = cfn('cxvslot', "the slot of the virtual method a0 (cxv_tab), or -1: -1 too where cxv_step says the name held :: (the call names the method's class); cxv_step back to 0", "
    la cxv_step t0
    ld 0 t0 t1
    li 0 t2
    sd 0 t2 t0
    bnez VL9 t1
    la cxv_ntab t0
    ld 0 t0 t1
    la cxv_tab t2
VL4:
    beqz VL9 t1
    ld 0 t2 t3
    beq rel:VL5 t3 a0
    addi 16 t2 t2
    addi -1 t1 t1
    j VL4
VL5:
    ld 8 t2 a0
    ret
VL9:
    li -1 a0
    ret
", 6)
. cfn('cxvcall', "the call of the virtual method a0 in its slot a1 on the object whose address V holds, the fake call node a2 holding its arguments: through the vtable, *(*(V) + slot * word), a function pointer of the method's type (index's call through a pointer)", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s9
    call getty
    mv a0 s10
    li TY_FUNC a0
    mv s4 a1
    li 0 a2
    call newtype
    mv a0 a1
    li TY_ADDRESS a0
    li 0 a2
    call newtype
    mv a0 s7
    call abiroomp
    mv a0 s8
    call push
    li TY_LONG a0
    call load
    li TY_LONG a0
    call tsize
    mul a0 s5 a0
    beqz VC1 a0
    li R_t1 a1
    call li
    la cc_add_t1 a0
    call seq
VC1:
    li TY_LONG a0
    call load
    call popt0
    call push
    li 0 a0
    li R_a0 a1
    call li
    la cc_add_t0 a0
    call seq
    mv s10 a0
    call setty
    la cxm_arg t0
    li 1 t1
    sd 0 t1 t0
    mv s9 a0
    li 0 a1
    call args
    call abion
    beqz VCX t0
    mv s4 a0
    call isvafn
    mv a0 s11
    ld NODE_children s4 a0
    lbu NODE_children_len s4 t1
    slli 3 t1 t1
    add t1 a0 a1
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    call typerun
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
    bgez VC2 a0
    li TY_LONG a0
VC2:
    mv a0 s6
    li 1 a0
    li 0 a1
    mv s8 a2
    mv s11 a3
    li 0 a4
    mv s6 a5
    call abicall
    mv s8 a0
    mv s6 a1
    call cxmfptmp
    mv s6 a0
    call setty
    leave8
VCX:
    mv s4 a0
    call bad
", 6);
once(\$t, "\n      cxmfind:\n", "\n$p2      cxmfind:\n", 'cc cxmfind');
at('cc/cxmcall', "la cxm_arg t0\nli 1 t1\nsd 0 t1 t0\nmv sp a0\nmv s5 a1\ncall call\naddi 64 sp sp",
"mv s5 a0\ncall cxvslot\nbltz MCV a0\nmv a0 a1\nmv s5 a0\nmv sp a2\ncall cxvcall\nj MCW\nMCV:\nla cxm_arg t0\nli 1 t1\nsd 0 t1 t0\nmv sp a0\nmv s5 a1\ncall call\nMCW:\naddi 64 sp sp", 'replace');
save();

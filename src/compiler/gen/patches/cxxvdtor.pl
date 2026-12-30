# cxxvdtor.pl: C++'s virtual destructors and pure virtual functions as the
# user chose them (M2 Q20 (a), 2026-12-20), after cxxvirt.pl. csema writes
# the mark virtual first under a virtual destructor (C++'s own one too,
# ~Tri: / virtual / implicit), and the mark pure after virtual for a pure
# virtual function, which keeps its body where it has one:
#
#   ~Shape:                   area:
#     virtual                   virtual
#     gone                      pure
#     +=                        const
#     1                         int
#
# P0 (cxvinfo's cxwslot, in place of cxvslotin): a destructor takes two slots
# of the vtable, its base destructor's (by the ~ of its name: ~Square in
# ~Shape's) or the next two: the destructor itself (Itanium's D1), then the
# one that deletes (D0), which ttpc makes, a method of the class:
#
#   deleting ~Square:
#     void
#     Square::~Square         (the destructor, called as a function: no
#       this                   vtable)
#     operator delete         (the class's own Square::operator delete where
#       this                   the page has it, Q10's rule)
#
# A pure function's slot (both of a pure destructor, whose deleting one is
# made all the same: delete through its class's pointer calls that slot) holds
# __cxa_pure_virtual, the C++ runtime's (csema's prelude): a call of it ends
# the program, as libsupc++'s. A destructor of a dynamic class stores its
# vptr first (cxvdyn's cxvstore, as a constructor's), so that a virtual call
# while a base part is destroyed runs the base's own, as g++. A base's
# destructor called by its name alone (~Shape / ., cxbbare: the base part's
# destruction) is called directly (cxv_dir, read by cxvslot).
#
# P2 (cxndel): delete / p of a class whose destructor is virtual calls the
# object's deleting destructor through the vtable (its slot after the
# destructor's), which runs the destructor of the object's own class and
# frees it with that class's operator delete; nothing where p is 0.
#
# Without the marks nothing is new.
# Tests: progs/cvdtor (ctest), src/cxx tests/m1/virtdtors and purecall
# (ff-check), tests/stop/abs*.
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
        die "cxxvdtor: $fn: $src found $c times\n" if $c > 1;
        push @hit, [$n, $a] if $c == 1;
    }
    die "cxxvdtor: $fn: $src not found once\n" unless @hit == 1;
    my ($n, $a) = @{$hit[0]};
    my $b = asm($n, $new);
    my $r = $where eq 'before' ? "$b$a" : $where eq 'after' ? "$a$b" : $b;
    $e =~ s/^\Q$a\E/$r/m;
    substr($t, $from, $to - $from) = $e;
}

# ---- the texts ---------------------------------------------------------------------
my @words = (['pure', 'pure'], ['del', 'deleting '], ['pv', '__cxa_pure_virtual'], ['void', 'void'],
    ['this', 'this'], ['od', 'operator delete'], ['cc', '::'], ['colon', ':']);
my @msgs = (['wmany', 'ttpc: more than 255 children in a class with its deleting destructor:\x20'],
    ['wtab', 'ttpc: more than 16384 virtual functions or classes with them:\x20'],
    ['wpair', 'ttpc: more than 16384 virtual destructors:\x20']);
my (%off, %len);
my $o = 0;
for my $w (@words) { $off{$w->[0]} = $o; $len{$w->[0]} = length $w->[1]; $o += length $w->[1] }
my $wtext = join '', map { $_->[1] } @words;
$wtext =~ s/:/\\x3a/g;
$wtext =~ s/ /\\x20/g;
my $data = "      cxw_s:\n        ascii\n          $wtext\n";
for my $m (@msgs) {
    (my $plain = $m->[1]) =~ s/\\x20/ /g;
    $off{$m->[0]} = $o; $len{$m->[0]} = length $plain; $o += length $plain;
    $data .= "        ascii\n          $m->[1]\n";
}
$data .= "      align\n        8\n";
sub word { my ($w, $reg) = @_; "mv $reg a0\nla cxw_s a1\naddi $off{$w} a1 a1\nli $len{$w} a2\ncall cxmword\n" }
sub txt { my ($w, $p, $l) = @_; "la cxw_s $p\naddi $off{$w} $p $p\nli $len{$w} $l\n" }
sub msg { my ($m, $node) = @_; "la cxw_s a1\naddi $off{$m} a1 a1\nli $len{$m} a2\nld NODE_content $node a3\nlbu NODE_content_len $node a4\ncall die_name\n" }

# the word (cc_cxxwords: declared on the shared page, make decls)
once(\$t, "whole\\x00virtual\\x00\\x00\n", "whole\\x00virtual\\x00pure\\x00\\x00\n", 'cc_cxxwords');

# cxv_dir: 1 while cxbbare calls a base's constructor or destructor (cxvslot: a direct call); cxw_t: 16 bytes a
# virtual destructor, its node and its deleting destructor's
once(\$t, "\n4:\n", "\n4:\n  cxv_dir:\n    reserve\n      8\n  cxw_n:\n    reserve\n      8\n  cxw_t:\n    reserve\n      262144\n", 'layer 4');

# ---- P0: the slots of destructors and pure functions ---------------------------------
at('cxvinfo', "mv s5 a0\nmv s11 a1\ncall cxvslotin", "mv s11 a0\ncall cxwmark\nmv a0 a2\nmv s5 a0\nmv s11 a1\ncall cxwslot", 'replace');
# a destructor of a dynamic class stores its vptr too (cxmstructor: 1 a constructor, 2 the destructor)
at('cxvdyn', "li 1 t0\nbne rel:VD7 t0 a0", "beqz VD7 a0", 'replace');

my $p0 = cfn('cxwmark', "1 where the method a0's first child is the mark pure (dropped), else 0", "
    enter2
    mv a0 s4
    lbu NODE_children_len s4 t0
    beqz WM9 t0
    ld NODE_children s4 t0
    ld 0 t0 s5
    lbu NODE_children_len s5 t1
    bnez WM9 t1
" . word('pure', 's5') . "
    beqz WM9 a0
    ld NODE_children s4 t0
    addi 8 t0 t0
    sd NODE_children t0 s4
    lbu NODE_children_len s4 t0
    addi -1 t0 t0
    sb NODE_children_len t0 s4
    li 1 a0
    leave2
WM9:
    li 0 a0
    leave2
", 6)
. cfn('cxwtab', "the virtual method a0 noted in cxv_tab with its slot a1", "
    la cxv_ntab t0
    ld 0 t0 t1
    li32 16384 t2
    bgeu rel:WTX t2 t1
    la cxv_tab t2
    slli 4 t1 t3
    add t3 t2 t2
    sd 0 a0 t2
    sd 8 a1 t2
    addi 1 t1 t1
    sd 0 t1 t0
    ret
WTX:
" . msg('wtab', 'a0'), 6)
. cfn('cxwpair', "the virtual destructor a0 noted in cxw_t with its deleting destructor a1", "
    la cxw_n t0
    ld 0 t0 t1
    li32 16384 t2
    bgeu rel:WPX t2 t1
    la cxw_t t2
    slli 4 t1 t3
    add t3 t2 t2
    sd 0 a0 t2
    sd 8 a1 t2
    addi 1 t1 t1
    sd 0 t1 t0
    ret
WPX:
" . msg('wpair', 'a0'), 6)
. cfn('cxwset', "slot a1 of the struct of entry a0: the leaf a2, the own name a3 (a4 bytes)", "
    ld 24 a0 t0
    li 24 t1
    mul t1 a1 t1
    add t1 t0 t0
    sd 0 a2 t0
    sd 8 a3 t0
    sd 16 a4 t0
    ret
", 6)
. cfn('cxwfnd', "the node named a0 (a1 bytes, then a colon) on the page or layer a2 (or a layer of it), else 0", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    lbu NODE_children_len s6 s7
    ld NODE_children s6 s8
    li 0 s9
WF1:
    bgeu rel:WF8 s7 s9
    slli 3 s9 t0
    add t0 s8 t0
    ld 0 t0 s10
    mv s10 a0
    call is_layer
    beqz WF2 a0
    mv s4 a0
    mv s5 a1
    mv s10 a2
    call cxwfnd
    bnez WF9 a0
    j WF3
WF2:
    lbu NODE_content_len s10 t0
    addi 1 s5 t1
    bne rel:WF3 t1 t0
    ld NODE_content s10 a0
    add s5 a0 t1
    lbu 0 t1 t1
    li 58 t2
    bne rel:WF3 t2 t1
    mv s5 a1
    mv s4 a2
    mv s5 a3
    call streq
    beqz WF3 a0
    mv s10 a0
    leave8
WF3:
    addi 1 s9 s9
    j WF1
WF8:
    li 0 a0
WF9:
    leave8
", 6)
. cfn('cxwnew', "the deleting destructor of the virtual destructor a1 of the struct of entry a0, a new method of the struct:\ndeleting ~X: / void / X::~X / this / operator delete / this (X::operator delete where the page has it); a0 its node", "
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
" . txt('del', 'a0', 'a1') . "
    mv s6 a2
    mv s7 a3
    ld 0 s4 a4
    call cxvcat
" . txt('colon', 'a2', 'a3') . "
    ld 0 s4 a4
    call cxvcat
    li 3 a2
    call cxvnode
    mv a0 s8
" . txt('void', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s8 a0
    call cxvadd
    mv s10 a0
    mv s11 a1
" . txt('cc', 'a2', 'a3') . "
    ld 0 s4 a4
    call cxvcat
    mv s6 a2
    mv s7 a3
    ld 0 s4 a4
    call cxvcat
    li 1 a2
    call cxvnode
    mv a0 s9
" . txt('this', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s9 a0
    call cxvadd
    mv s9 a1
    mv s8 a0
    call cxvadd
    mv s10 a0
    mv s11 a1
" . txt('cc', 'a2', 'a3') . "
    ld 0 s4 a4
    call cxvcat
" . txt('od', 'a2', 'a3') . "
    ld 0 s4 a4
    call cxvcat
    mv a0 s6
    mv a1 s7
    la cxv_root t0
    ld 0 t0 a2
    call cxwfnd
    bnez WN1 a0
" . txt('od', 's6', 's7') . "
WN1:
    mv s6 a0
    mv s7 a1
    li 1 a2
    call cxvnode
    mv a0 s9
" . txt('this', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s9 a0
    call cxvadd
    mv s9 a1
    mv s8 a0
    call cxvadd
    ld 0 s4 s9
    lbu NODE_children_len s9 s10
    li 255 t0
    bgeu rel:WNX t0 s10
    addi 1 s10 a0
    slli 3 a0 a0
    call cxmptrs
    mv a0 s11
    ld NODE_children s9 a0
    mv s11 a1
    slli 3 s10 a2
    call cxmcopy
    sd 0 s8 a1
    sd NODE_children s11 s9
    addi 1 s10 s10
    sb NODE_children_len s10 s9
    mv s8 a0
    leave8
WNX:
" . msg('wmany', 's9'), 6)
. cfn('cxwslot', "the virtual method a1 of the struct of entry a0 (a2 1: pure) in its slots: a method's as cxvslotin puts it (pure: __cxa_pure_virtual's address there);\na destructor's in the slot of a destructor (its own name ~...) or the next two, the destructor's then the deleting destructor's (cxwnew)", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    ld NODE_content s5 t0
    lbu 0 t0 t0
    li 126 t1
    beq rel:WS2 t1 t0
    mv s4 a0
    mv s5 a1
    call cxvslotin
    beqz WS9 s6
    la cxv_ntab t0
    ld 0 t0 t1
    addi -1 t1 t1
    la cxv_tab t2
    slli 4 t1 t3
    add t3 t2 t2
    ld 8 t2 s7
" . txt('pv', 'a0', 'a1') . "
    call cxvleaf
    ld 24 s4 t0
    li 24 t1
    mul t1 s7 t1
    add t1 t0 t0
    sd 0 a0 t0
    j WS9
WS2:
    ld NODE_content s5 s10
    lbu NODE_content_len s5 s11
    addi -1 s11 s11
    ld 16 s4 s9
    li 0 s8
WS3:
    bgeu rel:WS5 s9 s8
    ld 24 s4 t0
    li 24 t1
    mul t1 s8 t1
    add t1 t0 t0
    ld 16 t0 t1
    beqz WS4 t1
    ld 8 t0 t2
    lbu 0 t2 t2
    li 126 t3
    beq rel:WS6 t3 t2
WS4:
    addi 1 s8 s8
    j WS3
WS5:
    addi 2 s9 s9
    sd 16 s9 s4
WS6:
    mv s5 a0
    mv s8 a1
    call cxwtab
    mv s4 a0
    mv s5 a1
    call cxwnew
    mv a0 s7
    mv s5 a0
    mv s7 a1
    call cxwpair
    mv s7 a0
    addi 1 s8 a1
    call cxwtab
    beqz WS7 s6
" . txt('pv', 'a0', 'a1') . "
    call cxvleaf
    mv a0 s7
    mv s4 a0
    mv s8 a1
    mv s7 a2
    mv s10 a3
    mv s11 a4
    call cxwset
    mv s4 a0
    addi 1 s8 a1
    mv s7 a2
    li 0 a3
    li 0 a4
    call cxwset
    j WS9
WS7:
    ld 0 s4 t0
    ld NODE_content t0 a0
    lbu NODE_content_len t0 a1
    addi -1 a1 a1
" . txt('cc', 'a2', 'a3') . "
    mv s5 a4
    call cxvcat
    mv s10 a2
    mv s11 a3
    mv s5 a4
    call cxvcat
    call cxvleaf
    mv a0 a2
    mv s4 a0
    mv s8 a1
    mv s10 a3
    mv s11 a4
    call cxwset
    addi 1 s8 s8
    ld 0 s4 t0
    ld NODE_content t0 a0
    lbu NODE_content_len t0 a1
    addi -1 a1 a1
" . txt('cc', 'a2', 'a3') . "
    mv s5 a4
    call cxvcat
" . txt('del', 'a2', 'a3') . "
    mv s5 a4
    call cxvcat
    mv s10 a2
    mv s11 a3
    mv s5 a4
    call cxvcat
    call cxvleaf
    mv a0 a2
    mv s4 a0
    mv s8 a1
    li 0 a3
    li 0 a4
    call cxwset
WS9:
    leave8
", 6);
once(\$t, "\n      cxmisst:\n", "\n$p0$data      cxmisst:\n", 'cxmisst');

# ---- P2: the base's destructor (constructor) by its name alone, called directly; delete through the vtable ----
at('cxvslot', "li 0 t2\nsd 0 t2 t0\nbnez VL9 t1", "li 0 t2\nsd 0 t2 t0\nla cxv_dir t0\nld 0 t0 t3\nsd 0 t2 t0\nor t3 t1 t1\nbnez VL9 t1", 'replace');
at('cxbbare', "mv s4 a0\nmv s5 a1\ncall cxmbare", "la cxv_dir t0\nli 1 t1\nsd 0 t1 t0\nmv s4 a0\nmv s5 a1\ncall cxmbare\nla cxv_dir t0\nsd 0 zero t0", 'replace');
my $p2 = cfn('cxwd0', "the deleting destructor of the virtual destructor a0 (cxw_t), else 0", "
    la cxw_n t0
    ld 0 t0 t1
    la cxw_t t2
WD1:
    beqz WD9 t1
    ld 0 t2 t3
    beq rel:WD5 t3 a0
    addi 16 t2 t2
    addi -1 t1 t1
    j WD1
WD5:
    ld 8 t2 a0
    ret
WD9:
    li 0 a0
    ret
", 6);
once(\$t, "\n      cxvslot:\n", "\n$p2      cxvslot:\n", 'cc cxvslot');
at('cxndel', "ND1:\nbnez ND3 s6\nbeqz ND2 s11", "ND1:\nbnez ND3 s6\nbeqz ND2 s11\nmv s11 a0\ncall cxwd0\nbeqz NDW a0\nmv a0 s7\nmv s5 a0\nli 0 a1\ncall cxnld\nla cxv_step t0\nsd 0 zero t0\nla cxv_dir t0\nsd 0 zero t0\nmv s9 a0\nmv s7 a1\nmv s8 a2\nmv s8 a3\ncall cxnctor\nj ND8\nNDW:", 'replace');
save();

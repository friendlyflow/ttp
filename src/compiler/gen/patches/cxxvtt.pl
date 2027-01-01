# cxxvtt.pl: C++'s virtual bases, step (b) (M2 Q22, batch 3, the user's
# choices of 2026-12-30, provisional), after cxxvirtbase.pl: the base
# variants of constructors and destructors, the VTT and the construction
# vtables. The tree stays as the C++ source has it (Q22b (a)): a class's
# constructor builds each virtual base of its hierarchy first (csema), then
# its bases, a destructor destroys them last.
#
# P0 (cxyvtt, at the end of cxvdyn) for each class S with virtual bases:
#   for each base C of S that is not virtual and has virtual bases, its
#   construction vtable, a static member of S: C's vtable copied, its vbase
#   offsets and each group's offset to top as C's part of an S has them:
#   construction vtable for C-in-S;
#   its VTT, a static member: VTT for S: / static / array / void / * pointer
#   / * pointer / n, each item : / X / + / n (an address point): S's own
#   vtable's first, then for each such base C its construction vtable's
#   (its own, then each group that has virtual bases or is a virtual base's),
#   then S's groups that have virtual bases or are a virtual base's;
#   each constructor and destructor X of S gets its base variant, a method
#   of S that ttpc makes, base X (base S, base S int, base ~S): X's copy,
#   void, a parameter the VTT: / void / * pointer / * pointer / * pointer,
#   without X's marks and without the calls of the virtual bases' own
#   constructors and destructors (the most derived class's are), its vptr
#   stores from the VTT (the VTT / i) where its VTT has the group;
#   in X and in base X the call of such a base C's constructor or
#   destructor (C / args, ~C / .) calls its base variant: base C / : (VTT
#   for S / + / k) / args (: / the VTT / + / k in base X), k where the
#   VTT has C's part.
# A virtual base whose class has virtual bases, a base whose own base has
# virtual bases and a base that overrides a function of its virtual base
# are not yet (csema stops: the VTT in a VTT, the vcall offsets of (c)).
# The secondary vptrs are in the vtable's group order, not Itanium's (a
# virtual base's where the walk first meets it): the same in ttpc's code
# throughout, another layout than g++'s VTT for a class with several.
# (Its names are cxy*, but cxyvfix and cxyv_s: cxxnest.pl has cxyfix and
# cxy_s, and a second of one name took their place: progs/cnested.)
# Tests: src/cxx tests/m1/vbasevtt (ff-check), progs/cnested (ctest).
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
        die "cxxvtt: $fn: $src found $c times\n" if $c > 1;
        push @hit, [$n, $a] if $c == 1;
    }
    die "cxxvtt: $fn: $src not found once\n" unless @hit == 1;
    my ($n, $a) = @{$hit[0]};
    my $b = asm($n, $new);
    my $r = $where eq 'before' ? "$b$a" : $where eq 'after' ? "$a$b" : $b;
    $e =~ s/^\Q$a\E/$r/m;
    substr($t, $from, $to - $from) = $e;
}

# ---- the texts -----------------------------------------------------------------
my @words = (['vtt', 'VTT for '], ['cvt', 'construction vtable for '], ['in', '-in-'], ['vtab', 'vtable for '],
    ['cc', '::'], ['colon', ':'], ['plus', '+'], ['base', 'base '], ['thec', 'the VTT:'], ['void', 'void'],
    ['ptr', '* pointer'], ['static', 'static'], ['array', 'array'], ['dot', '.']);
my @msgs = (['ymany', 'ttpc: more than 200 children in a class with virtual bases (its VTT, construction vtables and base variants to come):\x20'],
    ['ynov', 'ttpc: a base with virtual bases and no vtable:\x20']);
my (%off, %len);
my $o = 0;
for my $w (@words) { $off{$w->[0]} = $o; $len{$w->[0]} = length $w->[1]; $o += length $w->[1] }
# (the VTT, the parameter's name: thec's text without its colon)
$off{the} = $off{thec}; $len{the} = $len{thec} - 1;
my $wtext = join '', map { $_->[1] } @words;
$wtext =~ s/:/\\x3a/g;
$wtext =~ s/ /\\x20/g;
my $data = "      cxyv_s:\n        ascii\n          $wtext\n";
for my $m (@msgs) {
    (my $plain = $m->[1]) =~ s/\\x20/ /g;
    $plain =~ s/\\'/'/g;
    $off{$m->[0]} = $o; $len{$m->[0]} = length $plain; $o += length $plain;
    (my $a = $m->[1]) =~ s/:\\x20$/\\x3a\\x20/;
    $data .= "        ascii\n          $a\n";
}
$data .= "      align\n        8\n";
sub txt { my ($w, $p, $l) = @_; "la cxyv_s $p\naddi $off{$w} $p $p\nli $len{$w} $l\n" }
sub msg { my ($m, $node) = @_; "la cxyv_s a1\naddi $off{$m} a1 a1\nli $len{$m} a2\nld NODE_content $node a3\nlbu NODE_content_len $node a4\ncall die_name\n" }
# a leaf of the text $w added to the node in $reg
sub addleaf { my ($w, $reg) = @_; txt($w, 'a0', 'a1') . "call cxvleaf\nmv a0 a1\nmv $reg a0\ncall cxvadd\n" }

# cxy_l, cxy_p: for each row of cxt_tab (a vtable group), the class L of its subobject and the class at level 1 of its walk
# (the base of the most derived class that holds it)
once(\$t, "\n4:\n", "\n4:\n  cxy_l:\n    reserve\n      131072\n  cxy_p:\n    reserve\n      131072\n", 'layer 4');

# ---- P0 --------------------------------------------------------------------------
my $p0 = cfn('cxyisvb', "1 if the struct node a0 has a virtual base node naming the struct node a1, else 0", "
    enter3
    ld NODE_children a0 s4
    lbu NODE_children_len a0 s6
    mv a1 s5
YB1:
    beqz YB8 s6
    ld 0 s4 a0
    call cxzisv
    beqz YB2 a0
    ld 0 s4 a0
    call cxtbnode
    beq rel:YB9 a0 s5
YB2:
    addi 8 s4 s4
    addi -1 s6 s6
    j YB1
YB8:
    li 0 a0
    leave3
YB9:
    li 1 a0
    leave3
", 6)
. cfn('cxyinc', "1 if the vtable group of the row a1 of cxt_tab (of the struct a0) has a place in a0's VTT: its class has virtual bases, or\nit is a part of a virtual base of a0's; else 0", "
    enter3
    mv a0 s4
    mv a1 s5
    la cxy_l t0
    slli 3 s5 t1
    add t1 t0 t0
    ld 0 t0 a0
    call cxznvb
    bnez YI9 a0
    la cxy_p t0
    slli 3 s5 t1
    add t1 t0 t0
    ld 0 t0 a1
    mv s4 a0
    call cxyisvb
    leave3
YI9:
    li 1 a0
    leave3
", 6)
. cfn('cxynin', "the count of the vtable groups of the struct a0 that have a place in its VTT (cxyinc)", "
    enter5
    mv a0 s4
    li 0 s5
    li 0 s6
YN1:
    la cxt_n t0
    ld 0 t0 t1
    bgeu rel:YN9 t1 s5
    la cxt_tab t0
    li 24 t1
    mul t1 s5 t1
    add t1 t0 t0
    ld 0 t0 t0
    bne rel:YN2 t0 s4
    mv s4 a0
    mv s5 a1
    call cxyinc
    add a0 s6 s6
YN2:
    addi 1 s5 s5
    j YN1
YN9:
    mv s6 a0
    leave5
", 6)
. cfn('cxybk', "the index in the struct a0's VTT of the part of its base a1 (a struct node; 0: the index after every base's part): 1, and\nthe size of each part before it (each base not virtual with virtual bases: its own vtable's item and its groups', cxynin)", "
    enter8
    mv a0 s4
    mv a1 s5
    ld NODE_children s4 s6
    lbu NODE_children_len s4 s7
    li 1 s8
YK1:
    beqz YK9 s7
    ld 0 s6 a0
    call cxtisbn
    beqz YK2 a0
    ld 0 s6 a0
    call cxzisv
    bnez YK2 a0
    ld 0 s6 a0
    call cxtbnode
    mv a0 s9
    beq rel:YK9 s9 s5
    mv s9 a0
    call cxznvb
    beqz YK2 a0
    mv s9 a0
    call cxynin
    addi 1 a0 a0
    add a0 s8 s8
YK2:
    addi 8 s6 s6
    addi -1 s7 s7
    j YK1
YK9:
    mv s8 a0
    leave8
", 6)
. cfn('cxyri', "the index in the struct a0's VTT of its vtable group of the row a1 of cxt_tab (one that has a place there)", "
    enter5
    mv a0 s4
    mv a1 s5
    mv s4 a0
    li 0 a1
    call cxybk
    mv a0 s6
    li 0 s7
YR1:
    bgeu rel:YR9 s5 s7
    la cxt_tab t0
    li 24 t1
    mul t1 s7 t1
    add t1 t0 t0
    ld 0 t0 t0
    bne rel:YR2 t0 s4
    mv s4 a0
    mv s7 a1
    call cxyinc
    add a0 s6 s6
YR2:
    addi 1 s7 s7
    j YR1
YR9:
    mv s6 a0
    leave5
", 6)
. cfn('cxyrow', "the row of cxt_tab of the struct a0 whose group starts at the index a1 of its vtable, else -1", "
    li 0 t2
YQ1:
    la cxt_n t0
    ld 0 t0 t1
    bgeu rel:YQ8 t1 t2
    la cxt_tab t0
    li 24 t3
    mul t3 t2 t3
    add t3 t0 t0
    ld 0 t0 t3
    bne rel:YQ2 t3 a0
    ld 16 t0 t3
    bne rel:YQ2 t3 a1
    mv t2 a0
    ret
YQ2:
    addi 1 t2 t2
    j YQ1
YQ8:
    li -1 a0
    ret
", 6)
. cfn('cxynum', "the number the leaf a0 writes (decimal digits)", "
    ld NODE_content a0 t0
    lbu NODE_content_len a0 t1
    li 0 a0
YU1:
    beqz YU9 t1
    lbu 0 t0 t2
    addi -48 t2 t2
    li 10 t3
    mul t3 a0 a0
    add t2 a0 a0
    addi 1 t0 t0
    addi -1 t1 t1
    j YU1
YU9:
    ret
", 6)
. cfn('cxynames', "1 if the node a0's text names the struct node a1: its name, its name and a space (a constructor's variant name), or ~ and\nits name; else 0", "
    ld NODE_content a0 t0
    lbu NODE_content_len a0 t1
    ld NODE_content a1 t2
    lbu NODE_content_len a1 t3
    addi -1 t3 t3
    beqz YS8 t1
    lbu 0 t0 t4
    li 126 t5
    bne rel:YS1 t5 t4
    addi 1 t0 t0
    addi -1 t1 t1
YS1:
    bltu rel:YS8 t3 t1
    li 0 t4
YS2:
    bgeu rel:YS3 t3 t4
    add t4 t0 t5
    lbu 0 t5 t5
    add t4 t2 a2
    lbu 0 a2 a2
    bne rel:YS8 t5 a2
    addi 1 t4 t4
    j YS2
YS3:
    beq rel:YS9 t1 t3
    add t3 t0 t5
    lbu 0 t5 t5
    li 32 a2
    beq rel:YS9 t5 a2
YS8:
    li 0 a0
    ret
YS9:
    li 1 a0
    ret
", 6)
. cfn('cxybase', "the struct node of the base of the struct a0 that the node a1 names (cxynames), among its virtual bases (a2 1) or the others\n(a2 0); else 0", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    ld NODE_children s4 s7
    lbu NODE_children_len s4 s8
YM1:
    beqz YM8 s8
    ld 0 s7 a0
    call cxtisbn
    beqz YM2 a0
    ld 0 s7 a0
    call cxzisv
    bne rel:YM2 a0 s6
    ld 0 s7 a0
    call cxtbnode
    mv a0 s9
    mv s5 a0
    mv s9 a1
    call cxynames
    bnez YM9 a0
YM2:
    addi 8 s7 s7
    addi -1 s8 s8
    j YM1
YM8:
    li 0 a0
    leave8
YM9:
    mv s9 a0
    leave8
", 6)
. cfn('cxydel', "the child a1 (its index) of the node a0 taken out", "
    ld NODE_children a0 t0
    lbu NODE_children_len a0 t1
    addi -1 t1 t1
    sb NODE_children_len t1 a0
    slli 3 a1 t2
    add t2 t0 t2
YD1:
    bgeu rel:YD9 t1 a1
    ld 8 t2 t3
    sd 0 t3 t2
    addi 8 t2 t2
    addi 1 a1 a1
    j YD1
YD9:
    ret
", 6)
. cfn('cxyitem', "a0 a new item : / X / + / n, X the text a0 (a1 bytes), n the number a2", "
    enter5
    mv a0 s4
    mv a1 s5
    mv a2 s6
" . txt('colon', 'a0', 'a1') . "
    li 3 a2
    call cxvnode
    mv a0 s7
    mv s4 a0
    mv s5 a1
    call cxvleaf
    mv a0 a1
    mv s7 a0
    call cxvadd
" . addleaf('plus', 's7') . "
    mv s6 a0
    call cxvnum
    mv a0 a1
    mv s7 a0
    call cxvadd
    mv s7 a0
    leave5
", 6)
. cfn('cxyrowit', "an item (cxyitem) of the text a2 (a3 bytes) and the group's index added to the VTT node a0 for each vtable group of the\nstruct a1 that has a place in its VTT (cxyinc), in their order", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    li 0 s8
YW1:
    la cxt_n t0
    ld 0 t0 t1
    bgeu rel:YW9 t1 s8
    la cxt_tab t0
    li 24 t1
    mul t1 s8 t1
    add t1 t0 s9
    ld 0 s9 t0
    bne rel:YW2 t0 s5
    mv s5 a0
    mv s8 a1
    call cxyinc
    beqz YW2 a0
    mv s6 a0
    mv s7 a1
    ld 16 s9 a2
    call cxyitem
    mv a0 a1
    mv s4 a0
    call cxvadd
YW2:
    addi 1 s8 s8
    j YW1
YW9:
    leave8
", 6)
. cfn('cxybitems', "the items of the part of the base C a2 in the VTT node a0 of the struct S a1: S::construction vtable for C-in-S + its\nfirst slot's index, then its groups' (cxyrowit)", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    ld NODE_content s5 a0
    lbu NODE_content_len s5 a1
    addi -1 a1 a1
" . txt('cc', 'a2', 'a3') . "
    mv s5 a4
    call cxvcat
" . txt('cvt', 'a2', 'a3') . "
    mv s5 a4
    call cxvcat
    ld NODE_content s6 a2
    lbu NODE_content_len s6 a3
    addi -1 a3 a3
    mv s5 a4
    call cxvcat
" . txt('in', 'a2', 'a3') . "
    mv s5 a4
    call cxvcat
    ld NODE_content s5 a2
    lbu NODE_content_len s5 a3
    addi -1 a3 a3
    mv s5 a4
    call cxvcat
    mv a0 s7
    mv a1 s8
    mv s6 a0
    call cxznvb
    addi 2 a0 a2
    mv s7 a0
    mv s8 a1
    call cxyitem
    mv a0 a1
    mv s4 a0
    call cxvadd
    mv s4 a0
    mv s6 a1
    mv s7 a2
    mv s8 a3
    call cxyrowit
    leave8
", 6)
. cfn('cxycv', "the construction vtable of the struct C a1 in the struct S a0, a new child of S: construction vtable for C-in-S, C's vtable\ncopied, its vbase offsets (cxzvbx) and its groups' offsets to top as C's part of an S has them (the offsets in S)", "
    enter8
    mv a0 s4
    mv a1 s5
" . txt('vtab', 'a0', 'a1') . "
    ld NODE_content s5 a2
    lbu NODE_content_len s5 a3
    addi -1 a3 a3
    mv s5 a4
    call cxvcat
    mv a1 a2
    mv a0 a1
    mv s5 a0
    call cxtchild
    beqz YCX a0
    call cxtcopy
    mv a0 s6
" . txt('cvt', 'a0', 'a1') . "
    ld NODE_content s5 a2
    lbu NODE_content_len s5 a3
    addi -1 a3 a3
    mv s5 a4
    call cxvcat
" . txt('in', 'a2', 'a3') . "
    mv s5 a4
    call cxvcat
    ld NODE_content s4 a2
    lbu NODE_content_len s4 a3
    mv s5 a4
    call cxvcat
    sd NODE_content a0 s6
    sb NODE_content_len a1 s6
    mv s5 a0
    call cxvinfo
    ld 32 a0 s7
    mv s5 a0
    call cxznvb
    mv a0 s8
    ld NODE_children s5 s9
    lbu NODE_children_len s5 s10
    li 0 s11
YC1:
    beqz YC3 s10
    ld 0 s9 a0
    call cxzisv
    beqz YC2 a0
    ld 0 s9 a0
    call cxtbnode
    call cxvinfo
    ld 32 a0 a2
    mv s4 a0
    mv s7 a1
    call cxzvbx
    addi 1 s8 t1
    neg s11 t2
    add t2 t1 t1
    ld NODE_children s6 t0
    slli 3 t1 t1
    add t1 t0 t0
    sd 0 a0 t0
    addi 1 s11 s11
YC2:
    addi 8 s9 s9
    addi -1 s10 s10
    j YC1
YC3:
    li 0 s11
YC4:
    la cxt_n t0
    ld 0 t0 t1
    bgeu rel:YC9 t1 s11
    la cxt_tab t0
    li 24 t1
    mul t1 s11 t1
    add t1 t0 s9
    ld 0 s9 t0
    bne rel:YC5 t0 s5
    mv s4 a0
    ld 8 s9 a1
    mv s7 a2
    call cxzvbx
    ld 16 s9 t1
    ld NODE_children s6 t0
    slli 3 t1 t1
    add t1 t0 t0
    sd 0 a0 t0
YC5:
    addi 1 s11 s11
    j YC4
YC9:
    mv s4 a0
    mv s6 a1
    call cxtadd
    leave8
YCX:
" . msg('ynov', 's5'), 6)
. cfn('cxyvttn', "the VTT of the struct S a0, a new child: VTT for S: / static / array / void / * pointer / * pointer / n, S::vtable for S + its\nfirst slot's index, each base's part (cxybitems), then S's groups' (cxyrowit)", "
    enter8
    mv a0 s4
    mv s4 a0
    li 0 a1
    call cxybk
    mv a0 s5
    mv s4 a0
    call cxynin
    add a0 s5 s5
" . txt('vtt', 'a0', 'a1') . "
    ld NODE_content s4 a2
    lbu NODE_content_len s4 a3
    mv s4 a4
    call cxvcat
    addi 2 s5 a2
    call cxvnode
    mv a0 s6
" . addleaf('static', 's6') . txt('array', 'a0', 'a1') . "
    li 4 a2
    call cxvnode
    mv a0 s7
" . addleaf('void', 's7') . addleaf('ptr', 's7') . addleaf('ptr', 's7') . "
    mv s5 a0
    call cxvnum
    mv a0 a1
    mv s7 a0
    call cxvadd
    mv s6 a0
    mv s7 a1
    call cxvadd
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    addi -1 a1 a1
" . txt('cc', 'a2', 'a3') . "
    mv s4 a4
    call cxvcat
" . txt('vtab', 'a2', 'a3') . "
    mv s4 a4
    call cxvcat
    ld NODE_content s4 a2
    lbu NODE_content_len s4 a3
    addi -1 a3 a3
    mv s4 a4
    call cxvcat
    mv a0 s8
    mv a1 s9
    mv s4 a0
    call cxznvb
    addi 2 a0 a2
    mv s8 a0
    mv s9 a1
    call cxyitem
    mv a0 a1
    mv s6 a0
    call cxvadd
    ld NODE_children s4 s10
    lbu NODE_children_len s4 s11
YT1:
    beqz YT5 s11
    ld 0 s10 a0
    call cxtisbn
    beqz YT4 a0
    ld 0 s10 a0
    call cxzisv
    bnez YT4 a0
    ld 0 s10 a0
    call cxtbnode
    mv a0 s7
    call cxznvb
    beqz YT4 a0
    mv s6 a0
    mv s4 a1
    mv s7 a2
    call cxybitems
YT4:
    addi 8 s10 s10
    addi -1 s11 s11
    j YT1
YT5:
    mv s6 a0
    mv s4 a1
    mv s8 a2
    mv s9 a3
    call cxyrowit
    mv s4 a0
    mv s6 a1
    call cxtadd
    leave8
", 6)
. cfn('cxycall', "a0 a new call of the base variant for the call node a2 (C / args, ~C / .) of the base C a1 in a constructor or destructor of\nthe struct S a0: base C / : (VTT for S / + / k) / args (a3 1, in a base variant: : / the VTT / + / k), k its part's index (cxybk)", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
" . txt('base', 'a0', 'a1') . "
    ld NODE_content s6 a2
    lbu NODE_content_len s6 a3
    mv s4 a4
    call cxvcat
    lbu NODE_children_len s6 a2
    addi 1 a2 a2
    call cxvnode
    mv a0 s8
    mv s4 a0
    mv s5 a1
    call cxybk
    mv a0 s9
    bnez YA1 s7
" . txt('vtt', 'a0', 'a1') . "
    ld NODE_content s4 a2
    lbu NODE_content_len s4 a3
    addi -1 a3 a3
    mv s4 a4
    call cxvcat
    j YA2
YA1:
" . txt('the', 'a0', 'a1') . "
YA2:
    mv s9 a2
    call cxyitem
    mv a0 a1
    mv s8 a0
    call cxvadd
    ld NODE_children s6 s10
    lbu NODE_children_len s6 s11
    li 1 t0
    bne rel:YA3 t0 s11
    ld 0 s10 a0
" . txt('dot', 'a1', 'a2') . "
    call cxmword
    bnez YA9 a0
YA3:
    beqz YA9 s11
    ld 0 s10 a1
    mv s8 a0
    call cxvadd
    addi 8 s10 s10
    addi -1 s11 s11
    j YA3
YA9:
    mv s8 a0
    leave8
", 6)
. cfn('cxyvfix', "the calls in the constructor or destructor a1 of the struct a0 of its bases' constructors and destructors: a base's that is not\nvirtual and has virtual bases its base variant's (cxycall; a2 1: a1 a base variant); a virtual base's taken out where a2 is 1", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    li 0 s7
YF1:
    lbu NODE_children_len s5 t0
    bgeu rel:YF9 t0 s7
    ld NODE_children s5 t0
    slli 3 s7 t1
    add t1 t0 t0
    ld 0 t0 s8
    lbu NODE_children_len s8 t0
    beqz YF8 t0
    beqz YF3 s6
    mv s4 a0
    mv s8 a1
    li 1 a2
    call cxybase
    beqz YF3 a0
    mv s5 a0
    mv s7 a1
    call cxydel
    j YF1
YF3:
    mv s4 a0
    mv s8 a1
    li 0 a2
    call cxybase
    beqz YF8 a0
    mv a0 s9
    call cxznvb
    beqz YF8 a0
    mv s4 a0
    mv s9 a1
    mv s8 a2
    mv s6 a3
    call cxycall
    ld NODE_children s5 t0
    slli 3 s7 t1
    add t1 t0 t0
    sd 0 a0 t0
YF8:
    addi 1 s7 s7
    j YF1
YF9:
    leave8
", 6)
. cfn('cxystore', "the vptr stores of the base variant a1 of the struct S a0 (: / _vptr.R / = / vtable for S / + / n) from its VTT where it has\nthe group: : / _vptr.R / = / the VTT / i (i 0 for its own vptr's)", "
    enter8
    mv a0 s4
    mv a1 s5
" . txt('vtab', 'a0', 'a1') . "
    ld NODE_content s4 a2
    lbu NODE_content_len s4 a3
    addi -1 a3 a3
    mv s4 a4
    call cxvcat
    mv a0 s6
    mv a1 s7
    li 0 s8
YP1:
    lbu NODE_children_len s5 t0
    bgeu rel:YP9 t0 s8
    ld NODE_children s5 t0
    slli 3 s8 t1
    add t1 t0 t0
    ld 0 t0 s9
    lbu NODE_children_len s9 t0
    li 5 t1
    bne rel:YP8 t1 t0
    mv s9 a0
" . txt('colon', 'a1', 'a2') . "
    call cxmword
    beqz YP8 a0
    ld NODE_children s9 t0
    ld 16 t0 a0
    mv s6 a1
    mv s7 a2
    call cxmword
    beqz YP8 a0
    ld NODE_children s9 t0
    ld 32 t0 a0
    call cxynum
    mv a0 s10
    mv s4 a0
    call cxznvb
    addi 2 a0 t0
    li 0 s11
    beq rel:YP5 t0 s10
    mv s4 a0
    mv s10 a1
    call cxyrow
    bltz YP8 a0
    mv a0 s11
    mv s4 a0
    mv s11 a1
    call cxyinc
    beqz YP8 a0
    mv s4 a0
    mv s11 a1
    call cxyri
    mv a0 s11
YP5:
" . txt('the', 'a0', 'a1') . "
    li 1 a2
    call cxvnode
    mv a0 s10
    mv s11 a0
    call cxvnum
    mv a0 a1
    mv s10 a0
    call cxvadd
    ld NODE_children s9 t0
    sd 16 s10 t0
    li 3 t0
    sb NODE_children_len t0 s9
YP8:
    addi 1 s8 s8
    j YP1
YP9:
    leave8
", 6)
. cfn('cxyclone', "a0 the base variant of the constructor or destructor a1 of the struct a0: base X, X's copy, void and the parameter the VTT\nfirst, X's marks left out, its calls (cxyvfix) and vptr stores (cxystore) a base variant's", "
    enter8
    mv a0 s4
    mv a1 s5
    mv s5 a0
    call cxtcopy
    mv a0 s6
" . txt('base', 'a0', 'a1') . "
    ld NODE_content s5 a2
    lbu NODE_content_len s5 a3
    mv s4 a4
    call cxvcat
    sd NODE_content a0 s6
    sb NODE_content_len a1 s6
YL1:
    lbu NODE_children_len s6 t0
    beqz YL2 t0
    ld NODE_children s6 t1
    ld 0 t1 a0
    lbu NODE_children_len a0 t1
    bnez YL2 t1
    call cxvmark
    beqz YL2 a0
    mv s6 a0
    li 0 a1
    call cxydel
    j YL1
YL2:
" . txt('thec', 'a0', 'a1') . "
    li 4 a2
    call cxvnode
    mv a0 s7
" . addleaf('void', 's7') . addleaf('ptr', 's7') . addleaf('ptr', 's7') . addleaf('ptr', 's7') . "
    mv s6 a0
    mv s7 a1
    li 0 a2
    call cxtins
" . txt('void', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s6 a0
    li 0 a2
    call cxtins
    mv s4 a0
    mv s6 a1
    li 1 a2
    call cxyvfix
    mv s4 a0
    mv s6 a1
    call cxystore
    mv s6 a0
    leave8
", 6)
. cfn('cxyvtt', "the struct a0 (dynamic, its vtable made, its vptr stores in its constructors and destructors): where it has virtual bases,\nits construction vtables (cxycv), its VTT (cxyvttn), each constructor's and destructor's base variant (cxyclone), their calls\nof bases' constructors and destructors their base variants' (cxyvfix)", "
    enter8
    mv a0 s4
    call cxznvb
    beqz YV9 a0
    lbu NODE_children_len s4 t0
    li 200 t1
    bgeu rel:YVX t1 t0
    ld NODE_children s4 s5
    lbu NODE_children_len s4 s6
    mv s5 s10
    mv s6 s11
YV1:
    beqz YV3 s6
    ld 0 s5 a0
    call cxtisbn
    beqz YV2 a0
    ld 0 s5 a0
    call cxzisv
    bnez YV2 a0
    ld 0 s5 a0
    call cxtbnode
    mv a0 s7
    call cxznvb
    beqz YV2 a0
    mv s4 a0
    mv s7 a1
    call cxycv
YV2:
    addi 8 s5 s5
    addi -1 s6 s6
    j YV1
YV3:
    mv s4 a0
    call cxyvttn
YV4:
    beqz YV9 s11
    ld 0 s10 s7
    mv s7 a0
    mv s4 a1
    call cxmstructor
    beqz YV5 a0
    mv s4 a0
    mv s7 a1
    call cxyclone
    mv a0 s8
    mv s4 a0
    mv s7 a1
    li 0 a2
    call cxyvfix
    mv s4 a0
    mv s8 a1
    call cxtadd
YV5:
    addi 8 s10 s10
    addi -1 s11 s11
    j YV4
YV9:
    leave8
YVX:
" . msg('ymany', 's4'), 6);
once(\$t, "\n      cxtallb:\n", "\n$p0$data      cxtallb:\n", 'cxtallb');
# each vtable group's class and the class at level 1 of its walk, beside its row of cxt_tab
at('cxtgroup', "lbu NODE_children_len s8 t3\nsd 16 t3 t2\naddi 1 t1 t1", "lbu NODE_children_len s8 t3\nsd 16 t3 t2\nla cxy_l t3\nslli 3 t1 t4\nadd t4 t3 t3\nsd 0 s5 t3\nla cxt_ps t3\nld 16 t3 t5\nla cxy_p t3\nadd t4 t3 t3\nsd 0 t5 t3\naddi 1 t1 t1", 'replace');
# the VTT and the base variants, once the vptr stores are in
at('cxvdyn', "call cxtmkall\nleave8", "mv s4 a0\nmv s5 a1\ncall cxyvtt\ncall cxtmkall\nleave8", 'replace');
save();

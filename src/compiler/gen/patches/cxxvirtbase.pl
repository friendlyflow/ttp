# cxxvirtbase.pl: C++'s virtual bases (M2 Q22, batch 3, the user's choices
# of 2026-12-30, provisional), after cxxvbase.pl. Step (a): the layout, the
# vbase offsets in the vtables and a field, a conversion through a virtual
# base. csema writes a virtual base as base / virtual / B:
#
#   noscroll:
#     struct
#     base
#       virtual
#       win_info
#
# P0 (cxzvb, in cxvinfo before cxpprim) takes the class's base nodes marked
# virtual out and puts a node base / virtual / B after its other children
# for each virtual base of its hierarchy, once, in Itanium's order (a
# virtual base before its own ones, each base's in their order). The walk
# of fields lays them out after the fields, each at its alignment after
# the bytes so far, taking its non-virtual part; a base laid out in its
# class takes its non-virtual part (cxzfnv: cxz_nvn names the struct whose
# virtual base nodes the walk skips). The primary vtable group, and each
# base subobject's group, start with the vbase offsets of its class's
# virtual bases (the last first): : / (offset to top of the subobject) / -
# / (offset to top of the virtual base), as cxtott writes them; the vptr's
# store points after them (cxvset: + / 2 and their count). A field found
# in a virtual base (cxbfind) or a conversion to one (cxtoffn, cxtup) takes
# the base's offset from the object's vtable at run time (cxzadj): the
# offset of the object's own class laid out alone is put right by what its
# vptr's vtable says.
# Not yet (later steps): the base variants of constructors and destructors
# and the VTT (b), the vcall offsets and virtual thunks (c); csema stops
# where a class needs them. A null pointer converted to a virtual base is
# read through: not yet.
# Tests: src/cxx tests/m1/vbases (ff-check).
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
        die "cxxvirtbase: $fn: $src found $c times\n" if $c > 1;
        push @hit, [$n, $a] if $c == 1;
    }
    die "cxxvirtbase: $fn: $src not found once\n" unless @hit == 1;
    my ($n, $a) = @{$hit[0]};
    my $b = asm($n, $new);
    my $r = $where eq 'before' ? "$b$a" : $where eq 'after' ? "$a$b" : $b;
    $e =~ s/^\Q$a\E/$r/m;
    substr($t, $from, $to - $from) = $e;
}

# ---- the texts -----------------------------------------------------------------
my @words = (['virt', 'virtual'], ['base', 'base'], ['colon', ':'], ['minus', '-']);
my @msgs = (['zmany', 'ttpc: more than 32 virtual base classes in a class\'s hierarchy:\x20']);
my (%off, %len);
my $o = 0;
for my $w (@words) { $off{$w->[0]} = $o; $len{$w->[0]} = length $w->[1]; $o += length $w->[1] }
my $wtext = join '', map { $_->[1] } @words;
$wtext =~ s/:/\\x3a/g;
$wtext =~ s/ /\\x20/g;
my $data = "      cxz_s:\n        ascii\n          $wtext\n";
for my $m (@msgs) {
    (my $plain = $m->[1]) =~ s/\\x20/ /g;
    $plain =~ s/\\'/'/g;
    $off{$m->[0]} = $o; $len{$m->[0]} = length $plain; $o += length $plain;
    (my $a = $m->[1]) =~ s/:\\x20$/\\x3a\\x20/;
    $data .= "        ascii\n          $a\n";
}
$data .= "      align\n        8\n";
sub txt { my ($w, $p, $l) = @_; "la cxz_s $p\naddi $off{$w} $p $p\nli $len{$w} $l\n" }
sub msg { my ($m, $node) = @_; "la cxz_s a1\naddi $off{$m} a1 a1\nli $len{$m} a2\nld NODE_content $node a3\nlbu NODE_content_len $node a4\ncall die_name\n" }

# cxz_nvn: the struct whose virtual base nodes the walks skip (it is laid out as a base); cxz_vbi, cxz_vbs, cxz_vbo:
# where the last cxbfind or cxtoffn went through a virtual base, its index among the virtual base nodes of the struct
# cxz_vbs (1 the first), and its offset there (the struct laid out alone), else cxz_vbi 0; cxz_nl, cxz_vl: cxzvb's list
once(\$t, "\n4:\n", "\n4:\n  cxz_nvn:\n    reserve\n      8\n  cxz_vbi:\n    reserve\n      8\n  cxz_vbs:\n    reserve\n      8\n  cxz_vbo:\n    reserve\n      8\n  cxz_nl:\n    reserve\n      8\n  cxz_vl:\n    reserve\n      256\n", 'layer 4');

# ---- P0: the virtual base nodes at the end; the vbase offsets in the vtable ------------
my $p0 = cfn('cxzisv', "1 if the node a0 is a base node marked virtual (base / virtual / B), else 0", "
    enter1
    mv a0 s4
    call cxtisbn
    beqz ZI9 a0
    ld NODE_children s4 t0
    ld 0 t0 s4
    li 0 a0
    lbu NODE_children_len s4 t0
    bnez ZI9 t0
    mv s4 a0
" . txt('virt', 'a1', 'a2') . "
    call cxmword
ZI9:
    leave1
", 6)
. cfn('cxznvb', "the count of the virtual base nodes of the struct node a0", "
    enter3
    ld NODE_children a0 s4
    lbu NODE_children_len a0 s5
    li 0 s6
ZN1:
    beqz ZN9 s5
    ld 0 s4 a0
    call cxzisv
    add a0 s6 s6
    addi 8 s4 s4
    addi -1 s5 s5
    j ZN1
ZN9:
    mv s6 a0
    leave3
", 6)
. cfn('cxzadd', "the struct node a0 put in cxz_vl, where it is not yet", "
    la cxz_nl t0
    ld 0 t0 t1
    la cxz_vl t2
    li 0 t3
ZD1:
    bgeu rel:ZD2 t1 t3
    slli 3 t3 t4
    add t4 t2 t4
    ld 0 t4 t4
    beq rel:ZD9 t4 a0
    addi 1 t3 t3
    j ZD1
ZD2:
    li 32 t4
    bgeu rel:ZDX t4 t1
    slli 3 t1 t4
    add t4 t2 t4
    sd 0 a0 t4
    addi 1 t1 t1
    sd 0 t1 t0
ZD9:
    ret
ZDX:
" . msg('zmany', 'a0'), 6)
. cfn('cxzbn', "a0 a new node base / virtual / B, B the name of the struct node a0", "
    enter3
    mv a0 s4
" . txt('base', 'a0', 'a1') . "
    li 2 a2
    call cxvnode
    mv a0 s5
" . txt('virt', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s5 a0
    call cxvadd
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    addi -1 a1 a1
    call cxvleaf
    mv a0 a1
    mv s5 a0
    call cxvadd
    mv s5 a0
    leave3
", 6)
. cfn('cxzvb', "the struct a0's virtual bases (its bases worked out, cxtallb): its base nodes marked virtual taken out, and a node base / virtual / B\nput after its other children for each virtual base of its hierarchy, once, in Itanium's order (a virtual base before its own ones)", "
    enter8
    mv a0 s4
    la cxz_nl t0
    sd 0 zero t0
    ld NODE_children s4 s5
    lbu NODE_children_len s4 s6
ZV1:
    beqz ZV5 s6
    ld 0 s5 a0
    call cxtisbn
    beqz ZV4 a0
    ld 0 s5 a0
    call cxtbnode
    mv a0 s7
    ld 0 s5 a0
    call cxzisv
    beqz ZV2 a0
    mv s7 a0
    call cxzadd
ZV2:
    ld NODE_children s7 s8
    lbu NODE_children_len s7 s11
ZV3:
    beqz ZV4 s11
    ld 0 s8 a0
    call cxzisv
    beqz ZV31 a0
    ld 0 s8 a0
    call cxtbnode
    call cxzadd
ZV31:
    addi 8 s8 s8
    addi -1 s11 s11
    j ZV3
ZV4:
    addi 8 s5 s5
    addi -1 s6 s6
    j ZV1
ZV5:
    la cxz_nl t0
    ld 0 t0 t1
    beqz ZVA t1
    ld NODE_children s4 s5
    lbu NODE_children_len s4 s6
    mv s5 s7
    li 0 s8
ZV6:
    beqz ZV8 s6
    ld 0 s5 a0
    call cxzisv
    bnez ZV7 a0
    ld 0 s5 t0
    sd 0 t0 s7
    addi 8 s7 s7
    addi 1 s8 s8
ZV7:
    addi 8 s5 s5
    addi -1 s6 s6
    j ZV6
ZV8:
    sb NODE_children_len s8 s4
    li 0 s9
ZV9:
    la cxz_nl t0
    ld 0 t0 t1
    bgeu rel:ZVA t1 s9
    la cxz_vl t0
    slli 3 s9 t1
    add t1 t0 t0
    ld 0 t0 a0
    call cxzbn
    mv a0 a1
    mv s4 a0
    call cxtadd
    addi 1 s9 s9
    j ZV9
ZVA:
    leave8
", 6)
. cfn('cxzvbx', "a0 a new vbase offset of the class a0 (the most derived), the subobject whose vptr the struct a1 holds, its virtual base whose vptr\nthe struct a2 holds: : / (cxtott of the subobject) / - / (cxtott of the virtual base)", "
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
    call cxtott
    mv a0 a1
    mv s7 a0
    call cxvadd
" . txt('minus', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s7 a0
    call cxvadd
    mv s4 a0
    mv s6 a1
    call cxtott
    mv a0 a1
    mv s7 a0
    call cxvadd
    mv s7 a0
    leave5
", 6)
. cfn('cxzvbe', "the vbase offsets of the struct L a1's virtual bases (its subobject's vptr the struct a2 holds) in the class a0, into the vtable a3:\nput at its index 2 (a4 1, its primary group, before its offset to top), else added (a4 0, a later group's, before its offset to top);\nthe last virtual base's first (Itanium's order: the first one's next to the offset to top)", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    mv a4 s8
    ld NODE_children s5 s9
    lbu NODE_children_len s5 s10
    bnez ZE1 s8
    addi -1 s10 t0
    slli 3 t0 t0
    add t0 s9 s9
ZE1:
    beqz ZE9 s10
    ld 0 s9 a0
    call cxzisv
    beqz ZE3 a0
    ld 0 s9 a0
    call cxtbnode
    call cxvinfo
    ld 32 a0 a2
    mv s4 a0
    mv s6 a1
    call cxzvbx
    mv a0 a1
    mv s7 a0
    li 2 a2
    beqz ZE2 s8
    call cxtins
    j ZE3
ZE2:
    call cxtadd
ZE3:
    addi -1 s10 s10
    li 8 t0
    bnez ZE4 s8
    li -8 t0
ZE4:
    add t0 s9 s9
    j ZE1
ZE9:
    leave8
", 6)
. cfn('cxzwk', "cxtwalk's base node a0 at its level a1, its count of bases so far a2: a0 0 where a virtual base node below the top level (its\nclass's walk has it), else 1; a1 the count, 1 at least for a virtual base node at the top (it has a group of its own)", "
    enter3
    mv a1 s5
    mv a2 s6
    call cxzisv
    beqz ZW8 a0
    li 0 a0
    bnez ZW9 s5
    li 1 a0
    li 1 s6
    j ZW9
ZW8:
    li 1 a0
ZW9:
    mv s6 a1
    leave3
", 6);
once(\$t, "\n      cxtallb:\n", "\n$p0$data      cxtallb:\n", 'cxtallb');
at('cxvinfo', "mv s4 a0\ncall cxpprim\n", "mv s4 a0\ncall cxzvb\n", 'before');
# the primary base is never a virtual one
at('cxpprim', "call cxtisbn\nbeqz PP3 a0\n", "call cxtisbn\nbeqz PP3 a0\nld 0 s5 a0\ncall cxzisv\nbnez PP3 a0\n", 'replace');
# a base node marked virtual is no virtual method
at('cxvinfo', "ld 0 t0 s11\nlbu NODE_children_len s11 t0\nbeqz VI7 t0", "ld 0 t0 s11\nmv s11 a0\ncall cxtisbn\nbnez VI7 a0\nlbu NODE_children_len s11 t0\nbeqz VI7 t0", 'replace');
# the primary group's vbase offsets, before the walk adds the later groups; a later group's before its offset to top
at('cxtsec', "mv s4 a0\nmv s5 a1\nli 0 a2\ncall cxtwalk", "mv s4 a0\nmv s4 a1\nld 32 s5 a2\nmv s6 a3\nli 1 a4\ncall cxzvbe\nmv s4 a0\nmv s5 a1\nli 0 a2\ncall cxtwalk", 'replace');
at('cxtgroup', "la cxt_cv t0\nld 0 t0 s8\nla cxt_n t0", "la cxt_cv t0\nld 0 t0 s8\nla cxt_ps t0\nld 0 t0 a0\nmv s5 a1\nld 32 s6 a2\nmv s8 a3\nli 0 a4\ncall cxzvbe\nla cxt_n t0", 'replace');
# a virtual base's group once, at the top level, never the primary one
at('cxtwalk', "call cxtisbn\nbeqz TW8 a0\nld 0 s8 a0\ncall cxtbnode", "call cxtisbn\nbeqz TW8 a0\nld 0 s8 a0\nmv s7 a1\nmv s11 a2\ncall cxzwk\nmv a1 s11\nbeqz TW8 a0\nld 0 s8 a0\ncall cxtbnode", 'replace');
# the vptr points after the vbase offsets: + / 2 and their count
at('cxvset', "li 1 a1\ncall cxvleaf\nmv a0 a1\nmv s5 a0\ncall cxvadd\nmv s5 a0\nleave5", "ld 0 s4 a0\ncall cxznvb\naddi 2 a0 a0\ncall cxvnum\nmv a0 a1\nmv s5 a0\ncall cxvadd\nmv s5 a0\nleave5", 'replace');

# ---- P2: layout, a field and a conversion through a virtual base -------------------------
my $p2 = cfn('cxzisvp', "1 if the node a0 is a base node marked virtual (base / virtual / B), else 0 (P2's cxzisv)", "
    enter1
    mv a0 s4
    call cxbis
    beqz ZJ9 a0
    ld NODE_children s4 t0
    ld 0 t0 s4
    li 0 a0
    lbu NODE_children_len s4 t0
    bnez ZJ9 t0
    lbu NODE_content_len s4 t0
    li 7 t1
    bne rel:ZJ9 t1 t0
    ld NODE_content s4 a0
    li 7 a1
    la cxzp_s a2
    li 7 a3
    call streq
ZJ9:
    leave1
", 6)
. cfn('cxznvbp', "the count of the virtual base nodes of the struct node a0 (P2's cxznvb)", "
    enter3
    ld NODE_children a0 s4
    lbu NODE_children_len a0 s5
    li 0 s6
ZM1:
    beqz ZM9 s5
    ld 0 s4 a0
    call cxzisvp
    add a0 s6 s6
    addi 8 s4 s4
    addi -1 s5 s5
    j ZM1
ZM9:
    mv s6 a0
    leave3
", 6)
. cfn('cxzvsk', "a0 the child pointer a0 of a base node, past its leaf virtual where it starts with one (cxtty's type after it)", "
    enter1
    mv a0 s4
    ld 0 s4 t0
    lbu NODE_children_len t0 t1
    bnez ZS9 t1
    lbu NODE_content_len t0 t1
    li 7 t2
    bne rel:ZS9 t2 t1
    ld NODE_content t0 a0
    li 7 a1
    la cxzp_s a2
    li 7 a3
    call streq
    beqz ZS9 a0
    addi 8 s4 s4
ZS9:
    mv s4 a0
    leave1
", 6)
. cfn('cxzskip', "1 if the node a0 is a virtual base node of the struct a1 laid out as a base (cxz_nvn): the walks skip it, else 0", "
    enter1
    mv a0 s4
    li 0 a0
    la cxz_nvn t0
    ld 0 t0 t0
    bne rel:ZK9 a1 t0
    mv s4 a0
    call cxzisvp
ZK9:
    leave1
", 6)
. cfn('cxzfld', "fields of the struct type a0's node, the name a1 (a2 bytes), as a base: its virtual bases skipped (cxz_nvn)", "
    enter2
    la cxz_nvn t0
    ld 0 t0 s4
    ld TY_base a0 a0
    sd 0 a0 t0
    call fields
    la cxz_nvn t0
    sd 0 s4 t0
    leave2
", 6)
. cfn('cxzoffn', "cxtoffn of the struct type a0, the class named a1 (a2 bytes), as a base: its virtual bases skipped (cxz_nvn)", "
    enter2
    la cxz_nvn t0
    ld 0 t0 s4
    ld TY_base a0 t1
    sd 0 t1 t0
    call cxtoffn
    la cxz_nvn t0
    sd 0 s4 t0
    leave2
", 6)
. cfn('cxzfnv', "fields' data size a3 (and a0 its size) of the struct type a0's non-virtual part, what it takes as a base; a1 its alignment where it has\nvirtual bases, else a1 kept (the type's alignment)", "
    enter5
    mv a1 s5
    ld TY_base a0 s6
    mv s6 a0
    call cxznvbp
    mv a0 s7
    la cxz_nvn t0
    ld 0 t0 s4
    sd 0 s6 t0
    mv s6 a0
    li 0 a1
    li -1 a2
    call fields
    la cxz_nvn t0
    sd 0 s4 t0
    bnez ZF9 s7
    mv s5 a1
ZF9:
    leave5
", 6)
. cfn('cxzvoff', "a0 the offset of the virtual base node a1 in an object of the struct node a0 (as fields' walk lays it out), a1 its index among\nthe struct's virtual base nodes; a0 -1 where it has none", "
    enter8
    mv a0 s4
    mv a1 s5
    la cxz_nvn t0
    ld 0 t0 s11
    sd 0 s4 t0
    mv s4 a0
    li 0 a1
    li -1 a2
    call fields
    la cxz_nvn t0
    sd 0 s11 t0
    mv a3 s6
    li 0 s9
    ld NODE_children s4 s7
    lbu NODE_children_len s4 s8
ZO1:
    li -1 a0
    beqz ZO9 s8
    ld 0 s7 a0
    call cxzisvp
    beqz ZO3 a0
    ld 0 s7 a0
    call cxtty
    beqz ZO3 a0
    mv a0 s10
    call talign
    mv a0 a1
    mv s10 a0
    call cxzfnv
    li 0 t2
    beqz ZO2 a3
    add a1 s6 t0
    addi -1 t0 t0
    neg a1 t1
    and t1 t0 t2
    add t2 a3 s6
ZO2:
    ld 0 s7 t0
    bne rel:ZO4 t0 s5
    mv t2 a0
    mv s9 a1
    leave8
ZO4:
    addi 1 s9 s9
ZO3:
    addi 8 s7 s7
    addi -1 s8 s8
    j ZO1
ZO9:
    leave8
", 6)
. cfn('cxzadj', "the code for V, the address of an object of the struct cxz_vbs, put right where cxbfind or cxtoffn last went through its virtual\nbase (cxz_vbi): V plus the vbase offset its vtable holds, less the offset cxz_vbo the struct laid out alone gives it, a null V kept
null (the vtable not read); a0, a1 kept;
none in a value worked out while compiling (ct_targ: gval's, a vtable's vbase offsets, the class most derived)", "
    enter5
    mv a0 s4
    mv a1 s5
    la cxz_vbi t0
    ld 0 t0 s6
    beqz ZA9 s6
    sd 0 zero t0
    la ct_targ t0
    ld 0 t0 t0
    bnez ZA9 t0
    call newlabel
    mv a0 s7
    mv s7 a0
    call jz
    call push
    li TY_LONG a0
    call load
    li TY_LONG a0
    call tsize
    addi 2 s6 t0
    mul t0 a0 a0
    neg a0 a0
    li R_t1 a1
    call li
    la cc_add_t1 a0
    call seq
    li TY_LONG a0
    call load
    la cxz_vbo t0
    ld 0 t0 a0
    neg a0 a0
    li R_t1 a1
    call li
    la cc_add_t1 a0
    call seq
    call popt0
    la cc_add_t0 a0
    call seq
    mv s7 a0
    call label
ZA9:
    mv s4 a0
    mv s5 a1
    leave5
", 6);
my $data2 = "      cxzp_s:\n        ascii\n          virtual\n      align\n        8\n";
once(\$t, "\n      cxtty:\n", "\n$p2$data2      cxtty:\n", 'cxtty');
# a virtual base node's type after its leaf virtual
at('cxtty', "TY3:\nmv s4 a0\nmv s5 a1\ncall typerun", "TY3:\nmv s4 a0\ncall cxzvsk\nmv a0 s4\nmv s4 a0\nmv s5 a1\ncall typerun", 'replace');
# the walk of fields: a virtual base node skipped where its struct is laid out as a base
at('fields', "ld 0 s8 a0\nmv s9 a1\ncall cxtlay\nmv a0 s9", "ld 0 s8 a0\nmv s4 a1\ncall cxzskip\nbnez LBA a0\nld 0 s8 a0\nmv s9 a1\ncall cxtlay\nmv a0 s9", 'replace');
at('fields', "enter8\nla tdefonly t0", "enter8\nla cxz_vbi t0\nsd 0 zero t0\nla tdefonly t0", 'replace');
# a base takes its non-virtual part
at('cxtlay', "bnez TLW s7\nld TY_base a0 a0\nli 0 a1\nli -1 a2\ncall fields\nmv a3 a0", "bnez TLW s7\nmv s4 a1\ncall cxzfnv\nmv a1 s4\nmv a3 a0", 'replace');
at('cxtsz', "bnez TZW a1\nld TY_base a0 a0\nli 0 a1\nli -1 a2\ncall fields\nmv a3 a1", "bnez TZW a1\nli 0 a1\ncall cxzfnv\nmv a3 a1", 'replace');
# cxbfind: a base's fields as a base; a virtual base's at its offset in the walk, noted (cxz_vbi)
at('cxbfind', "call cxbis\nbeqz BF3 a0\n", "call cxbis\nbeqz BF3 a0\nld 0 s7 a0\ncall cxzisvp\nbnez BFZ a0\n", 'replace');
at('cxbfind', "ld TY_base a0 a0\nmv s5 a1\nmv s6 a2\ncall fields\nbeqz BF3 a2", "mv s5 a1\nmv s6 a2\ncall cxzfld\nbeqz BF3 a2", 'replace');
at('cxbfind', "BF9:\nleave8\n", "BFZ:\nld 0 s7 a0\nmv s4 a1\ncall cxzskip\nbnez BF3 a0\nmv s4 a0\nld 0 s7 a1\ncall cxzvoff\nmv a0 s10\nmv a1 s11\nld 0 s7 a0\ncall cxtty\nbeqz BF3 a0\nmv s5 a1\nmv s6 a2\ncall cxzfld\nbeqz BF3 a2\nadd s10 a0 a0\nla cxz_vbi t0\naddi 1 s11 t1\nsd 0 t1 t0\nla cxz_vbs t0\nsd 0 s4 t0\nla cxz_vbo t0\nsd 0 s10 t0\nleave8\n", 'after');
# cxtoffn: the same for a subobject
at('cxtoffn', "enter8\nmv a0 s4\nmv a1 s5\nmv a2 s6\n", "enter8\nla cxz_vbi t0\nsd 0 zero t0\nmv a0 s4\nmv a1 s5\nmv a2 s6\n", 'replace');
at('cxtoffn', "call cxbis\nbeqz TO3 a0\n", "call cxbis\nbeqz TO3 a0\nld 0 s7 a0\ncall cxzisvp\nbnez TOZ a0\n", 'replace');
at('cxtoffn', "mv s5 a1\nmv s6 a2\ncall cxtoffn\nbltz TO3 a0", "mv s5 a1\nmv s6 a2\ncall cxzoffn\nbltz TO3 a0", 'replace');
at('cxtoffn', "TO9:\nleave8\n", "TOZ:\nld 0 s7 a0\nld TY_base s4 a1\ncall cxzskip\nbnez TO3 a0\nld TY_base s4 a0\nld 0 s7 a1\ncall cxzvoff\nmv a0 s10\nmv a1 s11\nld 0 s7 a0\ncall cxtty\nbeqz TO3 a0\nmv s5 a1\nmv s6 a2\ncall cxzoffn\nbltz TO3 a0\nadd s10 a0 a0\nla cxz_vbi t0\naddi 1 s11 t1\nsd 0 t1 t0\nla cxz_vbs t0\nld TY_base s4 t1\nsd 0 t1 t0\nla cxz_vbo t0\nsd 0 s10 t0\nleave8\n", 'after');
# a field through a virtual base (index), a conversion up to one (cxtup): its offset from the vtable; down from one as laid
# out (a thunk's, the class most derived)
at('index', "call fields\nbeqz MS a2\nmv a1 s8", "call fields\nbeqz MS a2\ncall cxzadj\nmv a1 s8", 'replace');
at('cxtup', "mv a0 s8\ncall push\nla cc_bool a0", "mv a0 s8\ncall cxzadj\ncall push\nla cc_bool a0", 'replace');
at('cxtup', "blez TP9 a0\nneg a0 a0", "blez TP9 a0\nneg a0 a0\nla cxz_vbi t0\nsd 0 zero t0", 'replace');
save();

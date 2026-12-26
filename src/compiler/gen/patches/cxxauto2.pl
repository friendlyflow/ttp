# cxxauto2.pl: Q17's follow-ups as the user chose them (lane A-cxx16, the
# user's (a) everywhere, 2026-12-20), after cxxauto.pl:
#
#   first:            p:                limit:      origin:
#     auto              auto              auto        constexpr
#     & reference       * pointer         L           Pt
#     table             origin            10          fields
#       0               & address                     2
#     & address                                       2
#
# (1-3, 5, 6) auto under * pointer, & reference or && moved (decl's run,
# cxudrun): the words after auto are the type run's; the value after them
# is typed as before (cxutry), and the variable's type is the value's (a
# reference is an address): each word takes one address off it for auto's
# own type (cxustrip), what cxu_tab notes, so typerun gives the same type
# where it meets the run; a value that is no address there stops. auto of
# a class (p: / auto / make_pt / 1 / 2) and auto x{5} (csema writes
# x: / auto / 5) need nothing new.
#
# (4) a global's or a static's auto (dtype, cxugdef before its typerun):
# the global's value typed as a local's (cxutry), into cxu_tab, so
# every typerun of the global's run has it (global, primary, ...).
#
# (7) a constexpr object its constructor built while csema compiled: the
# leaf fields right after the constexpr definition's type leaf is dropped
# with the mark (cxkdrop, cxkfields) and the definition noted (cxk_tab's
# flag 2): its items are its fields' values as C's; a global so noted is
# no global of a struct with a constructor (cxmglobs leaves it: no call of
# the constructor at program start), a local is C's already (csema writes
# no constructor's call for it).
#
# A value typed for auto only (cxutry) makes no temporary (cxu_try: cxmtpush
# pushes no exit action for it).
#
# Nor does it stop for want of a temporary (wtemp: a double on arm, a global's
# auto typed where no function reserved one): cxutry lifts the limits of
# the temporaries (lookcache 168, wt_lim) and puts them and wt_next back
# (its code is thrown away). Test: src/cxx m1/autorefs on arm (ratio).
#
# C has no leaf auto or constexpr, so C's output is byte for byte the same.
# Tests: progs/cauto2, cautofail4 (ctest), src/cxx tests/m1 autorefs,
# cexprobjs (ff-check).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
# $new put before (after, or in place of) the instructions $src in
# function $fn: they are there once, at one level
sub at {
    my ($fn, $src, $new, $where) = @_;
    my ($from, $to) = find(\$t, $fn);
    my $e = substr($t, $from, $to - $from);
    my @hit;
    for my $n (4, 6, 8, 10, 12, 14, 16) {
        my $a = asm($n, $src);
        my $c = () = $e =~ /^\Q$a\E/mg;
        die "cxxauto2: $fn: $src found $c times\n" if $c > 1;
        push @hit, [$n, $a] if $c == 1;
    }
    die "cxxauto2: $fn: $src not found once\n" unless @hit == 1;
    my ($n, $a) = @{ $hit[0] };
    my $ins = asm($n, $new);
    my $rep = $where eq 'before' ? $ins . $a : $where eq 'after' ? $a . $ins : $ins;
    $e =~ s/^\Q$a\E/$rep/m;
    substr($t, $from, $to - $from) = $e;
}

# the word (cc_cxxwords: declared on the shared page, make decls)
once(\$t, "friend\\x00auto\\x00constexpr\\x00\\x00\n", "friend\\x00auto\\x00constexpr\\x00fields\\x00\\x00\n", 'cc_cxxwords');

# ---- the messages (cc's) ---------------------------------------------------------
my @msgs = (['aptr', 'ttpc: auto under * pointer, & reference or && moved of a value that is no address of as many, in\x20']);
# (no value: cxxauto.pl's message, in its cxu_s: after auto and its first message)
my $aone0 = length("auto") + length("ttpc: auto with no type known for it (a global's or a parameter's auto, or a function's result that no compiled return gives)\n");
my $aone1 = length("ttpc: auto takes its type from one value, in ");
my (%off, %len);
my $o = 0;
my $data = "      cxv_s:\n";
for my $m (@msgs) {
    (my $plain = $m->[1]) =~ s/\\x20/ /g; $plain =~ s/\\n/\n/g;
    $off{$m->[0]} = $o; $len{$m->[0]} = length $plain; $o += length $plain;
    $data .= "        ascii\n          $m->[1]\n";
}
$data .= "      align\n        8\n";
sub msgu { my ($node) = @_; "mv $node a0\nld NODE_content a0 a3\nlbu NODE_content_len a0 a4\nadd a4 a3 t0\nlbu -1 t0 t0\naddi -58 t0 t0\nseqz t0 t0\nsub t0 a4 a4\nla cxu_s a1\naddi $aone0 a1 a1\nli $aone1 a2\ncall die_name\n" }
sub msg { my ($m, $node) = @_; "mv $node a0\nld NODE_content a0 a3\nlbu NODE_content_len a0 a4\nadd a4 a3 t0\nlbu -1 t0 t0\naddi -58 t0 t0\nseqz t0 t0\nsub t0 a4 a4\nla cxv_s a1\naddi $off{$m} a1 a1\nli $len{$m} a2\ncall die_name\n" }
# (the words after auto, a0..a1 a run: s6 the value's start, s8 how many words; the registers enter8's)
my $words = "
UWP:
    bgeu rel:UWV s5 s6
    ld 0 s6 a0
    lbu NODE_children_len a0 t0
    bnez UWV t0
    call kwof
    call cxrkw
    li KW_content t0
    bne rel:UWV t0 a0
    addi 8 s6 s6
    addi 1 s8 s8
    j UWP
UWV:
";
my $p = cfn('cxustrip', "the type a0 with a1 addresses taken off (auto's own under as many * pointer, & reference, && moved), or 0 where it is no address of as many", "
    enter2
    mv a0 s4
    mv a1 s5
US1:
    mv s4 a0
    beqz US9 s5
    li TY_ADDRESS t1
    call iskind
    beqz US0 a0
    ld TY_base s4 s4
    addi -1 s5 s5
    j US1
US0:
    li 0 a0
US9:
    leave2
", 6)
. cfn('cxuwrun', "decl's type run a0..a1 starting with the leaf auto (s4..s5 kept in a2/a3 by the caller): the value after the words * pointer, & reference, && moved typed (cxutry), auto's own type noted in cxu_tab; a0 the variable's type, a1 the value's start", "
    enter8
    mv a0 s4
    mv a1 s5
    addi 8 s4 s6
    li 0 s8
$words
    bgeu rel:UWX s5 s6
    mv s6 a0
    mv s5 a1
    call cxutry
    mv a0 s7
    mv s8 a1
    call cxustrip
    beqz UWY a0
    mv a0 a1
    ld 0 s4 a0
    call cxuput
    mv s7 a0
    mv s6 a1
    leave8
UWX:
    la wfn_node t0
    ld 0 t0 a0
    bnez UWN a0
    ld 0 s4 a0
UWN:
" . msgu('a0') . "
UWY:
    la wfn_node t0
    ld 0 t0 a0
    bnez UWM a0
    ld 0 s4 a0
UWM:
" . msg('aptr', 'a0'), 6)
. cfn('cxugdef', "dtype's type run a0..a1 of a definition of kind a2 (1 a function: its returns give its auto): a global's starting with a definition's auto has its type from its value, each time (each pass the same; cxuwrun); a0, a1 kept", "
    enter3
    mv a0 s4
    mv a1 s5
    li 1 t0
    beq rel:GD9 t0 a2
    bgeu rel:GD9 s5 s4
    ld 0 s4 a0
    call cxuisauto
    beqz GD9 a0
    ld 0 s4 a0
    call cxuslot
    ld 0 a0 t0
    beqz GD9 t0
    mv s4 a0
    mv s5 a1
    call cxuwrun
GD9:
    mv s4 a0
    mv s5 a1
    leave3
", 6);
once(\$t, "\n      cxudrun:\n", "\n$p$data      cxudrun:\n", 'cc cxudrun');

# decl's run: the words after auto (cxuwrun in place of cxutry's one value)
at('cxudrun', "addi 8 s4 s6\nbgeu rel:UDX s5 s6\nmv s6 a0\nmv s5 a1\ncall cxutry\nmv a0 s7\nld 0 s4 a0\nmv s7 a1\ncall cxuput\nmv s7 a0\nmv s6 a1\nleave5", "mv s4 a0\nmv s5 a1\ncall cxuwrun\nleave5", 'replace');

# a global's auto: dtype finds its type before its typerun
at('dtype', "call typerun\nla tdefonly t3", "mv s8 a2\ncall cxugdef\n", 'before');

# a value typed for auto only (cxutry) makes no temporary's exit action: cxu_try, cxmtpush
once(\$t, "\n  cxu_n:\n", "\n  cxu_try:\n    reserve\n      8\n  cxu_n:\n", 'cxu_n');
at('cxutry', "mv a1 s5\ncall optflush", "la cxu_try t0\nld 0 t0 t1\naddi 1 t1 t1\nsd 0 t1 t0\n", 'after');
at('cxutry', "mv s6 a0\ncall cxuconv", "la cxu_try t0\nld 0 t0 t1\naddi -1 t1 t1\nsd 0 t1 t0\n", 'before');
at('cxutry', "addi -288 sp sp\nla ccs a0\nmv sp a1", "addi -320 sp sp\nla lookcache t0\nld 168 t0 t1\nsd 288 t1 sp\nli -1 t1\nsd 168 t1 t0\nla wt_lim t0\nld 0 t0 t1\nsd 296 t1 sp\nli -1 t1\nsd 0 t1 t0\nla wt_next t0\nld 0 t0 t1\nsd 304 t1 sp\nla ccs a0\nmv sp a1", 'replace');
at('cxutry', "addi 288 sp sp\nla cxu_try t0", "ld 288 sp t1\nla lookcache t0\nsd 168 t1 t0\nld 296 sp t1\nla wt_lim t0\nsd 0 t1 t0\nld 304 sp t1\nla wt_next t0\nsd 0 t1 t0\naddi 320 sp sp\nla cxu_try t0", 'replace');
at('cxmtpush', "enter5\nmv a0 s4\nmv a1 s5", "la cxu_try t0\nld 0 t0 t0\nbnez TP9 t0\n", 'after');

# ---- fields (cxmmeth's) ------------------------------------------------------------
my $fdata = "    cxf_s:\n      ascii\n        fields\n    align\n      8\n";
my $q = cfn('cxkfields', "the definition a0, its constexpr just dropped: a leaf fields right after its type leaf (the first leaf after private, protected, static) dropped too, the later ones one earlier; 1 if so, else 0", "
    enter5
    mv a0 s4
    lbu NODE_children_len s4 s6
    ld NODE_children s4 s7
    li 0 s5
KF3:
    bgeu rel:KF0 s6 s5
    slli 3 s5 t0
    add t0 s7 t0
    ld 0 t0 a0
    lbu NODE_children_len a0 t1
    bnez KF0 t1
    call cxkword
    li 2 t0
    bne rel:KF4 t0 a0
    addi 1 s5 s5
    j KF3
KF4:
    addi 1 s5 s8
    bgeu rel:KF0 s6 s8
    slli 3 s8 t0
    add t0 s7 t0
    ld 0 t0 a0
    lbu NODE_children_len a0 t1
    bnez KF0 t1
    la cxf_s a1
    li 6 a2
    call cxmword
    beqz KF0 a0
KF1:
    addi 1 s8 t0
    bgeu rel:KF2 s6 t0
    slli 3 s8 t1
    add t1 s7 t1
    ld 8 t1 t2
    sd 0 t2 t1
    mv t0 s8
    j KF1
KF2:
    addi -1 s6 s6
    sb NODE_children_len s6 s4
    li 1 a0
    leave5
KF0:
    li 0 a0
    leave5
", 4)
. cfn('cxkisf', "1 if the definition a0 was a constexpr object with its fields (cxk_tab's flag 2), else 0", "
    la cxk_n t0
    ld 0 t0 t1
    la cxk_tab t2
KS1:
    beqz KS0 t1
    ld 0 t2 t3
    beq rel:KSY t3 a0
    addi 16 t2 t2
    addi -1 t1 t1
    j KS1
KSY:
    ld 8 t2 a0
    srli 1 a0 a0
    andi 1 a0 a0
    ret
KS0:
    li 0 a0
    ret
", 4);
once(\$t, "\n    cxkdrop:\n", "\n$q    cxkdrop:\n", 'cxmmeth cxkdrop');
once(\$t, "\n    cxk_s:\n", "\n$fdata    cxk_s:\n", 'cxmmeth data');

# cxkdrop: the leaf fields after the type leaf goes with the mark, the definition noted with flag 2
at('cxmmeth/cxkdrop', "addi 8 s7 s7\nsd NODE_children s7 s4\naddi -1 s6 s6\nsb NODE_children_len s6 s4", "mv s4 a0\ncall cxkfields\nslli 1 a0 a0\nor a0 s5 s5\n", 'after');

# cxmglobs: a global so noted is no global of a struct with a constructor
at('cxmglobs', "lbu NODE_content_len s8 t0\nli 2 t1\nbltu rel:GB3 t1 t0", "mv s8 a0\ncall cxkisf\nbnez GB3 a0\n", 'before');
save();

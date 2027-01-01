# cxxvbase.pl: C++'s batch 3 (M2 Q22, the user's choices of 2026-12-30,
# provisional), after cxxmulti.pl. First part, Q22a (a): a primary base
# that is not first. csema keeps the base nodes in C++'s order:
#
#   D:
#     struct
#     base
#       E
#     base
#       V
#
# and Itanium lays out the first dynamic base (V) at 0, the others after
# it in their order. P0 (cxpprim, in cxvinfo after its bases are worked
# out) moves that base node before the other base nodes, so that the
# layout (fields, cxtlay), the offsets (cxtoffn, cxbfind) and the vtable
# groups (cxtwalk: the primary base has none) take it first. The order of
# construction is the constructor's calls, which do not move.
# Second part: a class with a vptr of its own whose bases have none
# (struct D : E { virtual int f (); }): the vptr at 0, as g++ puts it, the
# bases after it (cxvdyn puts the vptr field before the base nodes; an
# empty base stays at 0), and the walks that lay out the bases alone
# (cxtoffn, cxbfind) start after it (cxpvp).
# Tests: src/cxx tests/m1/primary, ownvptr (ff-check).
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
        die "cxxvbase: $fn: $src found $c times\n" if $c > 1;
        push @hit, [$n, $a] if $c == 1;
    }
    die "cxxvbase: $fn: $src not found once\n" unless @hit == 1;
    my ($n, $a) = @{$hit[0]};
    my $b = asm($n, $new);
    my $r = $where eq 'before' ? "$b$a" : $where eq 'after' ? "$a$b" : $b;
    $e =~ s/^\Q$a\E/$r/m;
    substr($t, $from, $to - $from) = $e;
}

# ---- P0: the primary base first ------------------------------------------------------
my $p0 = cfn('cxpprim', "the struct a0's first dynamic base node moved before its other base nodes, where one that is not dynamic comes first\n(Itanium's primary base, laid out at 0: M2 Q22a (a)); its bases are worked out (cxtallb)", "
    enter5
    ld NODE_children a0 s5
    lbu NODE_children_len a0 s6
    li 0 s7
PP1:
    beqz PP9 s6
    ld 0 s5 a0
    call cxtisbn
    beqz PP3 a0
    ld 0 s5 a0
    call cxtbnode
    call cxvinfo
    ld 16 a0 t0
    bnez PP4 t0
    bnez PP3 s7
    mv s5 s7
PP3:
    addi 8 s5 s5
    addi -1 s6 s6
    j PP1
PP4:
    beqz PP9 s7
    ld 0 s5 s8
PP5:
    bgeu rel:PP6 s5 s7
    ld -8 s5 t1
    sd 0 t1 s5
    addi -8 s5 s5
    j PP5
PP6:
    sd 0 s8 s7
PP9:
    leave5
", 6);
once(\$t, "\n      cxtallb:\n", "\n$p0      cxtallb:\n", 'cxtallb');
at('cxvinfo', "mv s4 a0\ncall cxtallb\n", "mv s4 a0\ncall cxpprim\n", 'after');
# ---- P2: the bases after a vptr of the class's own -------------------------------------
my $p2 = cfn('cxpvp', "the bits that a vptr field of the struct node a0's own takes before its base nodes (its child after struct is _vptr.: cxvdyn's,\nwhere no base is dynamic), else 0", "
    enter5
    mv a0 s4
    li 0 s5
    lbu NODE_children_len s4 t0
    li 2 t1
    bltu rel:PV9 t1 t0
    ld NODE_children s4 s6
    ld 8 s6 s7
    lbu NODE_content_len s7 t0
    li 6 t1
    bltu rel:PV9 t1 t0
    ld NODE_content s7 a0
    li 6 a1
    la cxp_s a2
    li 6 a3
    call streq
    beqz PV9 a0
    lbu NODE_children_len s4 s8
PV2:
    beqz PV9 s8
    ld 0 s6 a0
    call cxbis
    bnez PV3 a0
    addi 8 s6 s6
    addi -1 s8 s8
    j PV2
PV3:
    ld 0 s6 a0
    call cxtty
    beqz PV9 a0
    mv a0 a1
    li TY_ADDRESS a0
    li 0 a2
    call newtype
    call tsize
    slli 3 a0 s5
PV9:
    mv s5 a0
    leave5
", 6);
my $data2 = "      cxp_s:\n        ascii\n          _vptr.\n      align\n        8\n";
once(\$t, "\n      cxtty:\n", "\n$p2$data2      cxtty:\n", 'cxtty');
at('cxtoffn', "TO1:\nld TY_base s4 t0\nld NODE_children t0 s7\nlbu NODE_children_len t0 s8\nli 0 s9", "TO1:\nld TY_base s4 a0\ncall cxpvp\nmv a0 s9\nld TY_base s4 t0\nld NODE_children t0 s7\nlbu NODE_children_len t0 s8", 'replace');
at('cxbfind', "ld NODE_children s4 s7\nlbu NODE_children_len s4 s8\nli 0 s9", "mv s4 a0\ncall cxpvp\nmv a0 s9\nld NODE_children s4 s7\nlbu NODE_children_len s4 s8", 'replace');
# P0: the vptr field of the class's own before its base nodes (cxxvirt put it after the first one)
at('cxvdyn', "li 1 s9\nli 2 t0\nbltu rel:VD1 t0 s6", "li 1 s9\nld 32 s5 t0\nbeq rel:VD1 s4 t0\nli 2 t0\nbltu rel:VD1 t0 s6", 'replace');
save();

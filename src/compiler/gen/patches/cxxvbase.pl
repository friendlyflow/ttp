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
# Tests: src/cxx tests/m1/primary (ff-check).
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
save();

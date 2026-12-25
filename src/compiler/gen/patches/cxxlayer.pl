# cxxlayer.pl: room for the C++ layer's functions after ports' chain (the
# merge of origin/ports 02c97ce into ff/cxx, 2026-12-21). ports' patches
# filled cc's layers 1: and 4: and the page's 0: further, and with the
# cxx patches after them cc/1: had 259 children, cc/4: 278 and 0: 256 (the
# limit is 255). This patch, last of the cxx patches that were there then,
# moves what they put in those places to a new layer of cc, 5: (layers are
# transparent: a name in one is the page's, so every call stays as it is):
# the runs cxnkind: .. cxq_s: (cc/1:), cxmfind: .. cxm_tmsg: (cc/4:), each
# with the align after its last data. The new layer goes after cc/4:,
# before cc's label weakfnq (4:'s end is data; weakfnq is only called).
# A name in cc's layers is cc's only (cc is a function): the page's
# cxuslot (called outside cc) and cxmmeth go in a layer 5: of the page's
# 0: instead, at 0:'s end (its own children 255 then; where s5rec.pl's
# layer 0: is 0:'s last child, at that layer's end). Nothing
# is compiled otherwise: the program's code and data are the same, in
# another order. Later cxx patches name these functions by path (find skips
# layers) or by label, so they apply as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# the text of the item at indentation $ind named $first, through the item
# named $last and the unnamed items (align) after it; cut out of $t
sub run {
    my ($ind, $first, $last) = @_;
    my $sp = ' ' x $ind;
    my $c = () = $t =~ /^\Q$sp$first:\E\n/mg;
    die "cxxlayer: $first: found $c times\n" unless $c == 1;
    my $i = $-[0] if $t =~ /^\Q$sp$first:\E\n/m;
    die "cxxlayer: $last not after $first\n" unless $t =~ /^\Q$sp$last:\E\n/mg && $-[0] >= $i;
    pos($t) = $+[0];
    # the last item's subtree, then unnamed siblings (align) and theirs
    while ($t =~ /\G((?:\Q$sp\E {2,}[^\n]*\n)*)/gc) {
        last unless $t =~ /\G\Q$sp\E(align)\n/gc;
    }
    my $j = pos($t);
    my $s = substr($t, $i, $j - $i);
    substr($t, $i, $j - $i) = '';
    $s;
}
my $r1 = run(6, 'cxnkind', 'cxq_s');
my $r4 = run(6, 'cxmfind', 'cxm_tmsg');
die "cxxlayer: cc has a layer 5: already\n" if $t =~ /^    5:\n/m;
once(\$t, "\n    weakfnq:\n", "\n    5:\n$r1$r4    weakfnq:\n", 'cc weakfnq');
# the page's 0: (no function: a layer in it is the page's): cxuslot and cxmmeth in a layer 5: at 0:'s end
my $u = run(2, 'cxuslot', 'cxuslot');
my $m = run(2, 'cxmmeth', 'cxmmeth');
s/^/  /mg for $u, $m;
$t =~ /^1:\n/m or die "cxxlayer: no layer 1:\n";
my $at = $-[0];
# (-O2, where s5rec.pl ran first: 0:'s last child is already a layer 0: of its own, s5rec's; they go at its end instead)
my ($lastkid) = substr($t, 0, $at) =~ /.*^(  \S[^\n]*)\n(?:    [^\n]*\n|\n)*\z/ms;
substr($t, $at, 0) = (defined $lastkid && $lastkid eq '  0:' ? '' : "  5:\n") . "$u$m";
save();

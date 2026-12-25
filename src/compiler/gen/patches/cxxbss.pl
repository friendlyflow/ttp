# cxxbss.pl: the C++ layer's reserves (cxm_ cxs_ cxu_ cxk_ and en_def, bss
# only, read by name) move, in their order, from the root's layer 3 to the
# start of its layer 4. Layer 3 had 253 children with them, and check-Ol's
# copy (optlcheck.pl, optxcheck.pl: their reserves after optc_s) then had
# 263, over 255 (found by the ports-check of 43d5e599, 2026-12-25). Layer 4
# held 44. Run last of the cxx patches; later ones that name these reserves
# find them in layer 4.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
my $a = index($t, "\n3:\n"); my $b = index($t, "\n4:\n");
die "cxxbss: no root layers 3 and 4\n" unless $a >= 0 && $b > $a && index($t, "\n3:\n", $a + 1) < 0 && index($t, "\n4:\n", $b + 1) < 0;
my $l3 = substr($t, $a + 4, $b + 1 - ($a + 4));
my (@keep, @move);
while ($l3 =~ /^(  ([^ \n][^\n]*):\n(?:   [^\n]*\n)*)/mg) {
    my ($node, $name) = ($1, $2);
    if ($name =~ /^(?:cx[msuk]_|en_def$)/) {
        die "cxxbss: $name is not a reserve\n" unless $node =~ /\A  [^\n]*\n    reserve\n      \d+\n\z/;
        push @move, $node;
    } else { push @keep, $node }
}
die "cxxbss: layer 3 is not its children\n" unless join('', @keep, @move) eq '' || length(join('', @keep, @move)) == length($l3);
die "cxxbss: no C++ reserves in layer 3\n" unless @move;
substr($t, $b + 1, 3) = "4:\n" . join('', @move);
substr($t, $a + 4, length $l3) = join('', @keep);
save();

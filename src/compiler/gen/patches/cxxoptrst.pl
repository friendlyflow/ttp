# cxxoptrst.pl: cxutry (cxxauto.pl: a value compiled for its type only, its
# code thrown away) forgets what -O holds as generic does (C11's _Generic,
# the same trial): the list of -O's states it zeroes is generic's own, so a
# state a later -O patch adds and generic zeroes is zeroed here too. Found
# by the merge of origin/ports 02c97ce (2026-12-21): optck.pl's held li
# (optck_v) of the thrown-away code came out in the next statement's code
# (progs/cauto2 -O, gpt: / auto / * pointer / table / 2 / & address, read
# as li 2 in place of gpt's address). Run after cxxauto.pl; C has no auto,
# and without -O nothing is held: C's output and -O's of C are the same.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
sub zeroes {
    my ($fn) = @_;
    my ($from, $to) = find(\$t, $fn);
    my $e = substr($t, $from, $to - $from);
    my @r;
    my $sd = '(?:^ +sd\n +\d+\n +zero\n +t0\n)+';
    while ($e =~ /((?:^ +la\n +opt_held\n +t0\n$sd)(?:^ +la\n +[a-z_0-9]+\n +t0\n$sd)*)/mg) {
        push @r, [$-[1], $+[1], $1];
    }
    die "cxxoptrst: $fn: no zeroes of opt_held and after\n" unless @r;
    my ($b) = sort { length($b->[2]) <=> length($a->[2]) } @r;
    ($from + $b->[0], $from + $b->[1], $b->[2]);
}
my (undef, undef, $g) = zeroes('cc/generic');
my ($cf, $ct, $c) = zeroes('cc/cxutry');
die "cxxoptrst: generic zeroes no or_sn\n" unless $g =~ /^ +or_sn\n/m;
my ($gi) = $g =~ /^( +)la\n/m; my ($ci) = $c =~ /^( +)la\n/m;
$g =~ s/^$gi/$ci/mg;
substr($t, $cf, $ct - $cf) = $g;
save();

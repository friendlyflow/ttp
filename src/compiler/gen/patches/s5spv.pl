# s5spv.pl: -O, what sp is cleared whole at each pass's start (lane S5),
# after optsync.pl; run on ttpc.ff.
#
#   optsync.pl's resets at each pass's start (and generic's compile, and
#   cxxauto.pl's copy of them) clear
#   opt_spk (sp not known), opt_spset, opt_spdrop and opt_insync, but not
#   the value opt_spv nor opt_spnew. They are read only where opt_spk or
#   opt_spset says they hold (the code is the same), but par.pl's samples
#   take them (par_vars 37, 38): the second pass began with the first's
#   last opt_spv, the first with 0, and up to the first syncsp's cc_spfp
#   the samples differ: ttpc -j stopped with "the second pass does not
#   meet the state the first recorded" (aarch64 -O, -j0, -j3 and up). The
#   resets now clear opt_spv and opt_spnew too.
#
# Nothing a pass emits changes: the two are read only once set again in
# that pass. Without -O every byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
exit if $tf =~ m{macros/};

my $n = ($t =~ s/^( +)(la\n\1  opt_spk\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n\1la\n\1  opt_spset\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n\1la\n\1  opt_spdrop\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n\1la\n\1  opt_insync\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n)/$1 . $2 . join('', map { "$1la\n$1  $_\n$1  t0\n$1sd\n$1  0\n$1  zero\n$1  t0\n" } qw(opt_spv opt_spnew))/mge);
$n >= 2 or die "s5spv: the resets: $n\n";
save();

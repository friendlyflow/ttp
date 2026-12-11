# jcfareset.pl: each pass starts with the CFA's offset and its place at 0
# (fault 63: ttpc -j stopped on all of glibc in ff, x86_64's reachall
# program: "the second pass does not meet the state the first recorded ...
# 0000000000000000 0000001200000021", par_vars' entry 18, eh_cfn's 56 bytes,
# byte 32: eh_cfa). compile_page set eh_cfn, eh_cka, eh_cby, eh_cfun and
# eh_cfp at a pass's start (asmcfi.pl) but not eh_cfa and eh_cpc, which a
# procedure sets as it starts: the second pass began with the last
# procedure's of the first (x86_64's CFA offset 8 at least), where the
# first's sample at the list's place 0 had 0; -j and -j0 stopped, -j1 has
# no samples. Now both are 0 there too. Test: progs/cjcfa (-j0 and -j4, 4
# targets).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
my $old = "      la\n        eh_cfp\n        t0\n      sd\n        0\n        zero\n        t0\n";
edit(\$t, 'compile_page', $old => $old . asm(6, "
    la eh_cfa t0
    sd 0 zero t0
    la eh_cpc t0
    sd 0 zero t0
"));
save();

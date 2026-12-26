# cxxlocal.pl: a C++ local of a class is built and destroyed by calls the
# tree has (lane A-cxx, the user's choice Q5's 1B, 2026-12-09), after
# cxxref.pl. The declaration only reserves the local (t: / S); csema writes
# its constructor as a statement after it in the method-call shape
# (t / S / 5, t / S / .) and its destructor's calls at every exit of its
# block, newest first (t / ~S / .). So ttpc no longer runs a local's
# constructor where it is declared (decl's cxmdecl, cxxctor.pl's Q2 form
# f: / F / 3) nor makes its destructor an exit action (secl's cxmdnode,
# Q3's implicit destructor): both hooks and functions go. Temporaries keep
# theirs (cxxtemp.pl), globals ::init: and __cxa_atexit (cxxctor.pl).
# Tests: progs/cctors, progs/ctemps, progs/crefs (ctest), src/cxx
# tests/m1 (ff-check).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'cc/decl', "          call\n            zerosz\n" . asm(10, "
    mv s9 a0
    mv s7 a1
    call cxmdecl
    bnez L9 a0
") => "          call\n            zerosz\n");
edit(\$t, 'cc/secl', "          clval\n" . asm(8, "
    bnez CK a0
    mv s4 a0
    call cxmdnode
    beqz C9 a0
CK:
") => "          clval\n" . asm(8, "
    beqz C9 a0
"));
for my $f (qw(cxmdecl cxmdnode)) {
    my ($s, $e) = find(\$t, "cc/$f");
    substr($t, $s, $e - $s) = '';
}
once(\$t, "\n  cxm_dn:\n    reserve\n      64\n", "\n", 'cxm_dn');
die "cxxlocal: cxmdecl, cxmdnode or cxm_dn still named\n" if $t =~ /^\s*(cxmdecl|cxmdnode|cxm_dn)$/m;
save();

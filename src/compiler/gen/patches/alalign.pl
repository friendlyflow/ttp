# alalign.pl: F-12, a call's stack in a function with alloca or a VLA. There
# SP is F - (depth - al_base) (F the low end of the alloca blocks, 16-aligned
# below FP: the stub's FP - al_mxd, cc_alloca's & -16), where it is FP -
# depth in any other function, and the calls align SP by depth alone
# (x86_64's x64call: depth + what it pushes, to 16). al_base, the depth at
# the mark (ccalloca's ccamark) and at each statement (alstmt), was the
# depth itself: where that was 8 mod 16 (a local of 8 bytes after the
# VLA), every call of the statement went in with SP 8 off the ABI's 16:
# gcc's movaps in printf, from a destructor that _dl_close_worker's
# _dl_catch_exception ran (elf's tst-align at dlclose, SIGSEGV). al_base
# is now the depth rounded down to 16, so SP keeps FP - depth's alignment
# (SP sits up to 8 bytes lower; every use of al_base goes through albsub
# and albneg). The same on every target, whose calls all count on FP -
# depth (progs/calalign: riscv64 was 8 off as x86_64 was, aarch64 and
# arm were not). Test: progs/calalign.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

for my $f (['cc/alstmt', 8], ['cc/ccalloca', 10]) {
    my ($n, $i) = @$f;
    edit(\$t, $n, asm($i, "la ccs t0\nld CC_depth t0 t1\nla al_base t0\nsd 0 t1 t0") =>
        asm($i, "la ccs t0\nld CC_depth t0 t1\nandi -16 t1 t1\nla al_base t0\nsd 0 t1 t0"));
}
save();

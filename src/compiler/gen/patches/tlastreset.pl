# tlastreset.pl: tsum scans each top-level statement with tlast 0 (fault
# 64 (2), a123068's rule). tlast (tscanlocal.pl) says that tscan's node is
# an item of a : (a statement expression's value: a local named there keeps
# its temporary's room); tscan sets it for each child it scans, but tsum
# called tscan on the body's statements without it, so a statement that
# names a local read the last value of the scan before (another function's,
# whatever was scanned last), and the room could differ between the passes:
# progs/calignlit with -O on aarch64 stopped "label moved between the
# passes". Now tsum sets tlast 0 before each statement.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'cc/tsum', asm(10, "ld 0 s4 a0\ncall tscan") => asm(10, "la tlast t0\nsd 0 zero t0\nld 0 s4 a0\ncall tscan"));
save();

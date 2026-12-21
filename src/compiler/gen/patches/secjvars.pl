# secjvars.pl: -j's samples keep sec_vars as a count and its entries (512
# bytes each), not as all of its 8200 bytes. Each pass clears only the
# count, so an entry the first pass made stayed in the second's bytes until
# the second made it again: before that place the second pass's state was
# not the first pass's sample ("ttpc -j: the second pass does not meet the
# state the first recorded", sec_vars' first or second entry; check30's
# whole-* reach programs, whose globals of .data.rel.ro and .note.ABI-tag
# make sections since F-13; -j0 stopped at the list's place 0). What the
# second pass reads of sec_vars is its entries below the count only.
# Test: progs/csecjvars (+defs, a library: its globals are met in the list),
# CPROGS, and in ctime with -j0 on each target.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

once(\$t, "    dword\n      1\n    dword\n      sec_vars\n    dword\n      0\n    dword\n      8200\n",
    "    dword\n      2\n    dword\n      sec_vars\n    dword\n      0\n    dword\n      512\n", 'par_vars sec_vars');
save();

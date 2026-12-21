# secfull.pl: a global of a section that secentry cannot make (its 16
# sections taken, or no global of the program's pages of it) is compiled
# as a global of none, where it stands, and ttpc goes on; it stopped there
# ("ttpc: cannot compile: __evoke_link_warning_setnetent", check29's reach
# programs on 4 targets: F-13 kept glibc's 110 link_warning sections,
# .gnu.warning.<name>, each a section of its own). A section's bounds
# (__start_, __stop_) still need their section: secfind stops loudly where
# there is none. Test: progs/cdotsect.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'cc/secdefer',
    "          1 if the global a0 is of a section, put off for secplace (while it places none); else 0\n",
    "          1 if the global a0 is of a section, put off for secplace (while it places none); else 0 (also where secentry makes no section of it: a global of none, where it stands)\n",
    "          call\n            secentry\n        beqz\n          D7\n          a0\n        li\n          1\n          a0\n        leave1\n        D7:\n          mv\n            s4\n            a0\n          call\n            bad\n",
    "          call\n            secentry\n        beqz\n          D8\n          a0\n        li\n          1\n          a0\n        leave1\n");
# secentry: past 16 sections none is made (0), as where no global is of it
edit(\$t, 'cc/secentry', asm(10, "
    li 16 t0
    bgeu rel:E7 t0 s7
"), asm(10, "
    li 16 t0
    bgeu rel:E8 t0 s7
"));
save();

# fsrunconv.pl: a type word's conversion (long / n) reads no fs left by an
# earlier type run (the fault 58 audit: state one compile leaves that the
# next reads). ptrsuf sets cc_fsrun when a type run has fs before a
# * pointer (fsword.pl); typerun clears it, and a cast (unary) and convert
# take and clear it after their type's run. primary's type word as a
# value, type / operand, calls convert without a type run: after a
# declaration of an fs pointer without an item, in that function or one
# compiled before, its conversion added the thread pointer's base. Now
# that branch clears cc_fsrun before convert. Test: progs/cfsrun (x86_64).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'cc/primary',
    "        L14:\n          mv\n            a0\n            a1\n          ld\n            NODE_children\n            s4\n            a2\n          mv\n            s4\n            a0\n          call\n            convert\n" =>
    "        L14:\n" . asm(10, "
    la cc_fsrun t0
    sd 0 zero t0
") . "          mv\n            a0\n            a1\n          ld\n            NODE_children\n            s4\n            a2\n          mv\n            s4\n            a0\n          call\n            convert\n");
save();

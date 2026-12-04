# zerosize.pl: a local of no bytes gets no zeroing (fault 43, tests4's io
# tst-read-zero, 2026-12-02: struct test_st {} test_info[16], an array of an
# empty struct). decl (a local), complit, complita and complits (a compound
# literal's room) zero the room they take with the target's cc_zero, a
# byte loop that stores first and counts down after (sb, addi, addi, bne
# on riscv64; movb, inc, dec, jne on x86_64; strb, subs, bne on arm and
# aarch64), after li t1 of the room's size. Of 0 bytes the count wrapped:
# the loop stored on past the frame until it faulted. Now each goes
# through zerosz, which emits nothing for a size of 0 (sizeof stays 0, the
# local's address its frame's). Test: progs/czerosize.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my $n = ($t =~ s/^( +)call\n\1  tsize\n\1li\n\1  R_t1\n\1  a1\n\1call\n\1  li\n\1la\n\1  cc_zero\n\1  a0\n\1call\n\1  seq\n/$1call\n$1  tsize\n$1call\n$1  zerosz\n/mg);
die "zerosize: cc_zero after tsize found $n times, not 4\n" unless $n == 4;
{
    my ($from, $to) = find(\$t, 'cc/stmts');
    substr($t, $to, 0) = fn('zerosz', "
    # the zeroing of a0 bytes at t0: li t1 and cc_zero, none of 0 bytes
    enter1
    beqz Z9 a0
    li R_t1 a1
    call li
    la cc_zero a0
    call seq
Z9:
    leave1
", 6);
}
save();

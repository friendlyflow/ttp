# pplanscope.pl: a parameter named as a type does not hide it from the
# parameters' plan (found with SIMD step 1: gnulib's fdutimens (int fd,
# char const *file, struct timespec const timespec[2]), which csema writes
# timespec: timespec * pointer, the library's type once csema takes
# glibc's struct timespec for gnulib's; ttpc crashed in x64isva on the -1
# of a type it did not find, the old ttpc too). Each target's plan of a
# function's parameters (pplan, x64pplan, a64pplan, abipplan, rvpplan, and
# abiroomp's) reads each one's type with typerun in the function's scopes,
# where the parameter itself, named timespec, hid the type timespec. Now
# their typerun runs with tdefonly (paramscope.pl's rule, as argcheck,
# fields and argpush have it, and the classifiers since abiscope.pl): a
# local or a label is passed over and the type looked up past them.
# Test: progs/cpplanscope.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my $inc = asm(10, "
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    call typerun
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
");
for my $f (qw(pplan x64pplan a64pplan abipplan rvpplan abiroomp)) {
    my ($from, $to) = find(\$t, $f);
    my $b = substr($t, $from, $to - $from);
    my $n = ($b =~ s/^          call\n            typerun\n/$inc/mg);
    die "pplanscope: $f: typerun $n times, not 1\n" unless $n == 1;
    substr($t, $from, $to - $from) = $b;
}
save();

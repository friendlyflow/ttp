# abiscope.pl: a local does not hide a member's type from the ABI's
# classification of a struct or union passed or returned by value (fault
# 42: tests4's x86_64 sysvipc tst-sysvsem-linux, 2026-12-01: check_seminfo's
# local struct semid_ds seminfo, and semctl (idx, 0, cmd, (union semun) { .buf =
# &seminfo }): union semun's member __buf is seminfo * pointer). The
# classifiers walk a record's members and read each one's type with typerun
# in the scopes of the code at hand: x86_64's x64eb (the eightbytes of a
# struct of 16 bytes or less), riscv64's rvfl (the floating convention's
# scalars), arm's and aarch64's hfa (a homogeneous floating aggregate). A
# local named as a member's type hid the type there, and the record was
# classified by a type it does not have: on x86_64 a union semun went in
# memory, on the stack, where the callee's va_arg (gcc's or ttpc's) reads
# rcx, so semctl passed the kernel what rcx held (the last syscall's return
# address) as the buffer and SEM_STAT_ANY wrote its semid_ds over the code;
# a struct of two members of a typedef of double, the typedef's name a local,
# went in general registers or on the stack where the ABI and the callee
# have floating ones. fields, argcheck and argpush already read members and
# parameters with tdefonly (paramscope.pl); now each classifier's typerun
# runs with it too: a local or a label of the function at hand is passed
# over and the type is looked up past its scopes. Test: progs/cabiscope.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my $inc = "
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    call typerun
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
";
# (abi3.pl's hfa is hfa0 behind vecops.pl's gate; each typerun is in a loop's label)
for (['x64eb', 'LM'], ['rvfl', 'LX'], ['hfa0', 'L0']) {
    my ($fn, $l) = @$_;
    edit(\$t, $fn, asm(10, "
    call typerun
    bltz $l a0
") => asm(10, "$inc
    bltz $l a0
"));
}
save();

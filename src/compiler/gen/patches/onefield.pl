# onefield.pl: a local record declared with one item that is not a record
# (C's T t = { 7200 }: t: / T / 7200) stores the item into the first field
# converted to that field's type, as linit does for every item and as C
# initializes (fault 66, found with progs4's OpenSSL repro). decl's path for
# it (L15: member, aggchk, the field's address, store or copytype) stored
# the value as expr left it: an int into a double or float field kept the
# int's bits on every target, and on arm an int into a u64/i64/double field
# (a register pair) took its high word from whatever r1 held (the second
# parameter: progs4's ret->st = meth->get () gave 7200 + 2^32 * &m). Now
# the value goes through onecvt (a wide field: wassign; else the float
# conversion and pwassign, as linit's L4) before the field's address is
# taken. Test: progs/conefield (and cfnfield, the repro's shape).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'cc/decl', asm(12, "
    call member
    mv a1 s10
    ld VAR_off s9 t0
") => asm(12, "
    call member
    mv a1 s10
    addi -16 sp sp
    sd 0 a0 sp
    mv s10 a0
    call onecvt
    ld 0 sp a0
    addi 16 sp sp
    ld VAR_off s9 t0
"));
my ($cf, $ct) = find(\$t, 'cc/decl');
substr($t, $ct, 0) = fn('onecvt', "
    # the value (its type getty's) converted to type a0, as linit's items
    enter1
    mv a0 s4
    call fwide
    bnez C5 a0
    call getty
    call fltty
    bnez C3 a0
    mv s4 a0
    call fltty
    beqz C4 a0
C3:
    call getty
    mv s4 a1
    call fcvt
    mv s4 a0
    call setty
C4:
    mv s4 a0
    call pwassign
    leave1
C5:
    mv s4 a0
    call wassign
    leave1
", 6);
save();

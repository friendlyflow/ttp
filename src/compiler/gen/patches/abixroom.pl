# abixroom.pl: a call through an address keeps the room for its result in
# treserve's sum, counted by tscan in both passes (fault 65, found with
# tmpguard.pl, 2026-12-11). abiroomp takes a temporary for the result of a
# call through an address (x86_64: any result but an integer's; arm,
# aarch64, riscv64: a struct in memory). Its room was to come from a table
# (abi3.pl's abi_xtab: abixput kept the first pass's need by the function's
# node, abixget added it in the second), but abixput's compare was the
# wrong way round and kept nothing, so no such room was ever kept: the
# result went past the temporaries over the first local (progs/cfnres, a
# struct through a function pointer: 0 for 35 on 4 targets; bd79965's rule
# hid it there by keeping the struct local's 16 bytes; x86_64's __acos, a
# double through an ifunc's address). Kept by the table, the room exists
# only in the second pass and moves the labels ("label moved between the
# passes"). Now tscan counts it where it sees such a call, through tfnroom:
# a cast to an address of a function (csema's form of a call through an
# address), a name of a variable (local, parameter or global, kind 2) whose
# type is one, and a path of fields from a struct or an address of one to
# a field that is one (ops / fn / ...); troom is abiroomp's size of the
# room (abiresclass 2 or more: the result's size rounded up to 8) without
# taking it. The table (abixget, abixput, abi_xtab, abi_xn, abi_curfn,
# abi_curx) is gone. Test: progs/cfnres (4 targets).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# the table out
edit(\$t, 'cc/treserve',
    asm(8, "enter8\nla abi_curfn t0\nsd 0 a2 t0\nla abi_curx t0\nsd 0 zero t0") => asm(8, "enter8"),
    asm(10, "call abixget\nadd a0 s6 s6\nla ccs t0") => asm(10, "la ccs t0"));
edit(\$t, 'cc/abiroomp',
    asm(10, "andi -8 a0 a0\nla abi_curx t0\nld 0 t0 t1\nadd a0 t1 t1\nsd 0 t1 t0\nla ccs t0") => asm(10, "andi -8 a0 a0\nla ccs t0"),
    asm(10, "sd CC_tnext t1 t0\nmv t1 s5\nla abi_curx t0\nld 0 t0 a0\ncall abixput\nmv s5 a0\nleave2") => asm(10, "sd CC_tnext t1 t0\nmv t1 a0\nleave2"));
for my $f ('abixget', 'abixput') {
    my ($from, $to) = find(\$t, "cc/$f");
    substr($t, $from, $to - $from) = '';
}
once(\$t, "  abi_curfn:\n    dword\n      0\n  abi_curx:\n    dword\n      0\n  abi_xn:\n    dword\n      0\n", "", 'abi_curfn');
once(\$t, "  abi_xtab:\n    reserve\n      65536\n", "", 'abi_xtab');
die "abixroom: abix left\n" if $t =~ /abi_x|abi_cur|abix(get|put)/;

# troom: abiroomp's size, nothing taken
{
    my ($from, $to) = find(\$t, 'cc/abiroomp');
    my $r = substr($t, $from, $to - $from);
    $r =~ s/^      abiroomp:\n/      troom:\n/ or die "abixroom: troom\n";
    my $cut = asm(10, "andi -8 a0 a0");
    my $i = index($r, $cut); die "abixroom: troom's size\n" if $i < 0;
    my $j = index($r, "        L9:\n", $i); die "abixroom: troom's L9\n" if $j < 0;
    $r = substr($r, 0, $i + length $cut) . asm(10, "leave2") . substr($r, $j);
    substr($t, $to, 0) = $r;
}

# tfnroom: the room a node's call through an address needs
{
    my ($from, $to) = find(\$t, 'cc/tscan');
    substr($t, $from, 0) = fn('tfnroom', "
    # a0 a node tscan scans: the room abiroomp takes for the result of a
    # call through an address there (a cast to an address of a function, a
    # variable of that type, a path of fields to a field of it), else 0
    enter5
    mv a0 s4
    li 0 s6
    call kwof
    li KW_cast t0
    bne rel:FR1 t0 a0
    lbu NODE_children_len s4 t0
    beqz FR9 t0
    ld NODE_children s4 a0
    slli 3 t0 t0
    add t0 a0 a1
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    call typerun
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
    bltz FR9 a0
    mv a0 s5
    call isfnptr
    beqz FR9 a0
    mv s5 a0
    call troom
    mv a0 s6
    j FR9
FR1:
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    beqz FR9 a1
    add a1 a0 t0
    lbu -1 t0 t0
    li 58 t1
    beq rel:FR9 t1 t0
    la tscan_quiet t0
    li 1 t1
    sd 0 t1 t0
    mv s4 a2
    call cfind
    la tscan_quiet t0
    sd 0 zero t0
    beqz FR9 a0
    mv a0 s5
    call kind
    li 2 t0
    bne rel:FR9 t0 a0
    lbu NODE_children_len s5 t0
    beqz FR9 t0
    ld NODE_children s5 a0
    slli 3 t0 t0
    add t0 a0 a1
    call tlskip
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    call typerun
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
    bltz FR9 a0
    mv a0 s5
    li 0 s7
FR3:
    mv s5 a0
    call isfnptr
    beqz FR4 a0
    mv s5 a0
    call troom
    mv a0 s6
    j FR9
FR4:
    mv s5 a0
    call isaddr
    beqz FR5 a0
    mv s5 a0
    call tbase
    mv a0 s5
FR5:
    mv s5 a0
    call isstruct
    beqz FR9 a0
    lbu NODE_children_len s4 t0
    bgeu rel:FR9 t0 s7
    ld NODE_children s4 t1
    slli 3 s7 t2
    add t2 t1 t1
    ld 0 t1 t1
    lbu NODE_children_len t1 t2
    bnez FR9 t2
    ld NODE_content t1 a1
    lbu NODE_content_len t1 a2
    beqz FR9 a2
    ld TY_base s5 a0
    call fields
    beqz FR9 a2
    mv a1 s5
    addi 1 s7 s7
    j FR3
FR9:
    mv s6 a0
    leave5
", 6);
}
edit(\$t, 'cc/tscan', asm(8, "enter5\nmv a0 s4\nmv s4 a0\ncall wcount\nmv a0 s5") =>
    asm(8, "enter5\nmv a0 s4\nmv s4 a0\ncall wcount\nmv a0 s5\nmv s4 a0\ncall tfnroom\nadd a0 s5 s5"));
save();

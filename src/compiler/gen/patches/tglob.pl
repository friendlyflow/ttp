# tglob.pl: P-A of the temporary-estimate study (the coordinator, 2026-12-12):
# a mention of a global variable keeps temporary room only where its
# operations can take temporaries no other estimate counts. tscanglob.pl
# gave every mention of a global (kind 2) of up to 32 bytes and of a type
# in memory its whole size, for a long double or complex global named in a
# function that names no wide type (wgate counts none there: ccomplex). But
# a global is read where it lies, and in a wide function (lookcache 160)
# wcount already counts its wide temporaries: over whole glibc these
# mentions were most of the room reserved and never taken (float128 math's
# constants: __ieee754_powf128 reserved 6080, took 96; small struct
# globals). Now a global keeps the room only when its type has a value in
# a temporary (fwidev) and the function is not wide. A local keeps
# tscanlocal.pl's rule (a local: a node under the function, wwin).
# tmpguard.pl and wtemp still stop loudly where temporaries outgrow the room.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'cc/tscan', asm(10, "
    call kind
    li 2 t0
    bne rel:LG t0 a0
") => asm(10, "
    call kind
    li 2 t0
    bne rel:LG t0 a0
    la cc_curfn t0
    ld 0 t0 a0
    mv s6 a1
    call wwin
    bnez TG1 a0
    la lookcache t0
    ld 160 t0 t0
    bnez L2 t0
    mv s6 a0
    lbu NODE_children_len a0 t0
    beqz L2 t0
    ld NODE_children a0 t1
    slli 3 t0 t0
    add t0 t1 a1
    mv t1 a0
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    call typerun
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
    bltz L2 a0
    call fwidev
    beqz L2 a0
TG1:
"));
save();

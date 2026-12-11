# tmpguard.pl: a function whose temporaries outgrow the room treserve kept
# for them stops the compile, naming it (asked by the coordinator after
# tscanself.pl, 2026-12-11). treserve sums what a function's temporaries
# need (tscan: struct results, compound literals, values whose address is
# taken, the ABI's room) and keeps that much below the frame's base
# (lookcache's 168, the end); call, complit, chain, addr and abiroomp then
# take their temporaries from CC_tnext with no check, so an estimate short
# of the use (plural_eval_recurse's recursive calls, tscanself.pl) put
# results over the first locals, silently. Only wtemp checked. Now frame
# checks CC_tnext against the end after the body (fnbody, a compile-time
# expression's, a pair's, an ifunc's) and stops: "the temporaries of a
# function outgrew the room treserve kept for them". Only in the last pass
# (2): the ABI's room (abiroomp, abixget) is what the first pass recorded,
# so the first pass keeps none (x86_64's __acos, a call through a cast
# ifunc's address, took 8 bytes past it there). Proof: the
# pre-tscanself.pl rule on progs/cselfret stops; glibc's reach programs
# compile on 4 targets.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
my $msg = 'ttpc: the temporaries of a function outgrew the room treserve kept for them:\x20';
(my $bytes = $msg) =~ s/\\x20/ /;
my $len = length $bytes;
edit(\$t, 'cc/frame', asm(8, "
    call gocheck
") => asm(8, "
    call gocheck
    mv s4 a0
    call tmpcheck
"));
{
    my ($from, $to) = find(\$t, 'cc/gocheck');
    substr($t, $from, 0) = fn('tmpcheck', "
    # after a function's body (a0 its node), in the last pass: CC_tnext
    # past treserve's end (lookcache's 168) stops the compile, naming it
    la pass t0
    ld 0 t0 t0
    li 2 t1
    bne rel:TC8 t1 t0
    la ccs t0
    ld CC_tnext t0 t1
    la lookcache t2
    ld 168 t2 t3
    bltu rel:TC9 t1 t3
TC8:
    ret
TC9:
    ld NODE_content a0 a3
    lbu NODE_content_len a0 a4
    add a4 a3 t0
    lbu -1 t0 t0
    addi -58 t0 t0
    seqz t0 t0
    sub t0 a4 a4
    la msg_tmproom a1
    li $len a2
    j die_name
", 6);
}
once(\$t, "      msg_wide:\n", "      msg_tmproom:\n        ascii\n          $msg\n      msg_wide:\n", 'msg_wide');
save();

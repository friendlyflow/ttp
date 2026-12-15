# selfrec.pl: a struct that holds itself by value (at any depth: a field of
# its own type, or of a struct or array that holds it) stops, named, where
# wrec (wfield.pl's walk of a type's fields for a value kept in a
# temporary) recursed until ttpc's stack overflowed (a segfault; csema once
# wrote such a struct for an enum tag). wrec is the old walk (wrec0) inside
# a count of its depth: a struct past 256 levels is taken as one that
# holds itself, named. And its layout (tlay) marks it, so that tsize of a
# struct whose layout is under way stops, named, where its size was taken
# as 0 (sizeof gave 16 for a struct of a long and itself). Tests
# cselffail1 cselffail2 (4 targets).
#
# Run on ttpc.ff, then with T=ttpc.defs.ff (its message's length).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

if ($t =~ /^ttpc:\n/m) {
    once(\$t, "  msg_cc_len:\n    size\n      msg_cc\n",
        "  msg_cc_len:\n    size\n      msg_cc\n  msg_selfrec_len:\n    size\n      msg_selfrec\n", 'msg_cc_len');
    save();
    exit;
}

{
    my ($s, $e) = find(\$t, 'wrec');
    my $b = substr($t, $s, $e - $s);
    $b =~ s/^      wrec:\n/      wrec0:\n/ or die "selfrec: no wrec\n";
    substr($t, $s, $e - $s) = fn('wrec', "
    enter1
    la wr_depth t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    li 256 t2
    blt rel:W1 t2 t1
    lui TY_REC t0
    bltu rel:W1 t0 a0
    ld TY_kind a0 t1
    li TY_STRUCT t0
    beq rel:WX t0 t1
W1:
    call wrec0
    la wr_depth t0
    ld 0 t0 t1
    addi -1 t1 t1
    sd 0 t1 t0
    leave1
WX:
    ld TY_base a0 a0
    la msg_selfrec a1
    li msg_selfrec_len a2
    j diename
", 6) . $b;
}
# tlay marks the struct it lays out with TY_size -1 until its fields are
# laid out; tsize of a struct so marked (a field that holds it, sizeof, a
# global of it) stops, named, where it took its size as 0 so far
edit(\$t, 'tlay', "        sd\n          TY_align\n          t0\n          s4\n" => asm(8, "sd TY_align t0 s4\nli -1 t0\nsd TY_size t0 s4\n"));
edit(\$t, 'tsize', "        ld\n          TY_size\n          a0\n          a0\n        ret\n        LZ:\n" => asm(8, "
    ld TY_size a0 t0
    bltz TQ t0
    mv t0 a0
    ret
TQ:
    ld TY_base a0 a0
    la msg_selfrec a1
    li msg_selfrec_len a2
    j diename
") . "        LZ:\n");
once(\$t, "  wt_big:\n    reserve\n      8\n", "  wt_big:\n    reserve\n      8\n  wr_depth:\n    reserve\n      8\n", 'wt_big');
my ($mf, $mt) = find(\$t, 'msg_untyped');
substr($t, $mt, 0) = "      msg_selfrec:\n        ascii\n          ttpc: a struct that holds itself (a field of its own type, at any depth), which has no size:\\x20\n";
save();

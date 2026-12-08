# wgatestmt.pl: in a wide function (wgate), only a statement that can have
# a wide value takes room in the wide pool (found measuring the minimal
# stack nptl tests: start_thread's name_stack_maps reaches __printf_buffer,
# whose frame was 5264 bytes against gcc's 1280, 2136 of them ever
# touched). wtstmt.pl's wlist gives every node and operator of an
# expression run 16 or 32 bytes when the function names a wide type
# anywhere; most of a wide function's statements have no wide value (an
# int's loop, a pointer's test), and their room was never used.
#
# At the start of a wide function (fnbody, after wgate) wwcol lists its
# wide names: each declaration in it, a parameter or a local at any depth,
# whose type is wide or has a wide field or element, through addresses too
# (typerun, wrec). In a function that returns a wide value a return's runs
# keep their room (wt_fret, wt_force: a return of an int converts); one with
# more than 512 such names keeps every run's (wt_all).
# wlist's expression run (LE2) keeps its room only when an item of it is a
# witness (wwgate, wwit): wgate finds one (a wide literal or type word, a
# name of the program's with a wide type), or wwn: a wide name of the list
# (x or x:), a type name with a wide type (typerun), a name the program or a
# library defines (cfind, quiet, as tscan) whose type is wide or has a wide
# field (wrec), a function's struct result or a wide parameter of it, at any
# depth of the run. Otherwise the run takes no room.
# A statement that needs room and got none still stops with msg_wide (wtemp,
# as before): it never miscompiles. Tests: progs/cwidegate (4 targets, -O),
# cwidestmt.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# ---- fnbody: the wide names after wgate
my $w = "          call\n            wgate\n          la\n            lookcache\n            t0\n          sd\n            160\n            a0\n            t0\n";
edit(\$t, 'fnbody', $w, $w . asm(10, "
    mv s4 a0
    call wwcol
"));

# ---- wlist: an expression run without a witness takes no room
edit(\$t, 'cc/wlist', "        LE2:\n          li\n            1\n            s9\n",
    "        LE2:\n" . asm(10, "
    mv s10 a0
    mv s4 a1
    mv s11 a2
    call wwgate
    mv a0 s11
") . "          li\n            1\n            s9\n");

# ---- wscan: a return's lists through wwrl (wt_force in a function with a wide value)
edit(\$t, 'cc/wscan', "        W2:\n          li\n            KW_return\n            t0\n          bne\n            rel\n              W4\n            t0\n            s7\n          li\n            0\n            a3\n          j\n            W1\n",
    "        W2:\n          li\n            KW_return\n            t0\n          bne\n            rel\n              W4\n            t0\n            s7\n          li\n            0\n            a3\n" . asm(10, "
    mv s8 a0
    mv s9 a1
    call wwrl
    add s6 a1 a1
    add s6 a0 a0
    leave8
"));

my $tr = sub { my ($from, $to) = @_; "
    ld NODE_children $from a0
    lbu NODE_children_len $from t0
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
" };

{
    my ($from, $to) = find(\$t, 'cc/wlist');
    substr($t, $to, 0) = fn('wwcol', "
    # fnbody's, a0 the function: in a wide one (lookcache 160) the list of
    # its wide names (wt_wn, wt_nn); wt_fret where it returns a wide value
    enter2
    mv a0 s4
    la wt_nn t0
    sd 0 zero t0
    la wt_all t0
    sd 0 zero t0
    la wt_fret t0
    sd 0 zero t0
    la wt_force t0
    sd 0 zero t0
    la lookcache t0
    ld 160 t0 t0
    beqz WC9 t0
    lbu NODE_children_len s4 t0
    beqz WC1 t0
" . $tr->('s4') . "
    bltz WC1 a0
    call fwidev
    beqz WC1 a0
    li 1 t1
    la wt_fret t0
    sd 0 t1 t0
WC1:
    mv s4 a0
    call wwc
WC9:
    leave2
", 6) . fn('wwc', "
    # wwcol's walk: a0 a node; a declaration (x: and a type run) whose type
    # is wide or has a wide field (wrec) goes on the list
    enter3
    mv a0 s4
    lbu NODE_children_len s4 s5
    beqz WW9 s5
    lbu NODE_content_len s4 t1
    li 2 t2
    bltu rel:WW5 t2 t1
    ld NODE_content s4 t0
    add t1 t0 t0
    lbu -1 t0 t0
    li 58 t2
    bne rel:WW5 t2 t0
" . $tr->('s4') . "
    bltz WW5 a0
    li 1 a1
    call wrec
    beqz WW5 a0
    la wt_nn t0
    ld 0 t0 t1
    li 512 t2
    bgeu rel:WW4 t2 t1
    la wt_wn t3
    slli 3 t1 t4
    add t4 t3 t3
    sd 0 s4 t3
    addi 1 t1 t1
    sd 0 t1 t0
    j WW5
WW4:
    li 1 t1
    la wt_all t0
    sd 0 t1 t0
WW5:
    ld NODE_children s4 s6
WW6:
    beqz WW9 s5
    ld 0 s6 a0
    call wwc
    addi 8 s6 s6
    addi -1 s5 s5
    j WW6
WW9:
    leave3
", 6) . fn('wwgate', "
    # wlist's run a0 .. a1 (item pointers), a2 its room: a2 where a run
    # item is a witness of a wide value (wwn) or wt_all, or in a return of a
    # function with a wide value (wt_force), else 0
    enter3
    mv a0 s4
    mv a1 s5
    mv a2 s6
    la wt_all t0
    ld 0 t0 t0
    bnez WG8 t0
    la wt_force t0
    ld 0 t0 t0
    bnez WG8 t0
WG1:
    bgeu rel:WG9 s5 s4
    ld 0 s4 a0
    call wgate
    bnez WG8 a0
    mv s4 a0
    call wwn
    bnez WG8 a0
    addi 8 s4 s4
    j WG1
WG8:
    mv s6 a0
    leave3
WG9:
    li 0 a0
    leave3
", 6) . fn('wwn', "
    # a0 the pointer to a node: 1 where it or a node under it is a witness:
    # a wide name of the list, a type name of a wide type, a name defined
    # (cfind) with a wide type or field, a function's struct result or wide
    # parameter
    enter5
    mv a0 s4
    ld 0 s4 s5
    mv s5 a0
    call wwnm
    bnez WN8 a0
    mv s4 a0
    addi 8 s4 a1
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    call typerun
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
    bltz WN2 a0
    call fwidev
    bnez WN8 a0
    j WN9
WN2:
    ld NODE_content s5 a0
    lbu NODE_content_len s5 a1
    beqz WN5 a1
    add a1 a0 t0
    lbu -1 t0 t0
    li 58 t1
    beq rel:WN5 t1 t0
    la tscan_quiet t0
    li 1 t1
    sd 0 t1 t0
    mv s5 a2
    call cfind
    la tscan_quiet t0
    sd 0 zero t0
    beqz WN5 a0
    mv a0 s6
    call isdef
    bnez WN5 a0
    lbu NODE_children_len s6 t0
    beqz WN5 t0
" . $tr->('s6') . "
    bltz WN5 a0
    mv a0 s7
    li 1 a1
    call wrec
    bnez WN8 a0
    mv s7 a0
    call isstruct
    bnez WN8 a0
    mv s6 a0
    call wwpar
    bnez WN8 a0
WN5:
    lbu NODE_children_len s5 s6
    ld NODE_children s5 s7
WN6:
    beqz WN9 s6
    mv s7 a0
    call wwn
    bnez WN8 a0
    addi 8 s7 s7
    addi -1 s6 s6
    j WN6
WN8:
    li 1 a0
    leave5
WN9:
    li 0 a0
    leave5
", 6) . fn('wwpar', "
    # a0 a definition: 1 where a child of it is a declaration (x: and a
    # type run, a parameter) of a wide type
    enter3
    lbu NODE_children_len a0 s5
    ld NODE_children a0 s4
WP1:
    beqz WP9 s5
    ld 0 s4 s6
    lbu NODE_children_len s6 t0
    beqz WP5 t0
    lbu NODE_content_len s6 t1
    li 2 t2
    bltu rel:WP5 t2 t1
    ld NODE_content s6 t0
    add t1 t0 t0
    lbu -1 t0 t0
    li 58 t2
    bne rel:WP5 t2 t0
" . $tr->('s6') . "
    bltz WP5 a0
    call fwidev
    bnez WP8 a0
WP5:
    addi 8 s4 s4
    addi -1 s5 s5
    j WP1
WP8:
    li 1 a0
    leave3
WP9:
    li 0 a0
    leave3
", 6) . fn('wwnm', "
    # a0 a node: 1 where its name is one of the list's (x for x:, or x:)
    enter5
    mv a0 s4
    la wt_nn t0
    ld 0 t0 s5
    la wt_wn s6
WM1:
    beqz WM9 s5
    ld 0 s6 s7
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    ld NODE_content s7 a2
    lbu NODE_content_len s7 a3
    call streq
    bnez WM8 a0
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    ld NODE_content s7 a2
    lbu NODE_content_len s7 a3
    addi -1 a3 a3
    call streq
    bnez WM8 a0
    addi 8 s6 s6
    addi -1 s5 s5
    j WM1
WM8:
    li 1 a0
    leave5
WM9:
    li 0 a0
    leave5
", 6) . fn('wwrl', "
    # wscan's return: wlist (a0 .. a3) with wt_force where the function
    # returns a wide value; wt_force as it was after
    enter2
    la wt_force t0
    ld 0 t0 s4
    la wt_fret t1
    ld 0 t1 t1
    beqz WR1 t1
    li 1 t1
    sd 0 t1 t0
WR1:
    call wlist
    la wt_force t0
    sd 0 s4 t0
    leave2
", 6);
}

# ---- the state (bss, layer 3)
once(\$t, "  opt_on:\n", join('', map { "  $_:\n    reserve\n      8\n" } qw(wt_all wt_nn wt_fret wt_force)) . "  wt_wn:\n    reserve\n      4096\n  opt_on:\n", 'opt_on');
save();

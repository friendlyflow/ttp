# initarray.pl: F-13, a global of section .preinit_array, .init_array or
# .fini_array (the user's choice "b", 2026-12-15: a C section name is
# written as in C, one leaf, dots too) runs as gcc's static startup and
# exit run it: ttpc lays it out (its items, as ld concatenates the input
# sections) between the bounds the start code walks, __preinit_array_start
# and its end, __init_array_start and its end, __fini_array_start and its
# end: after the constructors and destructors of a priority, among those
# of none in the order of the definitions (ld sorts .init_array.* before
# the plain .init_array; elf's tst-array1: preinit array 0 1 2, init (of
# priority 1000), init array 0 1 2, then at exit fini array 2 1 0, fini).
# ctone notes such a global (ctsec) as one of no priority, kind 4 + its
# bounds (0 init, 1 fini, 2 preinit), and takes no word off it; secdefer
# puts it off without a section of its own; ctplace, in a run of data
# (segto: ld puts the arrays in RW), places it by cc while sec_placing (no
# padding after it, its texts after the bounds' end, as secplace does),
# then has the library's loop go on for what it reaches, and in the second
# pass waits for the place in the library's list where the first placed it
# (ct_at, ctbnd), as secpass.pl has a section wait. The preinit bounds are
# two more of ttpc's (ctword 4 and 5). Another name with a dot is a
# section in section.pl's way. Run on ttpc.ff after ctor.pl, ctlayer.pl,
# weakref.pl, secpass.pl, alignsec.pl and segments.pl. Test: cinitarray.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}

# the preinit bounds' names (87: 21 and 19 bytes) and the sections' (127: 11, 11, 14)
once(\$t, "      __init_array_start__init_array_end__fini_array_start__fini_array_endarrayvoid* pointer0\n",
    "      __init_array_start__init_array_end__fini_array_start__fini_array_endarrayvoid* pointer0__preinit_array_start__preinit_array_end.init_array.fini_array.preinit_array\n", 'ct_words');
# six bounds, not four
for (['ct_built', 32, 48], ['ct_bptr', 32, 48], ['ct_bnodes', 256, 384], ['ct_bkids', 32, 48], ['ct_anodes', 256, 384], ['ct_akids', 320, 480]) {
    my ($n, $o, $w) = @$_;
    once(\$t, "  $n:\n    reserve\n      $o\n", "  $n:\n    reserve\n      $w\n", $n);
}
# (ct_at in the memory layer: the variables' layer is full)
once(\$t, "\n3:\n  ty_slot:\n", "\n3:\n  ct_at:\n    reserve\n      8\n  ty_slot:\n", 'ct_at');

# compile_page: once per program, no place yet
edit(\$t, 'compile_page', "    la\n      ct_scanned\n      t0\n    sd\n      0\n      zero\n      t0\n",
    "    la\n      ct_scanned\n      t0\n    sd\n      0\n      zero\n      t0\n    la\n      ct_at\n      t0\n    sd\n      0\n      zero\n      t0\n");

# cfind: the preinit bounds' names are 21 and 19 bytes
edit(\$t, 'cc/cfind', asm(8, "
    li 18 t0
    bne rel:CQ9 t0 a1
"), asm(8, "
    li 18 t0
    beq rel:CQ1 t0 a1
    li 21 t0
    beq rel:CQ1 t0 a1
    li 19 t0
    bne rel:CQ9 t0 a1
"));

# ctword: 4 and 5 the preinit bounds
edit(\$t, 'cc/ctword', asm(8, "
    andi 1 a0 t0
    srli 1 a0 t1
"), asm(8, "
    li 4 t0
    bgeu rel:CW2 t0 a0
    andi 1 a0 t0
    srli 1 a0 t1
"), asm(8, "
CW1:
    mv t2 a0
    ret
"), asm(8, "
CW1:
    mv t2 a0
    ret
CW2:
    andi 1 a0 t0
    la ct_words t2
    addi 87 t2 t2
    li 21 a1
    beqz CW1 t0
    addi 21 t2 t2
    li 19 a1
    j CW1
"));
edit(\$t, 'cc/ctword', "          the name of bound a0 (0 __init_array_start, 1 its end, 2 __fini_array_start, 3 its end): a0 a1\n",
    "          the name of bound a0 (0 __init_array_start, 1 its end, 2 __fini_array_start, 3 its end, 4 __preinit_array_start, 5 its end): a0 a1\n");
edit(\$t, 'cc/ctname', "          which bound the name a0 a1 is (0 to 3), else -1\n", "          which bound the name a0 a1 is (0 to 5), else -1\n",
    asm(8, "
C1:
    li 4 t0
"), asm(8, "
C1:
    li 6 t0
"));

# ctscan: six bounds
edit(\$t, 'cc/ctscan', asm(8, "
    la ct_built t0
    sd 0 zero t0
    sd 8 zero t0
    sd 16 zero t0
    sd 24 zero t0
    la ct_bptr t0
    sd 0 zero t0
    sd 8 zero t0
    sd 16 zero t0
    sd 24 zero t0
"), asm(8, "
    la ct_built t0
    sd 0 zero t0
    sd 8 zero t0
    sd 16 zero t0
    sd 24 zero t0
    sd 32 zero t0
    sd 40 zero t0
    la ct_bptr t0
    sd 0 zero t0
    sd 8 zero t0
    sd 16 zero t0
    sd 24 zero t0
    sd 32 zero t0
    sd 40 zero t0
"), asm(8, "
S10:
    li 4 t0
"), asm(8, "
S10:
    li 6 t0
"));

# libadd: no bound from the list
edit(\$t, 'cc/libadd', asm(8, "
    la ct_bptr t0
    li 4 t1
"), asm(8, "
    la ct_bptr t0
    li 6 t1
"));

# ctone: a global of the three sections, kind 4 + its bounds, none taken off
edit(\$t, 'cc/ctone', asm(8, "
    li KW_destructor t0
    li 1 s6
    bne rel:O9 t0 a0
"), asm(8, "
    li KW_destructor t0
    li 1 s6
    beq rel:O2 t0 a0
    mv s4 a0
    call ctsec
    bltz O9 a0
    addi 4 a0 s6
"), asm(10, "
    li32 65536 t3
    sd 8 t3 t2
"), asm(10, "
    li32 65536 t3
    sd 8 t3 t2
    andi 4 s6 t0
    bnez O9 t0
"));

# secdefer: such a global is ctplace's
edit(\$t, 'cc/secdefer', asm(8, "
    ld NODE_content t1 a0
    lbu NODE_content_len t1 a1
    call secentry
"), asm(8, "
    addi -16 sp sp
    sd 0 t1 sp
    ld NODE_content t1 a0
    lbu NODE_content_len t1 a1
    call ctsecname
    ld 0 sp t1
    addi 16 sp sp
    bltz DS a0
    li 1 a0
    leave1
DS:
    ld NODE_content t1 a0
    lbu NODE_content_len t1 a1
    call secentry
"));

# ctplace: a0 the place in the library's list; three pairs of bounds; the
# globals placed; 1 if it placed one (the loop goes on), else 0
edit(\$t, 'cc/ctplace',
    "          once a pass, where there is a constructor, a destructor or a bound: the bounds as labels, the addresses as words between them, lower priority first\n",
    "          once a pass, where there is a constructor, a destructor or a bound: the bounds as labels, the addresses as words between them, lower priority first\n          (a global of .init_array, .fini_array or .preinit_array its bytes, its texts after the bounds' end); a0 the place in the library's list, the second pass waits for the first's; 1 if it placed a global\n",
    asm(8, "
    enter8
    la ct_placed t0
"), asm(8, "
    enter8
    mv a0 s11
    li 0 s9
    la ct_placed t0
"), asm(8, "
    la ct_placed t0
    li 1 t1
    sd 0 t1 t0
"), asm(8, "
    la ct_at t0
    ld 0 t0 t1
    beqz PA1 t1
    addi -1 t1 t1
    bltu rel:P9 t1 s11
    j PA2
PA1:
    addi 1 s11 t1
    sd 0 t1 t0
PA2:
    la ct_placed t0
    li 1 t1
    sd 0 t1 t0
    li 2 a0
    call segto
"), asm(8, "
P1:
    li 2 t0
    bgeu rel:P9 t0 s4
    slli 1 s4 a0
    call ctbound
    la ctnone a1
    call place
"), asm(8, "
P1:
    li 3 t0
    bgeu rel:P9 t0 s4
    slli 1 s4 a0
    call ctbound
    la ctnone a1
    call place
    la sec_texts t0
    sd 0 zero t0
    slli 1 s4 a0
    addi 1 a0 a0
    call ctbound
    call label_addr
    la sec_tbase t0
    sd 0 a0 t0
"), asm(8, "
P3:
    beqz P4 t1
    ld 16 t2 t3
"), asm(8, "
P3:
    beqz P4 t1
    ld 16 t2 t3
    andi 3 t3 t3
"), asm(8, "
P5:
    beqz P7 s7
    ld 16 s8 t0
    bne rel:P6 t0 s4
    ld 8 s8 t0
    bne rel:P6 t0 s6
"), asm(8, "
P5:
    beqz P7 s7
    ld 16 s8 t0
    andi 3 t0 t1
    bne rel:P6 t1 s4
    ld 8 s8 t1
    bne rel:P6 t1 s6
    andi 4 t0 t0
    bnez PG t0
"), "          call\n            emit_raw\n        P6:\n", "          call\n            emit_raw\n" . asm(8, "
    j P6
PG:
    la sec_placing t0
    li 1 t1
    sd 0 t1 t0
    ld 0 s8 a0
    call cc
    la sec_placing t0
    sd 0 zero t0
    li 1 s9
") . "        P6:\n", asm(8, "
P8:
    slli 1 s4 a0
    addi 1 a0 a0
    call ctbound
    la ctnone a1
    call place
"), asm(8, "
P8:
    slli 1 s4 a0
    addi 1 a0 a0
    call ctbound
    la ctnone a1
    call place
    li 0 s5
PT1:
    la sec_texts t0
    ld 0 t0 t1
    bgeu rel:PT2 t1 s5
    slli 3 s5 t2
    add t2 t0 t2
    ld 8 t2 t2
    ld NODE_content t2 a0
    lbu NODE_content_len t2 a1
    call emit_raw
    la zero_byte a0
    li 1 a1
    call emit_raw
    addi 1 s5 s5
    j PT1
PT2:
    beqz PT3 s5
    la cur_pc t0
    ld 0 t0 t0
    neg t0 a0
    andi 7 a0 a0
    call pad
PT3:
"), asm(8, "
P9:
    leave8
"), asm(8, "
P9:
    mv s9 a0
    leave8
"));

# cc_library: ctplace has the place; the loop goes on after a global; it
# stops where the first pass placed the arrays
edit(\$t, 'cc/cc_library', asm(8, "
L9:
    call ctplace
    mv s4 a0
    call secplace
"), asm(8, "
L9:
    mv s4 a0
    call ctplace
    bnez L5 a0
    mv s4 a0
    call secplace
"), asm(8, "
L51:
    mv t0 a0
    call secbound
"), asm(8, "
L51:
    mv t0 a0
    call secbound
    call ctbnd
"));

my $fns = cfn('ctsecname', "which of .init_array, .fini_array, .preinit_array the name a0 a1 is (its bounds 0, 1, 2), else -1", "
    enter3
    mv a0 s4
    mv a1 s5
    li 0 s6
N1:
    li 3 t0
    bgeu rel:N8 t0 s6
    la ct_words a2
    addi 127 a2 a2
    li 11 a3
    beqz N2 s6
    addi 11 a2 a2
    li 1 t0
    beq rel:N2 t0 s6
    addi 11 a2 a2
    li 14 a3
N2:
    mv s4 a0
    mv s5 a1
    call streq
    bnez N9 a0
    addi 1 s6 s6
    j N1
N8:
    li -1 a0
    leave3
N9:
    mv s6 a0
    leave3
", 6)
. cfn('ctsec', "the bounds of the definition a0 (ctsecname) if it is a global of section .init_array, .fini_array or .preinit_array (past its align), else -1", "
    enter1
    mv a0 s4
    call secpos
    li 3 t1
    bltu rel:X8 t1 a1
    addi -16 sp sp
    sd 0 a0 sp
    ld 0 a0 a0
    call kwof
    ld 0 sp t0
    addi 16 sp sp
    li KW_section t1
    bne rel:X8 t1 a0
    ld 8 t0 t1
    ld NODE_content t1 a0
    lbu NODE_content_len t1 a1
    call ctsecname
    leave1
X8:
    li -1 a0
    leave1
", 6)
. cfn('ctbnd', "a0, or less: in the second pass, until ctplace places, the place in the library's list where the first placed (ct_at)", "
    la ct_placed t0
    ld 0 t0 t0
    bnez CB9 t0
    la ct_at t0
    ld 0 t0 t0
    beqz CB9 t0
    addi -1 t0 t0
    bgeu rel:CB9 a0 t0
    mv t0 a0
CB9:
    ret
", 6);
my ($pf, $pt) = find(\$t, 'cc/irelplace');
substr($t, $pt, 0) = $fns;
save();

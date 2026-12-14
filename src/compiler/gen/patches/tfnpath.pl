# tfnpath.pl: F-1 and F-3 (2026-12-14), a call through a function pointer
# that a path from a value that is not a variable reaches: C's (*o).fn (3),
# ((ops *) q)->fn (4), getops ()->fn (5), written : / o / * pointer / . /
# fn / 3, : / (cast / ops / * pointer) / q / . / fn / 4 and getops / . /
# fn / 5 (language.ff.txt: a . leaf among a node's children cuts the value
# before it from the path after it), and a function pointer that such a
# value is, called where it stands: OpenSSL ssl_sess.c's
# (&s->ssl)->method->get_timeout (), csema's : / (: / (s / ssl) / &
# address / . / method / get) / . (index calls a function pointer right
# after a cut, items or none).
# (1) tfnroom kept no room for such a call's result (abixroom.pl's FR1
# takes a variable's name only), so where abiroomp takes one (x86_64: any
# result but an integer's; the others: a struct in memory) the temporaries
# outgrew treserve's room and tmpguard stopped the compile (loudly; none in
# glibc; where other room was left over the call fitted in it: CC_tnext
# only grows in a function, so tmpguard's check after the body sees every
# shortfall). Now tfncut types the value before the . (tfnpre): a variable
# (kind 2: tfndef) or a variable's path of fields (tfnwalk), a cast with its
# operand, a : of such a value (tfnval: its own cut and path, a function
# pointer there called: its result, tfnret), then * pointer's and an &
# address of a struct (a path goes on from either); a function's name
# alone, its result. tfnroom keeps troom's room where that value is a
# function pointer (called) and else follows the path after the . as for a
# variable (FR3). A cast to a function pointer keeps its own room (tfnroom's
# cast) and a name of one tfnlook's. A value of another form keeps no room,
# and tmpguard stays the backstop.
# (2) a local's one item, or a field's item in a local, that is a : with
# such a cut was taken for the inner braces of the first field ("a struct
# of another type is no copy": struct pr a = (*o).fn (3); csema writes a:
# / pr / : / o / ...). A : whose children cut a path is an expression,
# never braces: clself and linit compile it and copy it.
# Tests progs/cfnpath, progs/cfnget (4 targets).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my $tdef = "
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    call typerun
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3";

# (1) tfndef, tfnret, tfnwalk, tfnpre, tfnval, tfncut before tfnroom
{
    my ($from, $to) = find(\$t, 'cc/tfnroom');
    substr($t, $from, 0) = fn('tfndef', "
    # a0 a name's node, a1 a kind (1 a function, 2 a variable): the type its
    # definition gives (a function's result) if it has that kind, else -1
    enter2
    mv a1 s5
    mv a0 s4
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    beqz TD9 a1
    la tscan_quiet t0
    li 1 t1
    sd 0 t1 t0
    mv s4 a2
    call cfind
    la tscan_quiet t0
    sd 0 zero t0
    beqz TD9 a0
    mv a0 s4
    call kind
    bne rel:TD9 s5 a0
    lbu NODE_children_len s4 t0
    beqz TD9 t0
    ld NODE_children s4 a0
    slli 3 t0 t0
    add t0 a0 a1
    li 2 t0
    bne rel:TD1 t0 s5
    call tlskip
TD1:
$tdef
    leave2
TD9:
    li -1 a0
    leave2
", 6) . fn('tfnret', "
    # a0 a function pointer's type: its function's result type, else -1
    enter1
    call tbase
    ld TY_base a0 s4
    lbu NODE_children_len s4 t1
    beqz TR9 t1
    ld NODE_children s4 a0
    slli 3 t1 t1
    add t1 a0 a1
    addi -16 sp sp
    sd 0 a0 sp
    sd 8 a1 sp
    ld 0 a0 a0
    call kwof
    mv a0 t2
    ld 0 sp a0
    ld 8 sp a1
    addi 16 sp sp
    li KW_function t0
    bne rel:TR1 t0 t2
    addi 8 a0 a0
TR1:
$tdef
    leave1
TR9:
    li -1 a0
    leave1
", 6) . fn('tfnwalk', "
    # a0 a type, a1 the address of a path's first item, a2 its count: the
    # type the path of fields gives (through an address too); a function
    # pointer with items after it is called (its result: the items are
    # its arguments); -1 for another item
    enter5
    mv a0 s4
    mv a1 s5
    mv a2 s6
TW1:
    beqz TW8 s6
    mv s4 a0
    call isfnptr
    bnez TW5 a0
    mv s4 a0
    call isaddr
    beqz TW2 a0
    mv s4 a0
    call tbase
    mv a0 s4
TW2:
    mv s4 a0
    call isstruct
    beqz TW9 a0
    ld 0 s5 t1
    lbu NODE_children_len t1 t2
    bnez TW9 t2
    ld NODE_content t1 a1
    lbu NODE_content_len t1 a2
    beqz TW9 a2
    ld TY_base s4 a0
    call fields
    beqz TW9 a2
    mv a1 s4
    addi 8 s5 s5
    addi -1 s6 s6
    j TW1
TW5:
    mv s4 a0
    call tfnret
    leave5
TW8:
    mv s4 a0
    leave5
TW9:
    li -1 a0
    leave5
", 6) . fn('tfnpre', "
    # a0 a node, a1 a count: the type of the value its first a1 children
    # are (a variable or its path of fields, a cast and its operand, a : of
    # such a value; then * pointer's, & address of a struct), else -1
    enter5
    mv a0 s4
    mv a1 s5
    beqz TP9 s5
    ld NODE_children s4 t0
    ld 0 t0 s6
    mv s6 a0
    call kwof
    li KW_cast t0
    bne rel:TPV t0 a0
    li 2 t0
    bltu rel:TP9 t0 s5
    lbu NODE_children_len s6 t0
    beqz TP9 t0
    ld NODE_children s6 a0
    slli 3 t0 t0
    add t0 a0 a1
$tdef
    bltz TP9 a0
    mv a0 s6
    li 2 s7
    j TPP
TPV:
    lbu NODE_children_len s6 t0
    beqz TPL t0
    lbu NODE_content_len s6 t0
    li 1 t1
    bne rel:TPW t1 t0
    ld NODE_content s6 t0
    lbu 0 t0 t0
    li 58 t1
    bne rel:TPW t1 t0
    mv s6 a0
    call tfnval
    bltz TP9 a0
    mv a0 s6
    li 1 s7
    j TPP
TPW:
    mv s6 a0
    li 2 a1
    call tfndef
    bltz TP9 a0
    ld NODE_children s6 a1
    lbu NODE_children_len s6 a2
    call tfnwalk
    bltz TP9 a0
    mv a0 s6
    li 1 s7
    j TPP
TPL:
    mv s6 a0
    li 2 a1
    call tfndef
    bltz TP9 a0
    mv a0 s6
    li 1 s7
TPP:
    bgeu rel:TP8 s5 s7
    ld NODE_children s4 t0
    slli 3 s7 t1
    add t1 t0 t0
    ld 0 t0 a0
    lbu NODE_children_len a0 t1
    bnez TP9 t1
    call kwof
    li KW_address t0
    beq rel:TPA t0 a0
    li KW_content t0
    bne rel:TP9 t0 a0
    mv s6 a0
    call isaddr
    beqz TP9 a0
    mv s6 a0
    call tbase
    mv a0 s6
    addi 1 s7 s7
    j TPP
TPA:
    mv s6 a0
    call isstruct
    beqz TP9 a0
    addi 1 s7 s7
    j TPP
TP8:
    mv s6 a0
    leave5
TP9:
    li -1 a0
    leave5
", 6) . fn('tfnval', "
    # a0 a : node: the type of its value (its children before a . as
    # tfnpre, then the path after it: a function pointer right after the .
    # is called, its result), else -1
    enter3
    mv a0 s4
    call dotted
    mv a0 s5
    bgez TV1 s5
    mv s4 a0
    lbu NODE_children_len s4 a1
    call tfnpre
    leave3
TV1:
    mv s4 a0
    mv s5 a1
    call tfnpre
    bltz TV9 a0
    mv a0 s6
    call isfnptr
    beqz TV2 a0
    mv s6 a0
    call tfnret
    leave3
TV2:
    mv s6 a0
    ld NODE_children s4 a1
    addi 1 s5 t0
    slli 3 t0 t0
    add t0 a1 a1
    lbu NODE_children_len s4 a2
    sub s5 a2 a2
    addi -1 a2 a2
    call tfnwalk
    leave3
TV9:
    li -1 a0
    leave3
", 6) . fn('tfncut', "
    # a0 a node: where its children cut a path with a . leaf, a0 the type of
    # the value before the . and a1 the index of the path's first item; -1
    # where there is no cut or tfnpre types the value by none, where it is
    # a cast to a function pointer (the cast keeps its room), or for a
    # name (a function's alone: its result) whose type is a function
    # pointer: kind takes a local initialized from a path for 1 too, and
    # g / . is a call through g, whose room tfnlook keeps
    enter5
    mv a0 s4
    lbu NODE_children_len s4 t0
    beqz TK9 t0
    call dotted
    bltz TK9 a0
    mv a0 s5
    lbu NODE_content_len s4 t0
    li 1 t1
    bne rel:TKN t1 t0
    ld NODE_content s4 t0
    lbu 0 t0 t0
    li 58 t1
    bne rel:TKN t1 t0
    mv s4 a0
    mv s5 a1
    call tfnpre
    bltz TK9 a0
    mv a0 s6
    ld NODE_children s4 t0
    ld 0 t0 a0
    call kwof
    li KW_cast t0
    bne rel:TK8 t0 a0
    mv s6 a0
    call isfnptr
    bnez TK9 a0
    j TK8
TKN:
    bnez TK9 s5
    mv s4 a0
    li 1 a1
    call tfndef
    bltz TK9 a0
    mv a0 s6
    call isfnptr
    bnez TK9 a0
TK8:
    mv s6 a0
    addi 1 s5 a1
    leave5
TK9:
    li -1 a0
    leave5
", 6);
}
edit(\$t, 'cc/tfnroom', asm(8, "FR1:") . asm(10, "ld NODE_content s4 a0\nlbu NODE_content_len s4 a1\nbeqz FR9 a1") =>
    asm(8, "FR1:") . asm(10, "mv s4 a0\ncall tfncut\nbltz FRX a0\nmv a0 s5\nmv a1 s7\ncall isfnptr\nbeqz FR3 a0\nmv s5 a0\ncall troom\nmv a0 s6\nj FR9") .
    asm(8, "FRX:") . asm(10, "ld NODE_content s4 a0\nlbu NODE_content_len s4 a1\nbeqz FR9 a1"));

# (2) a : that cuts a path is an expression in a local and a local's field
edit(\$t, 'cc/clself', asm(8, "call stexpr\nseqz a0 a0") . asm(8, "D9:") =>
    asm(8, "call stexpr\nseqz a0 a0\nbeqz D9 a0\nmv s4 a0\ncall dotted\nbltz D8 a0\nli 0 a0\nj D9") .
    asm(8, "D8:") . asm(10, "li 1 a0") . asm(8, "D9:"));
edit(\$t, 'cc/linit', asm(10, "call iscolon\nbeqz LX a0\ncall next") =>
    asm(10, "call iscolon\nbeqz LX a0\ncall peek\ncall dotted\nbgez LX a0\ncall next"));
save();

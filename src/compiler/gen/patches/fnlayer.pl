# fnlayer.pl: F-29, a function's children in layers (0: 1: ..., the
# overflow of a node past 255 children: language.ff.txt, a layer's
# children count as the parent's, in every scope, code too). kind and
# libsym read a definition's type from its own first children, fnbody its
# parameters, and every caller (call, argcheck, ptype, the ABIs' plans,
# tscan, ...) the same: with the type in a layer the function was no C
# function (0: compiled as one, the code of 1: as asm: "unknown function"),
# parameters in a layer were locals ("wrong number of arguments"); fnbody's
# LFX took a layer's children one level deep, so a layer in a layer was a
# block of its own (its locals unknown after it). Now kind (and libsym,
# which classifies a library's definitions before kind) first calls
# hlift: where a layer comes before the end of the head (the type run and
# the parameters, as fnbody reads them: a base pcs or avx mark, a mark, a
# type run, parameters, ...), hlslow moves the head out of the layers into
# the function's own children (a new list after flatkids' in flatbuf; each
# layer keeps the rest of its own list, one left empty goes), so all of
# them find it as before; the flat order is the same. LFX takes the layers
# in layers too (layflat). Tests: progs/cfnlayers.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}

my $msg = "ttpc: the type and parameters of a function in layers pass 255 children:\\x20";
my $len = length("ttpc: the type and parameters of a function in layers pass 255 children: ");

# kind: the head out of the layers first
once(\$t, "      kind:\n" . asm(8, "enter2\nmv a0 s4\nli 0 a0"),
          "      kind:\n" . asm(8, "enter2\nmv a0 s4\ncall hlift\nli 0 a0"), 'kind');

# libsym: so too before its typerun (a library's C definition or asm)
edit(\$t, 'cc/libsym', asm(8, "mv s5 a0\ncall isdef\nbnez L7 a0\n") =>
                       asm(8, "mv s5 a0\ncall isdef\nbnez L7 a0\nmv s5 a0\ncall hlift\n"));

# fnbody's LFX: a layer's children through the layers in it
edit(\$t, 'cc/fnbody', asm(8, "
LF6:
    ld NODE_children a7 t5
    lbu NODE_children_len a7 t6
    slli 3 t6 t6
    add t5 t6 t6
    j LF61
LF61:
    bgeu rel:LF62 t6 t5
    ld 0 t5 t0
    sd 0 t0 a5
    addi 8 a5 a5
    addi 8 t5 t5
    j LF61
LF62:
    addi 8 a2 a2
    j LF5
") => asm(8, "
LF6:
    addi -32 sp sp
    sd 0 a1 sp
    sd 8 a2 sp
    sd 16 a4 sp
    mv a7 a0
    mv a5 a1
    li -1 a2
    call layflat
    mv a0 a5
    ld 0 sp a1
    ld 8 sp a2
    ld 16 sp a4
    addi 32 sp sp
    addi 8 a2 a2
    j LF5
"));

my ($pf, $pt) = find(\$t, 'cc/isparam');
substr($t, $pt, 0) = cfn('hlift', "kind's node a0: where a layer comes among its first children before a statement (after leaves, type words, and name: nodes), hlslow; every register kept but a0-a7 t0-t6 (gen/patches/fnlayer.pl)", "
    enter5
    mv a0 s4
    call is_layer
    bnez H9 a0
    lbu NODE_children_len s4 t0
    ld NODE_children s4 s5
    slli 3 t0 t0
    add t0 s5 s6
    li 0 s7
H1:
    bgeu rel:H9 s6 s5
    ld 0 s5 s8
    lbu NODE_children_len s8 t0
    beqz H3 t0
    mv s8 a0
    call is_layer
    bnez H8 a0
    lbu NODE_content_len s8 t0
    ld NODE_content s8 t1
    add t0 t1 t1
    lbu -1 t1 t1
    li 58 t2
    bne rel:H3 t2 t1
    li 1 s7
    j H5
H3:
    bnez H9 s7
H5:
    addi 8 s5 s5
    j H1
H8:
    mv s4 a0
    call hlslow
H9:
    leave5
", 6) . cfn('hlslow', "the definition a0's head (fnbody's: a base pcs or avx mark, a mark or a type run, the parameters, ...) out of its layers into its own children, where the head reaches into a layer:\n          its children listed through the layers (layflat, 255 at most, on the stack), the head measured there; hltrim takes it off the front, the new list (the head, then the rest) after flatbuf's flat_top", "
    enter8
    mv a0 s4
    addi -2040 sp sp
    mv sp s5
    mv s4 a0
    mv s5 a1
    addi 2040 s5 a2
    call layflat
    mv a0 s6
    mv s5 s7
    bgeu rel:HR s6 s7
    ld 0 s7 a0
    lbu NODE_children_len a0 t0
    bnez HA t0
    call kwof
    li KW_basepcs t0
    sub t0 a0 t0
    li 3 t1
    bgeu rel:HA t1 t0
    addi 8 s7 s7
HA:
    bgeu rel:HR s6 s7
    ld 0 s7 a0
    call ismark
    beqz HB a0
    addi 8 s7 s7
    j HP
HB:
    mv s7 a0
    mv s6 a1
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    call typerun
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
    bltz HR a0
    mv a1 s7
HP:
    bgeu rel:HD s6 s7
    ld 0 s7 a0
    call isparam
    bltz HD a0
    addi 8 s7 s7
    j HP
HD:
    bgeu rel:HH s6 s7
    ld 0 s7 a0
    lbu NODE_children_len a0 t0
    bnez HH t0
    call kwof
    li KW_dots t0
    bne rel:HH t0 a0
    addi 8 s7 s7
HH:
    sub s5 s7 s8
    srli 3 s8 s8
    beqz HR s8
    ld NODE_children s4 s9
    lbu NODE_children_len s4 s10
    li 0 s11
HC:
    bgeu rel:HR s8 s11
    bgeu rel:HR s10 s11
    slli 3 s11 t0
    add t0 s9 t0
    ld 0 t0 a0
    call is_layer
    bnez HL a0
    addi 1 s11 s11
    j HC
HL:
    mv s4 a0
    mv s8 a1
    call hltrim
    lbu NODE_children_len s4 s10
    add s10 s8 t0
    li 255 t1
    bltu rel:HM t0 t1
    la flat_top t0
    ld 0 t0 s9
    li 0 t2
HN1:
    bgeu rel:HN2 s8 t2
    slli 3 t2 t3
    add t3 s5 t4
    ld 0 t4 t4
    add t3 s9 t5
    sd 0 t4 t5
    addi 1 t2 t2
    j HN1
HN2:
    ld NODE_children s4 t1
    li 0 t2
HN3:
    bgeu rel:HN4 s10 t2
    slli 3 t2 t3
    add t3 t1 t4
    ld 0 t4 t4
    add t2 s8 t5
    slli 3 t5 t5
    add t5 s9 t5
    sd 0 t4 t5
    addi 1 t2 t2
    j HN3
HN4:
    add s10 s8 t0
    sd NODE_children s9 s4
    sb NODE_children_len t0 s4
    slli 3 t0 t0
    add t0 s9 t0
    la flat_top t1
    sd 0 t0 t1
HR:
    addi 2040 sp sp
    leave8
HM:
    mv s4 a0
    la HS a1
    li $len a2
    j diename
", 6) . "        HS:\n          ascii\n            $msg\n          align\n            4\n"
. cfn('hltrim', "the first a1 nodes of the node a0's children listed through its layers taken off: each layer partly taken keeps the rest of its own list, one left empty goes; a0 what is left of a1 (0 where it had as many)", "
    enter5
    mv a0 s4
    mv a1 s5
    li 0 s6
    lbu NODE_children_len s4 s7
T1:
    beqz T9 s5
    bgeu rel:T9 s7 s6
    ld NODE_children s4 t0
    slli 3 s6 t1
    add t1 t0 t0
    ld 0 t0 s8
    mv s8 a0
    call is_layer
    beqz T2 a0
    mv s8 a0
    mv s5 a1
    call hltrim
    mv a0 s5
    lbu NODE_children_len s8 t0
    bnez T9 t0
    j T3
T2:
    addi -1 s5 s5
T3:
    addi 1 s6 s6
    j T1
T9:
    ld NODE_children s4 t0
    slli 3 s6 t1
    add t1 t0 t0
    sd NODE_children t0 s4
    sub s6 s7 t0
    sb NODE_children_len t0 s4
    mv s5 a0
    leave5
", 6) . cfn('layflat', "the children of the node a0 from a1 on (pointers), a layer's through the layers in it, up to a2; a0 where they end", "
    enter5
    mv a0 s4
    mv a1 s5
    mv a2 s6
    ld NODE_children s4 s7
    lbu NODE_children_len s4 t0
    slli 3 t0 t0
    add t0 s7 s8
F1:
    bgeu rel:F9 s8 s7
    bgeu rel:F9 s6 s5
    ld 0 s7 a0
    call is_layer
    bnez F2 a0
    ld 0 s7 t0
    sd 0 t0 s5
    addi 8 s5 s5
    j F3
F2:
    ld 0 s7 a0
    mv s5 a1
    mv s6 a2
    call layflat
    mv a0 s5
F3:
    addi 8 s7 s7
    j F1
F9:
    mv s5 a0
    leave5
", 6);
save();

# layerdot.pl: F-11, a member path after a list in layers. A : whose items
# pass 255 comes in numbered layers (0:, 1:, ..., transparent: the user's
# rule), and a member path after the items lands in the last layer:
# : (0: 255 items) (1: the rest, . ut_tv tv_sec), as csema writes
# (struct utmp) { .ut_tv = { 0x80000000U, }, }.ut_tv.tv_sec (login's
# tst-utmp-unsigned). dotted looked for the . among the node's own
# children only: "unknown name: ut_tv". Where it finds none and the last
# child is a layer holding a . leaf, dotlift moves the . and what follows
# it out of the layer into the node's own children (a new list in dl_buf;
# the items read the same, flatkids's list unchanged), so dotted and its
# callers (index, tfnval, tfncut, ...) find the path as before; index skips
# the head's items by their flat count (flatn: a layer or an items group
# counts its items), and its copy of the head (cut at the .) does not
# take flatkids's list of the whole node (kept in its first word).
# Test: progs/clitpath.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}

my $msg = "ttpc: more member paths after lists in layers than dotlift has room for\\n";
my $len = length("ttpc: more member paths after lists in layers than dotlift has room for\n");

edit(\$t, 'cc/dotted', asm(8, "
L8:
    li -1 a0
    ret
") => asm(8, "
L8:
    j dotlift
"));

my ($df, $dt) = find(\$t, 'cc/dotted');
substr($t, $dt, 0) = cfn('dotlift', "dotted's node a0 without a . of its own: where its last child is a layer (is_layer) holding a . leaf, moves the . and what follows it into the node's own children\n          (after the layer's items before it; a layer left empty goes), and gives the .'s index; else -1 (gen/patches/layerdot.pl)", "
    enter8
    mv a0 s4
    li -1 s11
    lbu NODE_children_len s4 s5
    beqz D8 s5
    ld NODE_children s4 t0
    addi -1 s5 t1
    slli 3 t1 t1
    add t1 t0 t1
    ld 0 t1 s6
    lbu NODE_children_len s6 t0
    beqz D8 t0
    mv s6 a0
    call is_layer
    beqz D8 a0
    lbu NODE_children_len s6 s7
    ld NODE_children s6 s8
    li 0 s9
D1:
    bgeu rel:D8 s7 s9
    slli 3 s9 t0
    add t0 s8 t0
    ld 0 t0 t0
    lbu NODE_children_len t0 t1
    bnez D2 t1
    lbu NODE_content_len t0 t1
    li 1 t2
    bne rel:D2 t2 t1
    ld NODE_content t0 t1
    lbu 0 t1 t1
    li 46 t2
    beq rel:D3 t2 t1
D2:
    addi 1 s9 s9
    j D1
D3:
    bnez D4 s9
    addi -1 s5 s5
D4:
    sub s9 s7 t0
    add s5 t0 t0
    li 255 t1
    bltu rel:D8 t0 t1
    mv t0 s11
    la dl_used t1
    ld 0 t1 t2
    slli 3 t0 t3
    add t2 t3 t3
    li32 65536 t4
    bltu rel:DM t3 t4
    sd 0 t3 t1
    la dl_buf s10
    add t2 s10 s10
    ld NODE_children s4 t1
    li 0 t2
C1:
    bgeu rel:C2 s5 t2
    slli 3 t2 t3
    add t3 t1 t4
    ld 0 t4 t4
    add t3 s10 t5
    sd 0 t4 t5
    addi 1 t2 t2
    j C1
C2:
    mv s9 t2
C3:
    bgeu rel:C4 s7 t2
    slli 3 t2 t3
    add t3 s8 t4
    ld 0 t4 t4
    sub s9 t2 t3
    add s5 t3 t3
    slli 3 t3 t3
    add t3 s10 t3
    sd 0 t4 t3
    addi 1 t2 t2
    j C3
C4:
    sb NODE_children_len s9 s6
    sd NODE_children s10 s4
    sb NODE_children_len s11 s4
    mv s5 s11
D8:
    mv s11 a0
    bltz D9 a0
    mv s5 a0
D9:
    leave8
DM:
    la DS a1
    li $len a2
    j die
", 6) . "        DS:\n          ascii\n            $msg\n          align\n            4\n"
. cfn('flatn', "the items of the first a1 children of the node a0 as flatkids lists them: a layer or an items group (is_grp) counts its own (gen/patches/layerdot.pl)", "
    enter5
    mv a0 s4
    mv a1 s5
    li 0 s6
    li 0 s7
N1:
    bgeu rel:N9 s5 s7
    ld NODE_children s4 t0
    slli 3 s7 t1
    add t1 t0 t0
    ld 0 t0 s8
    mv s8 a0
    call is_grp
    beqz N2 a0
    mv s8 a0
    lbu NODE_children_len s8 a1
    call flatn
    add a0 s6 s6
    j N3
N2:
    addi 1 s6 s6
N3:
    addi 1 s7 s7
    j N1
N9:
    mv s6 a0
    leave5
", 6);

# index: the head, a copy of the node cut at the ., is listed anew: its
# first word (flatkids keeps its list of a node with layers there) is 0,
# else open gives the copy the whole list, the path too
edit(\$t, 'cc/index', asm(10, "ld 0 s4 t0\nsd 0 t0 sp\nld 8 s4 t0") => asm(10, "sd 0 zero sp\nld 8 s4 t0"));

# index: past the head's items by their flat count, as open lists them
edit(\$t, 'cc/index', asm(10, "la idxarr t0\nsd 0 zero t0") . "        L32:\n" => asm(10, "la idxarr t0\nsd 0 zero t0\nmv s4 a0\nmv s7 a1\ncall flatn\nmv a0 s7") . "        L32:\n");

once(\$t, "  wt_big:\n", "  dl_used:\n    reserve\n      8\n  dl_buf:\n    reserve\n      65536\n  wt_big:\n", 'dl reserves');
save();

# header.pl: B-own, the user's auto free. A list's first child header: is
# ffown's log of auto free (gen/ffown.pl): stored in the tree, left out of
# its list's Merkle hash, nothing to the compile. parse_node drops it from
# its list's children when a tree is read (its nodes stay where they were
# read, so -g's line of each node, its place in memory, stays the text's);
# its of: (the hex of the list's hash when ffown made it) is checked
# against the list's hash, and a list one of whose declarations takes a
# malloc with auto free (its last child calloc ..., any word ending in " with
# auto free") but that has no header is named: both are warnings on stderr, the compile goes on (the
# user's choices 14a, 2026-12-21). str_license is the table of the words ttpc
# takes as nothing, for decls: license, then header after its NUL.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . join "", map { ' ' x ($ind + 4) . "$_\n" } split /\n/, $text;
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}

my $stale = "ttpc: the header of auto free is stale or has no of: (run ffown):\\x20";
my $miss = "ttpc: a malloc with auto free in a list without the header of auto free (run ffown):\\x20";
(my $ls = $stale) =~ s/\\x20/ /;
(my $lm = $miss) =~ s/\\x20/ /;

edit(\$t, 'parse_node', asm(6, "
    mv s4 a0
    ld 0 sp ra
") => asm(6, "
    mv s4 a0
    call hdrdrop
    ld 0 sp ra
"));

# its texts, local labels of hdrdrop (ttpc.ff's layers 0: to 2: are full, 3: and 4: are the bss), then
# align 4 for the code after them. hdrdrop goes first in the top layer 0:'s own layer 0: (its overflow, its
# last child, s5rec.pl's: the top's 0: has 255 children), else before print_node
my $data = "    msg_hstale:\n      ascii\n        $stale\n    msg_hmiss:\n      ascii\n        $miss\n"
    . "    str_auto:\n      ascii\n        \\x20with auto free\n    str_hnl:\n      ascii\n        \\n\n      align\n        4\n";
my $hd = cfn('hdrdrop', "the node a0, read with its children and content (parse_node): a first child header: (ffown's log of auto free) is dropped from its children, its of: checked against a0's hash\na list whose declaration takes a malloc with auto free and that has no header is named (gen/patches/header.pl)\nautodecl: 1 if the node a0 is a declaration (name:) of two children or more whose last ends in \" with auto free\", else 0 (a function's last is a statement, a header's from: has one child)\nhdrwarn: the message a1 (a2 bytes), the content of the node s4 and a newline on stderr", "
    addi -48 sp sp
    sd 0 ra sp
    sd 8 a0 sp
    sd 16 s4 sp
    sd 24 s5 sp
    sd 32 s6 sp
    mv a0 s4
    lbu NODE_children_len s4 t0
    beqz L5 t0
    ld NODE_children s4 t1
    ld 0 t1 s5
    lbu NODE_content_len s5 t2
    li 7 t3
    bne rel:L4 t3 t2
    ld NODE_content s5 a0
    li 6 a1
    la str_license a2
    addi 8 a2 a2
    li 6 a3
    call streq
    beqz L4 a0
    ld NODE_content s5 t0
    lbu 6 t0 t0
    li 58 t1
    bne rel:L4 t1 t0
    ld NODE_children s4 t1
    addi 8 t1 t1
    sd NODE_children t1 s4
    lbu NODE_children_len s4 t0
    addi -1 t0 t0
    sb NODE_children_len t0 s4
    lbu NODE_children_len s5 t0
    beqz L3 t0
    ld NODE_children s5 t1
    ld 0 t1 s6
    lbu NODE_content_len s6 t2
    li 3 t3
    bne rel:L3 t3 t2
    ld NODE_content s6 t0
    lbu 0 t0 t1
    li 111 t2
    bne rel:L3 t2 t1
    lbu 1 t0 t1
    li 102 t2
    bne rel:L3 t2 t1
    lbu 2 t0 t1
    li 58 t2
    bne rel:L3 t2 t1
    lbu NODE_children_len s6 t0
    beqz L3 t0
    ld NODE_children s6 t1
    ld 0 t1 s6
    lbu NODE_content_len s6 t2
    li 64 t3
    bne rel:L3 t3 t2
    ld NODE_content s6 t0
    mv s4 t1
    li 32 t2
    la hexdigits t3
L1:
    lbu NODE_hash t1 t4
    srli 4 t4 t5
    add t3 t5 t5
    lbu 0 t5 t5
    lbu 0 t0 t6
    bne rel:L3 t6 t5
    andi 15 t4 t5
    add t3 t5 t5
    lbu 0 t5 t5
    lbu 1 t0 t6
    bne rel:L3 t6 t5
    addi 2 t0 t0
    addi 1 t1 t1
    addi -1 t2 t2
    bnez L1 t2
    j L5
L3:
    la msg_hstale a1
    li " . length($ls) . " a2
    call hdrwarn
    j L5
L4:
    lbu NODE_children_len s4 s5
    ld NODE_children s4 s6
L6:
    beqz L5 s5
    ld 0 s6 a0
    call autodecl
    bnez L7 a0
    addi 8 s6 s6
    addi -1 s5 s5
    j L6
L7:
    la msg_hmiss a1
    li " . length($lm) . " a2
    call hdrwarn
L5:
    ld 0 sp ra
    ld 8 sp a0
    ld 16 sp s4
    ld 24 sp s5
    ld 32 sp s6
    addi 48 sp sp
    ret
autodecl:
    addi -32 sp sp
    sd 0 ra sp
    sd 8 s4 sp
    sd 16 s5 sp
    sd 24 s6 sp
    lbu NODE_content_len a0 t0
    li 2 t1
    bltu rel:A9 t1 t0
    ld NODE_content a0 t2
    add t0 t2 t2
    lbu -1 t2 t2
    li 58 t1
    bne rel:A9 t1 t2
    lbu NODE_children_len a0 s5
    li 2 t1
    bltu rel:A9 t1 s5
    ld NODE_children a0 s6
    addi -1 s5 t0
    slli 3 t0 t0
    add t0 s6 s6
    ld 0 s6 s4
    lbu NODE_content_len s4 a1
    li 15 a2
    bltu rel:A9 a2 a1
    ld NODE_content s4 a0
    add a1 a0 a0
    addi -15 a0 a0
    li 15 a1
    la str_auto a2
    li 15 a3
    call streq
    bnez A8 a0
    j A9
A8:
    li 1 a0
    j A10
A9:
    li 0 a0
A10:
    ld 0 sp ra
    ld 8 sp s4
    ld 16 sp s5
    ld 24 sp s6
    addi 32 sp sp
    ret
hdrwarn:
    li STDERR a0
    li SYS_write a7
    ecall
    ld NODE_content s4 a1
    lbu NODE_content_len s4 a2
    li STDERR a0
    li SYS_write a7
    ecall
    la str_hnl a1
    li 1 a2
    li STDERR a0
    li SYS_write a7
    ecall
    ret
", 2)
. $data;
my ($s0, $s1) = (index($t, "\n0:\n"), index($t, "\n1:\n"));
my $l0 = $s0 < 0 ? -1 : index($t, "\n  0:\n", $s0);
if ($l0 > $s0 && $l0 < $s1) { $hd =~ s/^/  /mg; substr($t, $l0 + 6, 0) = $hd }
else { my ($ff, $ft) = find(\$t, 'print_node'); substr($t, $ff, 0) = $hd }

once(\$t, "\n  str_license:\n    ascii\n      license\n",
    "\n  str_license:\n    ascii\n      license\\x00header\n", 'str_license');
save();

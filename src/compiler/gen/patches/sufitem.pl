# sufitem.pl: U n (and L, UL, LL, ULL) is an unsigned number item of a byte
# array too (fault 54, OpenSSL's aes_core.c Td4: static const u8 Td4[256] =
# { 0x52U, 0x09U, ... }, which csema writes U / 82 / U / 9 ...; ttpc stopped
# "cannot compile: 82", and a local's list "cannot compile: U"). An array
# of one-byte elements takes text first (ginit's for a global's, linit's
# LZ1 for a local's list), and istext took the word U for the text "U": its
# bytes, and then 82 for no text. Now a suffix word followed by a number
# leaf (U 82, UL 3) is that number's (prefslot: the word's prefixw is 4 to
# 8), never text: ginit's items one by one (gval) and linit's expression
# take the two as one item, as they do for every other element type; a
# text U alone (char a[] = "U") stays one.
# Test: progs/csufitem.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'cc/ginit', asm(10, "
    bne rel:L1 t0 a0
    la text_item t0
") => asm(10, "
    bne rel:L1 t0 a0
    mv s6 a0
    mv s7 a1
    call prefslot
    bnez L1 a0
    la text_item t0
"));
edit(\$t, 'cc/linit', asm(10, "
    bne rel:LZN t0 a0
    la text_item t0
    li 1 t1
    sd 0 t1 t0
    mv s9 a0
    call istext
") => asm(10, "
    bne rel:LZN t0 a0
    mv s9 a0
    call prefcur
    bnez LZN a0
    la text_item t0
    li 1 t1
    sd 0 t1 t0
    mv s9 a0
    call istext
"));
{
    my ($from, $to) = find(\$t, 'cc/stmts');
    substr($t, $to, 0) = fn('prefslot', "
    # 1 where the node in slot a0 (a1 the slots' end) is U, L, UL, LL or ULL and the next one a number leaf: that number's suffix, no text
    enter2
    mv a0 s4
    mv a1 s5
    addi 8 s4 t0
    bgeu rel:P0 s5 t0
    ld 0 s4 a0
    call prefixw
    li 4 t0
    blt rel:P0 t0 a0
    li 8 t0
    blt rel:P0 a0 t0
    ld 8 s4 t1
    lbu NODE_children_len t1 t0
    bnez P0 t0
    ld NODE_content t1 a0
    lbu NODE_content_len t1 a1
    call parse_num
    beqz P0 a1
    li 1 a0
    leave2
P0:
    li 0 a0
    leave2
", 6) . fn('prefcur', "
    # prefslot of the node at the cursor (ccs's CC_cur, CC_end)
    la ccs t0
    ld CC_cur t0 a0
    ld CC_end t0 a1
    j prefslot
", 6);
}
save();

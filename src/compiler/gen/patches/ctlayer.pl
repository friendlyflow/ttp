# ctlayer.pl: F-9 (from progs, GnuTLS's lib_init and lib_deinit): a
# constructor or destructor in a layer of a group of the program's page
# (simple lib: / 0: / lib_init: / constructor) is one. ctscan (ctor.pl)
# looked at the page's definitions and one level under them, so a group's
# functions and a layer's were seen, but not a function in a layer of a
# group (two levels): its constructor word stayed on it, and the body
# compiled it as a call, "wrong number of arguments: constructor". Now
# ctwalk looks at the page's children and one level under them as before,
# a layer (0: 1: ..., is_layer) not counting as a level: a layer's children
# are its parent's (the page's, a group's), at any depth of layers. Run on
# ttpc.ff after ctor.pl. Test: progs/cctorlayer (on every target).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'cc/ctscan', asm(8, "
    la sec_prog t0
    ld 0 t0 s4
    beqz S5 s4
    lbu NODE_children_len s4 s5
    ld NODE_children s4 s6
S1:
    beqz S5 s5
    ld 0 s6 s7
    mv s7 a0
    li 1 a1
    call ctone
    lbu NODE_children_len s7 s8
    ld NODE_children s7 s9
S2:
    beqz S4 s8
    ld 0 s9 a0
    li 1 a1
    call ctone
    addi 8 s9 s9
    addi -1 s8 s8
    j S2
S4:
    addi 8 s6 s6
    addi -1 s5 s5
    j S1
S5:
") => asm(8, "
    la sec_prog t0
    ld 0 t0 a0
    beqz S5 a0
    li 0 a1
    call ctwalk
S5:
"));
once(\$t, "          the constructors and destructors of the program's page (and one level under it: kind stops at asm) and of the library's pages, once per program\n",
    "          the constructors and destructors of the program's page (and one level under it, through layers: ctwalk) and of the library's pages, once per program\n", 'ctscan comment');
{
    my ($from, $to) = find(\$t, 'cc/ctscan');
    my $f = fn('ctwalk', "
    enter5
    mv a0 s4
    mv a1 s5
    lbu NODE_children_len s4 s6
    ld NODE_children s4 s7
W1:
    beqz W9 s6
    ld 0 s7 a0
    li 1 a1
    call ctone
    ld 0 s7 a0
    call is_layer
    beqz W2 a0
    ld 0 s7 a0
    mv s5 a1
    call ctwalk
    j W3
W2:
    bnez W3 s5
    ld 0 s7 a0
    li 1 a1
    call ctwalk
W3:
    addi 8 s7 s7
    addi -1 s6 s6
    j W1
W9:
    leave5
", 6);
    $f =~ s/^(.*\n)/$1        comment\n          the children of a0 (a1: its level, 0 the program's page): ctone each; a layer's children as its parent's, at the same level; one level under the page's\n/;
    substr($t, $from, 0) = $f;
}
save();

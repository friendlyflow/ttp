# itemsgrp.pl: F-10, a local's list of more than 255 items. csema writes
# such a list in groups, each an items word holding at most 255
# (language.ff.txt: a declaration's items, a : group's); ginit takes a
# global's groups as one list, but a local's initializer (linit, through
# open) took each group as a call of the word items: "wrong number of
# arguments: items" (GnuTLS's certtool-options.c, a local char str[] of a
# 322-character text). open's flatkids now takes an items group with
# children as it takes a layer, its items in its place in the parent's
# list, so a local's list, a : group's and one in them read as one list.
# Test: progs/clonglist (a local text of 303, int[300], a struct array of
# 300, int[2][300], a struct holding int[300]).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}

edit(\$t, 'cc/flatkids', asm(10, "call is_layer") => asm(10, "call is_grp"));
edit(\$t, 'cc/flatcopy', asm(10, "call is_layer") => asm(10, "call is_grp"));

my ($ff, $ft) = find(\$t, 'cc/flatcopy');
substr($t, $ft, 0) = cfn('is_grp', "1 if the node a0 is a layer (is_layer) or a group of items (the word items with children: a list over 255, as csema writes it), which flatkids takes in its place in the parent's list; else 0 (gen/patches/itemsgrp.pl)", "
    enter1
    mv a0 s4
    call is_layer
    bnez G9 a0
    lbu NODE_children_len s4 t0
    beqz G9 t0
    lbu NODE_content_len s4 t0
    li 5 t1
    bne rel:G9 t1 t0
    mv s4 a0
    call kwof
    li KW_items t0
    beq rel:G8 t0 a0
    li 0 a0
    j G9
G8:
    li 1 a0
G9:
    leave1
", 6);
save();

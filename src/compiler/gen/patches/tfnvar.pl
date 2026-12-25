# tfnvar.pl: F-27, a call through a function pointer that a path from a
# local reaches (C's t1.vtable->fmt (t1.data, f), as ffrx writes a Rust
# dyn call: t 1 / vtable / fmt / ..., t 1 a struct local declared from
# self / * pointer) kept no room for its result (a struct, a union: abiroomp
# takes one), and tmpguard stopped: "the temporaries of a function outgrew
# the room treserve kept for them". tfnroom (and tfndef, tfnpre's variable)
# took the kind of cfind's definition from kind, which reads a local's items
# as a function's body: a local whose items hold a node of one child that
# names no type (self / vtable), several children, or a * pointer leaf is a
# function to it, so tfnroom went to FRF (a function's name: no room for a
# call) and never followed the path. A parameter, or a local without such
# items, was a variable (a parameter's path ran). Now tkind: a definition
# inside the function being compiled (wfn_node to its last descendant, as
# tlocal and FRF tell its locals) is a variable (a body's name: with a type
# is a local: decl), else kind's. A local fn pointer called directly
# (tfnlook's table) kept its room already. Test: progs/cfnvar.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}

edit(\$t, 'cc/tfnroom', asm(10, "beqz FR9 a0\nmv a0 s5\ncall kind\nli 2 t0") =>
                        asm(10, "beqz FR9 a0\nmv a0 s5\ncall tkind\nli 2 t0"));
edit(\$t, 'cc/tfndef', asm(8, "beqz TD9 a0\nmv a0 s4\ncall kind\nbne rel:TD9 s5 a0") =>
                       asm(8, "beqz TD9 a0\nmv a0 s4\ncall tkind\nbne rel:TD9 s5 a0"));

my ($df, $dt) = find(\$t, 'cc/tfndef');
substr($t, $df, 0) = cfn('tkind', "kind of the definition a0 that cfind found, but 2 (a variable) where it is inside the function being compiled (wfn_node to its last descendant, by address: a tree is read in preorder): a local or a parameter, whatever its items (gen/patches/tfnvar.pl)", "
    la wfn_node t0
    ld 0 t0 t1
    beqz K9 t1
    beq rel:K9 t1 a0
    bltu rel:K9 t1 a0
    mv t1 t2
K1:
    lbu NODE_children_len t2 t3
    beqz K2 t3
    ld NODE_children t2 t4
    addi -1 t3 t3
    slli 3 t3 t3
    add t3 t4 t4
    ld 0 t4 t2
    j K1
K2:
    bltu rel:K9 a0 t2
    li 2 a0
    ret
K9:
    j kind
", 6);
save();

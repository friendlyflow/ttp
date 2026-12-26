# weakdecl.pl: F-30, a weak declaration with more than its type. The rule
# (language.ff.txt): weak, first under a name and before its type,
# declares a global that may stay undefined, and a weak declaration is no
# definition. Yet name: / weak / int / [params] / code was a function to
# kind (tlskip passes the weak mark) and fnbody read its head without the
# mark: weak was no type run, the return type nothing, and ttpc crashed (on
# x86_64 in x64resclass); weak / long / 5 dropped its item (cc skips a weak
# variable), weak / function / int / a: / int / code its parameters and
# code (weakfnq skips a weak function), and thread local / weak / int /
# code stopped on weak as a call ("wrong number of arguments: weak": tlskip
# passes one mark, thread local, so typerun read the word weak, declared
# on the shared page, as a function's type). Now cc first calls weakonly:
# past with and align, a run of marks (thread local, weak, section / name)
# with weak among them, then function for a weak function, then the type
# run; anything after it stops, naming the declaration, with one message
# for every shape. Tests: progs/cweakbodyfail1 .. 5.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my $text = "ttpc: a weak declaration is no definition: only its type goes with it: ";
my $len = length $text;
(my $msg = $text) =~ s/ $/\\x20/;

once(\$t, asm(4, "mv a0 s4\ncall weakfnq\n"),
          asm(4, "mv a0 s4\ncall weakonly\nmv s4 a0\ncall weakfnq\n"), 'cc: weakonly');

my $f = fn('weakonly', "
    enter5
    mv a0 s4
    ld NODE_children s4 s5
    lbu NODE_children_len s4 t0
    slli 3 t0 t0
    add t0 s5 s6
    mv s5 a0
    mv s6 a1
    call alskip
    mv a0 s5
    li 0 s7
WK1:
    bgeu rel:WK8 s6 s5
    ld 0 s5 a0
    lbu NODE_children_len a0 t0
    bnez WK8 t0
    call kwof
    li KW_section t0
    beq rel:WKS t0 a0
    li KW_tls t0
    beq rel:WK2 t0 a0
    li KW_weak t0
    bne rel:WK8 t0 a0
    li 1 s7
WK2:
    addi 8 s5 s5
    j WK1
WKS:
    addi 16 s5 s5
    j WK1
WK8:
    beqz WK9 s7
    bgeu rel:WK9 s6 s5
    ld 0 s5 a0
    lbu NODE_children_len a0 t0
    bnez WK3 t0
    call kwof
    li KW_function t0
    bne rel:WK3 t0 a0
    addi 8 s5 s5
    bgeu rel:WK9 s6 s5
WK3:
    mv s5 a0
    mv s6 a1
    call typerun
    bltz WK9 a0
    bltu rel:WKM s6 a1
WK9:
    leave5
WKM:
    mv s4 a0
    la WKT a1
    li $len a2
    j diename
", 4);
$f =~ s/^(.*\n)/$1      comment\n        cc's definition a0: where a weak mark comes first (past with, align, thread local, section), stop at anything after its type run (and function's): a weak declaration is no definition (gen\/patches\/weakdecl.pl)\n/;
$f .= "      WKT:\n        ascii\n          $msg\n        align\n          4\n";
once(\$t, "    weakfnq:\n", "$f    weakfnq:\n", 'weakfnq');
save();

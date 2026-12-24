# libword.pl: F-32, a word declared on the shared page hid a library's
# definition of the same name. find_fn looks a name up in syms, the
# definitions of every page but the program's, the shared page's first
# (it is read first): a library's base (progs/clazy's lazily read
# clazylib, or a tree included whole) was found as the shared page's
# declaration base: / what (C++'s Q18 batch), so libsym took nothing in,
# and the C layer stopped: "ttpc: unknown name: base" (leafval), and the
# assembler on its address. A base on the program's own page wins by scope
# (find_label first). Now the two lookups where a name is wanted, libfind
# (the C layer's, libsym's) and eval_arg's find_fn (a name's address),
# take find_fn's hit through libover: one on a page given before the
# program (the shared page, x86_64gnu.ff: from page_roots' first to the
# program's root, as the trees given are read in their order and the
# trees included after the program) gives way to a definition of the name
# past their run of syms (find_fn once more over that
# range, as compile time's scope_sel does; lo_k keeps where the run ends,
# per compile_page), else it stays. Every byte is as before where no
# library defines a name the shared page declares. Test: progs/clibword
# (progs/clibwordlib, read lazily, defines base, a global, and twice, a
# function; progs/clibwordwords.ff, given before the program as the shared
# page is, declares both).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}

edit(\$t, 'cc/libfind', "        F1:\n" . asm(10, "mv s4 a0\nmv s5 a1\ncall find_fn\n") =>
                        "        F1:\n" . asm(10, "mv s4 a0\nmv s5 a1\ncall find_fn\nmv s4 a1\nmv s5 a2\ncall libover\n"));
edit(\$t, 'eval_arg', "    L5:\n" . asm(6, "mv s7 a0\nmv s8 a1\ncall find_fn\n") =>
                      "    L5:\n" . asm(6, "mv s7 a0\nmv s8 a1\ncall find_fn\nmv s7 a1\nmv s8 a2\ncall libover\n"));

my $f = cfn('libover', "find_fn's hit a0 of the name a1 a2: one on a page given before the program (the shared page's) gives way to a definition of the name on an included page (find_fn over syms past their run), as the program page's own does; a0 (gen/patches/libword.pl)", "
    beqz LO9 a0
    la page_roots t0
    ld 0 t0 t1
    bltu rel:LO9 t1 a0
    la bstate t2
    ld BS_pages t2 t2
    li 2 t3
    bltu rel:LO9 t3 t2
    slli 3 t2 t2
    add t2 t0 t2
    ld -8 t2 t2
    bgeu rel:LO9 t2 a0
    addi -64 sp sp
    sd 0 ra sp
    sd 8 a0 sp
    sd 16 t1 sp
    sd 24 t2 sp
    la lo_k t3
    la lookcache t4
    ld 104 t4 t4
    ld 0 t3 t5
    beq rel:LO2 t5 t4
    la syms t5
    la common_end t6
    ld 0 t6 t6
LO1:
    bgeu rel:LO3 t6 t5
    ld 0 t5 a3
    bltu rel:LO3 t1 a3
    bgeu rel:LO3 t2 a3
    addi 8 t5 t5
    j LO1
LO3:
    sd 0 t4 t3
    sd 8 t5 t3
LO2:
    la scope_sel t0
    ld 0 t0 t4
    sd 32 t4 sp
    la exec_beg t0
    ld 0 t0 t4
    sd 40 t4 sp
    la exec_end t0
    ld 0 t0 t4
    sd 48 t4 sp
    ld 8 t3 t4
    la exec_beg t0
    sd 0 t4 t0
    la common_end t0
    ld 0 t0 t4
    la exec_end t0
    sd 0 t4 t0
    la scope_sel t0
    li 1 t4
    sd 0 t4 t0
    mv a1 a0
    mv a2 a1
    call find_fn
    la scope_sel t0
    ld 32 sp t4
    sd 0 t4 t0
    la exec_beg t0
    ld 40 sp t4
    sd 0 t4 t0
    la exec_end t0
    ld 48 sp t4
    sd 0 t4 t0
    ld 16 sp t1
    ld 24 sp t2
    beqz LO8 a0
    bltu rel:LO7 t1 a0
    bgeu rel:LO7 t2 a0
LO8:
    ld 8 sp a0
LO7:
    ld 0 sp ra
    addi 64 sp sp
LO9:
    ret
", 4);
once(\$t, "\n1:\n  comment\n    the C layer", "\n$f" . "1:\n  comment\n    the C layer", 'page 0 layer');
once(\$t, "\n  mem_end:\n", "\n  lo_k:\n    reserve\n      16\n  mem_end:\n", 'lo_k');
save();

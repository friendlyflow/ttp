# withalias.pl: a with naming an alias places the alias's target (fault 51,
# tests4's weakalias.c: glibc's pthread_create carries with
# __pthread_mutex_trylock, its unit's asm .globl, an alias of
# ___pthread_mutex_trylock; mtx_trylock calls it weakly, so only the with
# places it, and mtx_trylock (&m) called 0: a segfault, gcc's 0). withadd
# placed each name's definition with libadd, and an alias's is the alias
# itself, which nothing compiles: its target was never reached (libsym
# reaches a target only through cfind, which a with does not ask). Now
# withadd follows an alias (plain or at an offset: its first child) to the
# definition it names (withdef), as many as there are, and places that; a
# target the library does not define places nothing, as a name it does not
# define. Test: ALLPROG withalias (weakalias.c).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'withadd', asm(10, "
    call libfind
    beqz WA2 a0
    call libadd
") => asm(10, "
    call libfind
    beqz WA2 a0
    call withdef
    beqz WA2 a0
    call libadd
"));
{
    my ($from, $to) = find(\$t, 'cc/stmts');
    substr($t, $to, 0) = fn('withdef', "
    # the library definition a0, or the one its alias names (an alias's first child, through every alias), or 0 where the library has none
    enter1
    mv a0 s4
D1:
    mv s4 a0
    call defkw
    li KW_alias t0
    bne rel:D9 t0 a0
    ld NODE_children s4 t0
    ld 8 t0 t1
    ld NODE_content t1 a0
    lbu NODE_content_len t1 a1
    call libfind
    beqz D8 a0
    mv a0 s4
    j D1
D8:
    li 0 a0
    leave1
D9:
    mv s4 a0
    leave1
", 6);
}
save();

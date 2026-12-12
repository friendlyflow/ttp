# tscanself.pl: a recursive call's struct result keeps its temporary (fault
# found measuring P3 part 2, 2026-12-11). tlocal (tscanlocal.pl) took a
# definition from wfn_node to its last descendant as the function's own
# local, wfn_node itself too: the function's own name, so a call of the
# function inside itself, whose result is a small struct (glibc's
# plural_eval_recurse, eval_result of 16 bytes), had no room in treserve's
# sum, and the call's temporary went past the temporaries into the first
# locals: a result written over a local still to be read (x86_64, riscv64
# and arm: leftarg's value lost). Now the function's own node is no local.
# Test: progs/cselfret with progs/cselfretdefs (the calls in a switch
# case's : block, a library function).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'cc/tlocal', asm(8, "
    beqz TL0 t1
    bltu rel:TL0 t1 s4
") => asm(8, "
    beqz TL0 t1
    beq rel:TL0 t1 s4
    bltu rel:TL0 t1 s4
"));
save();

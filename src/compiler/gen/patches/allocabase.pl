# allocabase.pl: in a function with F (allocasp.pl) what is pushed is below
# F by what the statement has pushed, not by the whole depth again (P4 of
# the stack-frame round). F = FP - MAXD, and what was pushed at depth D was
# at F - D, SP at F - depth: the locals' part of the depth, under F already,
# was left free below it a second time (libgcc's
# execute_cfa_program_specialized, which allocas: 736 bytes, gcc's 8).
# Now each statement at a function's outermost level (alstmt, stmts' call
# of stmt: al_nest 0) takes the depth then as the base (al_base: SP = F
# again, syncsp), and a nested statement keeps it: D - al_base below F is
# what that statement has pushed, a nested block's locals among it. syncsp's
# SP = F - (depth - al_base), cc_alpush's F - (D - al_base), cc_alloca's
# copy of depth - al_base bytes, cc_alsync's F = SP + depth - al_base. A
# label sets SP again by its depth (syncsp), with the base of its own
# statement, so a goto into another statement finds SP as that one has it.
# alstart keeps al_base and al_nest with the rest (al_stk, 80 bytes a
# level); ccamark's base is the depth after F. Tests: progs/calloca2,
# callocabase (4 targets); glibc's athreads, alongjmp, allocadepth.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub fnedit {
    my ($name, $re, $new) = @_;
    my ($from, $to) = find(\$t, $name);
    my $b = substr($t, $from, $to - $from);
    my $n = ($b =~ s/$re/$new->()/e);
    die "allocabase: $name: no match\n" unless $n;
    substr($t, $from, $to - $from) = $b;
}
my $i = qr/( +)/;

# syncsp: a0 = -(depth - base) in a function with F
fnedit('cc/syncsp', qr/^( +)neg\n\1  a0\n\1  a0\n/m, sub { my $p = $1; "${p}neg\n$p  a0\n$p  a0\n${p}call\n$p  albneg\n" });
# alemit, alrj: depth - base
for my $f (qw(alemit alrj)) {
    fnedit("cc/$f", qr/^( +)ld\n\1  CC_depth\n\1  t0\n\1  a3\n/m, sub { my $p = $1; "${p}ld\n$p  CC_depth\n$p  t0\n$p  a3\n${p}call\n$p  albsub\n" });
}
# alpush: D - base
fnedit('cc/alpush', qr/^( +)sub\n\1  s4\n\1  zero\n\1  a3\n/m, sub { my $p = $1; "${p}sub\n$p  s4\n$p  zero\n$p  a3\n${p}call\n$p  albsub\n" });
# stmts: stmt through alstmt
fnedit('cc/stmts', qr/^( +)call\n\1  stmt\n/m, sub { my $p = $1; "${p}call\n$p  alstmt\n" });
# ccamark: the base the depth after F, before its second syncsp
fnedit('cc/ccalloca', qr/^( +)li\n\1  1\n\1  t1\n\1la\n\1  al_on\n\1  t0\n\1sd\n\1  0\n\1  t1\n\1  t0\n\1call\n\1  syncsp\n/m, sub { my $p = $1;
    "${p}li\n$p  1\n$p  t1\n${p}la\n$p  al_on\n$p  t0\n${p}sd\n$p  0\n$p  t1\n$p  t0\n" . asm(length $p, "
la ccs t0
ld CC_depth t0 t1
la al_base t0
sd 0 t1 t0
") . "${p}call\n$p  syncsp\n" });
# alstart / alend: al_base at 56, al_nest at 64, 80 bytes a level
fnedit('cc/alstart', qr/^( +)addi\n\1  64\n\1  t1\n\1  t1\n/m, sub { my $p = $1; asm(length $p, "
la al_base t3
ld 0 t3 t4
sd 56 t4 t2
la al_nest t3
ld 0 t3 t4
sd 64 t4 t2
la al_nest t3
sd 0 zero t3
la al_base t3
sd 0 zero t3
") . "${p}addi\n$p  80\n$p  t1\n$p  t1\n" });
fnedit('cc/alend', qr/^( +)addi\n\1  -64\n\1  t1\n\1  t1\n/m, sub { my $p = $1; "${p}addi\n$p  -80\n$p  t1\n$p  t1\n" });
fnedit('cc/alend', qr/^( +)ld\n\1  48\n\1  t2\n\1  t4\n\1la\n\1  al_opt\n\1  t3\n\1sd\n\1  0\n\1  t4\n\1  t3\n/m, sub { my $p = $1;
    "${p}ld\n$p  48\n$p  t2\n$p  t4\n${p}la\n$p  al_opt\n$p  t3\n${p}sd\n$p  0\n$p  t4\n$p  t3\n" . asm(length $p, "
ld 56 t2 t4
la al_base t3
sd 0 t4 t3
ld 64 t2 t4
la al_nest t3
sd 0 t4 t3
") });

{
    my ($from, $to) = find(\$t, 'cc/wlist');
    substr($t, $to, 0) = fn('albneg', "
    # syncsp's a0 = -depth: + al_base in a function with F; t0 t1 only
    la al_on t0
    ld 0 t0 t0
    beqz BN9 t0
    la al_base t1
    ld 0 t1 t1
    add t1 a0 a0
BN9:
    ret
", 6) . fn('albsub', "
    # a3 = a depth: - al_base (a function with F: alemit, alrj, alpush); t0 only
    la al_base t0
    ld 0 t0 t0
    sub t0 a3 a3
    ret
", 6) . fn('alstmt', "
    # stmts' statement: in a function with F at its outermost level
    # (al_nest 0) the depth now is the base of what is pushed (al_base)
    # and SP is F (syncsp); al_nest one more while it is compiled
    enter1
    la al_nest t0
    ld 0 t0 s4
    bnez AT1 s4
    la al_on t0
    ld 0 t0 t0
    beqz AT1 t0
    la ccs t0
    ld CC_depth t0 t1
    la al_base t0
    sd 0 t1 t0
    call syncsp
AT1:
    la al_nest t0
    addi 1 s4 t1
    sd 0 t1 t0
    call stmt
    la al_nest t0
    sd 0 s4 t0
    leave1
", 6);
}
once(\$t, "  opt_on:\n", join('', map { "  $_:\n    reserve\n      8\n" } qw(al_base al_nest)) . "  opt_on:\n", 'opt_on');
save();

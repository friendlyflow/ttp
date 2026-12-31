# cstatic.pl: a C static's mark (F-34 (A), L1, the user's choice of 2026-12-29). csema writes static first under the
# name of a C static function or variable (file scope, or a function's static it puts on the page):
#
#   helper:
#     static
#     int
#     x:
#       int
#
# Each tree ttpc reads (tree: the program, the shared page, a library's files) is gone through by stmark: in its groups
# and layers (a definition whose first child is no leaf), a definition whose first child is the leaf static and that
# has more loses that child, and is kept in stset (stadd; stis asks): the rest of ttpc sees it as before. A struct's
# members (C++'s static ones, cxxstatic.pl) and a function's body are not gone through. stmark, stadd and stis are the
# root's, in the layer of rtlazy (lazyrun asks stis too, as cc does; in tree itself, between _start and usage, they put
# _start's bgt usage out of the reach of the frozen ttpc3's blt, which builds stage1); libfold.pl takes a definition
# without the mark as one with linkage.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
my $N = 1048576;
my $M = $N - 1;
my $K = $N / 2;
# a function of rtlazy's layer: its labels at 4, each label's instructions under it at 6
sub nest { my $s = shift; my $o = ''; for my $c (split /^(?=\w+:$)/m, $s) { $c =~ s/^(\w+):\n//; $o .= "    $1:\n" . asm(6, $c) } $o }
edit(\$t, 'tree', asm(6, "sd 8 a0 s5\nmv s4 a1\ncall dbgtree\nleave3\n") => asm(6, "sd 8 a0 s5\nmv s4 a1\ncall dbgtree\nld 8 s5 a0\ncall stmark\nld 8 s5 a0\nleave3\n"));
my $sm = nest(<<'A');
stmark:
enter5
mv a0 s4
lbu NODE_children_len s4 s5
ld NODE_children s4 s6
SM1:
beqz SM9 s5
ld 0 s6 s7
lbu NODE_children_len s7 s8
beqz SM8 s8
lbu NODE_content_len s7 t1
beqz SM8 t1
ld NODE_content s7 t2
add t1 t2 t3
lbu -1 t3 t3
li 58 t4
bne rel:SM8 t4 t3
ld NODE_children s7 t5
ld 0 t5 a0
lbu NODE_children_len a0 t3
bnez SM5 t3
li 2 t4
bltu rel:SM8 t4 s8
lbu NODE_content_len a0 t3
li 6 t4
bne rel:SM8 t4 t3
ld NODE_content a0 t2
lbu 0 t2 t3
li 115 t4
bne rel:SM8 t4 t3
lbu 1 t2 t3
li 116 t4
bne rel:SM8 t4 t3
lbu 2 t2 t3
li 97 t4
bne rel:SM8 t4 t3
lbu 3 t2 t3
li 116 t4
bne rel:SM8 t4 t3
lbu 4 t2 t3
li 105 t4
bne rel:SM8 t4 t3
lbu 5 t2 t3
li 99 t4
bne rel:SM8 t4 t3
ld NODE_children s7 t5
addi 8 t5 t5
sd NODE_children t5 s7
addi -1 s8 s8
sb NODE_children_len s8 s7
mv s7 a0
call stadd
j SM8
SM5:
mv s7 a0
call stmark
SM8:
addi 8 s6 s6
addi -1 s5 s5
j SM1
SM9:
leave5
A
$sm .= nest(<<A);
stadd:
la stset t0
srli 6 a0 t1
li32 $M t2
and t2 t1 t1
SA1:
slli 3 t1 t3
add t3 t0 t3
ld 8 t3 t4
beqz SA2 t4
beq rel:SA9 t4 a0
addi 1 t1 t1
and t2 t1 t1
j SA1
SA2:
sd 8 a0 t3
ld 0 t0 t4
addi 1 t4 t4
sd 0 t4 t0
li32 $K t5
bgeu rel:SA8 t5 t4
SA9:
ret
SA8:
la msg_nodes a1
li 41 a2
j die
A
$sm =~ s/^(    stmark:\n)/$1      comment\n        takes the static marks off the definitions under the node a0 (its groups and layers, all the way down): a definition whose first child is the leaf static and that has more loses it, and goes in stset (stadd)\n/m;
$sm =~ s/^(    stadd:\n)/$1      comment\n        the definition node a0 in stset, a static one (stmark); ttpc stops past $K (t0 to t5 only)\n/m;
once(\$t, "    rtlazy:\n", "$sm    rtlazy:\n", 'rtlazy');
my $f = fn('stis', <<A, 4);
la stset t0
srli 6 a0 t1
li32 $M t2
and t2 t1 t1
SI1:
slli 3 t1 t3
add t3 t0 t3
ld 8 t3 t4
beqz SI2 t4
beq rel:SI3 t4 a0
addi 1 t1 t1
and t2 t1 t1
j SI1
SI2:
li 0 a0
ret
SI3:
li 1 a0
ret
A
$f =~ s/^(    stis:\n)/$1      comment\n        a0 1 where the definition node a0 is in stset, a C static (its mark taken off by stmark); else 0 (t0 to t4 only)\n/m;
once(\$t, "    rtlazy:\n", "$f    rtlazy:\n", 'rtlazy');
once(\$t, "  cc_curfn:\n", "  stset:\n    reserve\n      " . (8 + 8 * $N) . "\n  cc_curfn:\n", 'cc_curfn');
save();

# ccwhere.pl: F-36, the user's choice (y), 2026-12-26: "ttpc: cannot compile: X" (cc's bad:, 96 places) named
# the node but not where it is; A-rust's stop in a tree of 146,000 lines named only "cast". bad: now goes to
# ccdie, which ends the line with ccwhere: ", in FUNCTION" where the node is in the function being compiled
# (wfn_node to its last descendant, by address: a tree is read in preorder) and " (PATH line N)" where it is
# in a tree that was read (dnline: its line in the tree's text, the path dbg_trees has). The other stop of
# "cannot" about a node, a global's item with an address ttpc cannot work out (gval, msg_gfold), ends the
# same way (diewhere); the stops about a file (cannot open, create, execute) name the file already.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'cc/bad', "        L1:\n          j\n            die_name\n" => "        L1:\n          j\n            ccdie\n");
edit(\$t, 'cc/gval', asm(10, "la msg_gfold a1\nli msg_gfold_len a2\nj diename\n") => asm(10, "la msg_gfold a1\nli msg_gfold_len a2\nj diewhere\n"));
my $f = fn('ccdie', <<'A', 6) . fn('diewhere', <<'A', 6) . fn('ccwhere', <<'A', 6);
mv a0 s6
mv a3 s4
mv a4 s5
li STDERR a0
li SYS_write a7
ecall
li STDERR a0
mv s4 a1
mv s5 a2
li SYS_write a7
ecall
mv s6 a0
call ccwhere
la newline a1
li 1 a2
j die
A
ld NODE_content a0 a3
lbu NODE_content_len a0 a4
add a4 a3 t0
lbu -1 t0 t0
addi -58 t0 t0
seqz t0 t0
sub t0 a4 a4
j ccdie
A
enter5
mv a0 s4
beqz CW9 s4
la wfn_node t0
ld 0 t0 s5
beqz CW1 s5
bltu rel:CW1 s5 s4
mv s5 t2
CW2:
lbu NODE_children_len t2 t3
beqz CW3 t3
ld NODE_children t2 t4
addi -1 t3 t3
slli 3 t3 t3
add t3 t4 t4
ld 0 t4 t2
j CW2
CW3:
bltu rel:CW1 s4 t2
la msg_ccin a1
li 5 a2
call wrerr
ld NODE_content s5 a1
lbu NODE_content_len s5 a2
add a2 a1 t0
lbu -1 t0 t0
addi -58 t0 t0
seqz t0 t0
sub t0 a2 a2
call wrerr
CW1:
mv s4 a0
call dnline
bltz CW9 a0
mv a1 s6
li 24 t2
mul t2 a0 t2
la dbg_trees t0
add t2 t0 t2
ld 8 t2 s7
la msg_ccpar a1
li 2 a2
call wrerr
mv s7 a1
li 0 a2
CW4:
add a2 a1 t0
lbu 0 t0 t0
beqz CW5 t0
addi 1 a2 a2
j CW4
CW5:
call wrerr
la msg_ccline a1
li 6 a2
call wrerr
mv s6 a0
call ornum
la msg_ccrpar a1
li 1 a2
call wrerr
CW9:
leave5
A
my %c = (ccdie => 'stops: the message a1 (a2 bytes), the name a3 (a4 bytes) and where the node a0 is (ccwhere), a line (bad:, diewhere)',
  diewhere => 'stops as ccdie, the name the node a0\'s without its colon (as diename)',
  ccwhere => 'writes where the node a0 is: ", in F" where it is inside the function F being compiled (wfn_node), " (PATH line N)" where it is in a tree that was read (dnline); none for no node');
$f =~ s/^(      (\w+):\n)/$1        comment\n          $c{$2}\n/mg;
once(\$t, "      bad:\n", "$f      bad:\n", 'bad');
my $mm = join "", map { "      $_->[0]:\n        ascii\n          $_->[1]\n" } [msg_ccin => ", in\\x20"], [msg_ccpar => "\\x20("], [msg_ccline => "\\x20line\\x20"], [msg_ccrpar => ")"];
once(\$t, "      msg_aggis:\n", "$mm      msg_aggis:\n", 'msg_aggis');
save();

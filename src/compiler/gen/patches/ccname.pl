# ccname.pl (F-44): a stop of the C layer (ccdie, diewhere) names the function being compiled. ccwhere wrote ", in F"
# only for a node inside F's tree (wfn_node), so a node made while compiling, and no node at all, named nothing: A-rust's
# stop was "ttpc: cannot compile: " and no more. ccwhere now names cc_curfn there. bad: with no node says what it is:
# "ttpc: an operand is missing, in F". A struct or an array place of a list given a value of another type (t 18: /
# array / M / 1 / t 17 / _0: its M given an array field, which is its address there: ffrx's) stopped with no node (its
# item taken): it stops with "ttpc: a struct or an array given a value of another type (an array: copy its bytes):
# t 17, in F (PATH line N)".
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
edit(\$t, 'ccwhere',
  "        comment\n          writes where the node a0 is: \", in F\" where it is inside the function F being compiled (wfn_node), \" (PATH line N)\" where it is in a tree that was read (dnline); none for no node\n" =>
  "        comment\n          writes where the node a0 is: \", in F\" where it is inside the function F being compiled (wfn_node), else F the function compiled (cc_curfn, as for no node), \" (PATH line N)\" where it is in a tree that was read (dnline)\n",
  asm(8, "beqz CW9 s4\nla wfn_node t0\nld 0 t0 s5\nbeqz CW1 s5\nbltu rel:CW1 s5 s4\n") => asm(8, "beqz CWF s4\nla wfn_node t0\nld 0 t0 s5\nbeqz CWF s5\nbltu rel:CWF s5 s4\n"),
  asm(10, "bltu rel:CW1 s4 t2\n") => asm(10, "bltu rel:CWF s4 t2\n"),
  asm(10, "call wrerr\n") . asm(8, "CW1:\n") => asm(10, "call wrerr\nj CW1\n") . asm(8, "
CWF:
la cc_curfn t0
ld 0 t0 s5
beqz CWG s5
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
CWG:
beqz CW9 s4
CW1:
"));
edit(\$t, 'cc/bad', asm(8, "la msg_cc a1\nli msg_cc_len a2\nli 0 a4\nbeqz L1 a0\n") => asm(8, "la msg_cc a1\nli msg_cc_len a2\nli 0 a4\nbeqz L2 a0\n"),
  asm(8, "L1:\nj ccdie\n") => asm(8, "L1:\nj ccdie\nL2:\nla msg_opmiss a1\nli 27 a2\nj ccdie\n"));
edit(\$t, 'cc/linit', asm(10, "call getty\nbne rel:L3 s7 a0\n") => asm(10, "call getty\nbne rel:LXA s7 a0\n"),
  asm(8, "L4:\n") => asm(8, "LXA:
mv s9 a0
la msg_aggty a1
li 85 a2
ld NODE_content a0 a3
lbu NODE_content_len a0 a4
j ccdie
L4:
"));
once(\$t, "      msg_ccin:\n", "      msg_opmiss:\n        ascii\n          ttpc: an operand is missing\n      msg_aggty:\n        ascii\n          ttpc: a struct or an array given a value of another type (an array: copy its bytes):\\x20\n      msg_ccin:\n", 'msg_ccin');
save();

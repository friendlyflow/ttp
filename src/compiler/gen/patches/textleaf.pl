# textleaf.pl: F-36, the user's choice (a), 2026-12-26: the leaf right after a text cast (cast / char, u8 or i8 /
# * pointer) is that text, whatever it spells. A leaf . there was read as ff's path dot (dotted cut the node
# before it: "cannot compile: cast", or a declaration a: taken for a call) and = += -= *= as an assignment
# (opof: "wrong number of arguments: cast", or a local declaration that crashed ttpc), as in rustc_demangle's
# : / (cast / u8 / * pointer) / . (A-rust). fnbody, once wfn_node is set, now walks the function (txscan) and
# keeps each such leaf that reads as a dot or an operator (txadd: a few in a program, none in most) in txleafs;
# opof gives none for a leaf kept there and dotted goes past it. A global's items took the text already. Every
# byte is as before where no such leaf is: glibc (4 targets), the ports and CPROGS compile the same. Test:
# progs/ctextleaf (each leaf in each place, every target).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
my $N = 65536;
my $msg = "ttpc: more than $N texts after a cast that read as a dot or an operator";
my $ml = length($msg) + 1;
edit(\$t, 'cc/fnbody', asm(10, "la wfn_node t0\nsd 0 s4 t0\n") => asm(10, "la wfn_node t0\nsd 0 s4 t0\nmv s4 a0\ncall txscan\n"));
edit(\$t, 'cc/opof', asm(8, "bnez L1 t1\nla cc_ops a1\nj lookup\n") => asm(8, "bnez L1 t1\nla txleafs t1\nld 0 t1 t1\nbnez L2 t1\nla cc_ops a1\nj lookup\n"));
edit(\$t, 'cc/opof', "        L1:\n          mv\n            t0\n            a0\n          ret\n" =>
  "        L1:\n          mv\n            t0\n            a0\n          ret\n" . asm(8, <<'A'));
L2:
enter1
mv a0 s4
call txhas
bnez L3 a0
mv s4 a0
la cc_ops a1
call lookup
leave1
L3:
li -1 a0
leave1
A
edit(\$t, 'cc/dotted', "        L9:\n          mv\n            t2\n            a0\n          ret\n" => asm(8, <<'A'));
L9:
la txleafs t4
ld 0 t4 t5
DT1:
beqz DT9 t5
addi -1 t5 t5
slli 3 t5 t6
add t6 t4 t6
ld 8 t6 t6
beq rel:L2 t6 t3
j DT1
DT9:
mv t2 a0
ret
A
my $f = fn('txcast', <<'A', 6) . fn('txscan', <<'A', 6) . fn('txadd', <<"A", 6) . fn('txhas', <<'A', 6);
enter1
mv a0 s4
lbu NODE_children_len s4 t0
li 2 t1
bne rel:TC8 t1 t0
call kwof
li KW_cast t0
bne rel:TC8 t0 a0
ld NODE_children s4 t0
ld 8 t0 a0
call kwof
li KW_content t0
bne rel:TC8 t0 a0
ld NODE_children s4 t0
ld 0 t0 a0
lbu NODE_children_len a0 t1
bnez TC8 t1
la tx_types a1
call lookup
bltz TC8 a0
li 1 a0
leave1
TC8:
li 0 a0
leave1
A
enter5
mv a0 s4
lbu NODE_children_len s4 s5
ld NODE_children s4 s6
li 0 s7
TS1:
beq rel:TS9 s5 s7
slli 3 s7 t0
add t0 s6 t0
ld 0 t0 a0
lbu NODE_children_len a0 t1
bnez TS3 t1
beqz TS4 s7
ld -8 t0 a0
call txcast
beqz TS4 a0
slli 3 s7 t0
add t0 s6 t0
ld 0 t0 a0
call txadd
j TS4
TS3:
call txscan
TS4:
addi 1 s7 s7
j TS1
TS9:
leave5
A
enter1
mv a0 s4
call txhas
bnez TA9 a0
lbu NODE_content_len s4 t0
li 1 t1
bne rel:TA1 t1 t0
ld NODE_content s4 t0
lbu 0 t0 t0
li 46 t1
beq rel:TA2 t1 t0
TA1:
mv s4 a0
call opof
bltz TA9 a0
TA2:
la txleafs t0
ld 0 t0 t1
li32 $N t2
bgeu rel:TA8 t2 t1
addi 1 t1 t2
sd 0 t2 t0
slli 3 t1 t1
add t1 t0 t1
sd 8 s4 t1
TA9:
leave1
TA8:
la msg_txmany a1
li $ml a2
j die
A
la txleafs t0
ld 0 t0 t1
TH1:
beqz TH8 t1
addi -1 t1 t1
slli 3 t1 t2
add t2 t0 t2
ld 8 t2 t2
beq rel:TH9 t2 a0
j TH1
TH8:
li 0 a0
ret
TH9:
li 1 a0
ret
A
my %c = (txcast => 'a0 1 where the node a0 is a text cast, cast / char, u8 or i8 / * pointer (its leaf is the text, whatever it spells); else 0',
  txscan => 'keeps (txadd) each leaf of the node a0 and its descendants that comes right after a text cast (txcast)',
  txadd => "the leaf a0 after a text cast into txleafs, where it reads as a dot or an operator (opof) and is not there yet; ttpc stops past $N",
  txhas => 'a0 1 where the node a0 is in txleafs, a leaf that is a text (txadd); else 0 (t0 to t2 only)');
$f =~ s/^(      (\w+):\n)/$1        comment\n          $c{$2}\n/mg;
once(\$t, "      isaddr:\n", "$f      isaddr:\n", 'isaddr');
once(\$t, "      msg_aggis:\n", "      tx_types:\n        ascii\n          char\\x00u8\\x00i8\\x00\\x00\n      msg_txmany:\n        ascii\n          $msg\\n\n      msg_aggis:\n", 'msg_aggis');
once(\$t, "  cc_curfn:\n", "  txleafs:\n    reserve\n      " . (8 + 8 * $N) . "\n  cc_curfn:\n", 'cc_curfn');
save();

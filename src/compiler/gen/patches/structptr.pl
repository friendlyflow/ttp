# structptr.pl: F-33, a struct given for a * pointer parameter. A C call's argument went to its parameter by
# the ABI of the argument's own type: a struct (A-rust's tagof / (p / * pointer), e: / big / * pointer) went
# by a copy (x86_64, on the stack) or by its address (riscv64, a big struct), and the function read the first
# word of it or the address as its pointer, with no error; C refuses it. argpush, past ptype (the parameter's
# type of the callee a0's parameter s4), now calls structptr: where that type is an address (isaddr) and the
# value's (getty) a struct (isstruct), ttpc stops: "ttpc: a struct as the argument of a * pointer parameter:
# FUNCTION: STRUCT" (wtyname). A call through a function pointer has no parameter types (ptype gives none),
# so it is not checked. Every byte is as before where a call has no such argument: glibc (4 targets) and the
# ports (160 programs) have none (a scan with this check as a warning, 2026-12-26). Test: progs/cstructptrfail.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
my $k = asm(8, "la tdefonly t3\nld 0 t3 t4\naddi -1 t4 t4\nsd 0 t4 t3\nbltz L1 a0\ncall pwassign\n");
edit(\$t, 'cc/argpush', $k => asm(8, "la tdefonly t3\nld 0 t3 t4\naddi -1 t4 t4\nsd 0 t4 t3\nld 0 s5 a1\ncall structptr\nbltz L1 a0\ncall pwassign\n"));
my $m = "ttpc: a struct as the argument of a * pointer parameter: ";
my $f = fn('structptr', <<"A", 6);
enter3
mv a0 s4
mv a1 s5
bltz SP9 a0
call isaddr
beqz SP9 a0
call getty
mv a0 s6
call isstruct
beqz SP9 a0
la msg_structptr a1
li @{[length $m]} a2
call wrerr
ld NODE_content s5 a1
lbu NODE_content_len s5 a2
add a2 a1 t0
lbu -1 t0 t0
addi -58 t0 t0
seqz t0 t0
sub t0 a2 a2
call wrerr
la msg_aggis a1
li 2 a2
call wrerr
mv s6 a0
call wtyname
la newline a1
li 1 a2
j die
SP9:
mv s4 a0
leave3
A
$f =~ s/^(      structptr:\n)/$1        comment\n          a0 the type of the parameter (ptype; below 0 none) of the callee a1 that the value goes to: stops where it is an address and the value a struct (C refuses it); a0 kept\n/;
my $msg = "      msg_structptr:\n        ascii\n          " . ($m =~ s/ $/\\x20/r) . "\n";
once(\$t, "      isaddr:\n", "$f      isaddr:\n", 'isaddr');
# (the message among cc's others, before msg_aggis: text beside the code left the code after it
# at an odd address, an illegal instruction on riscv64)
once(\$t, "      msg_aggis:\n", "$msg      msg_aggis:\n", 'msg_aggis');
save();

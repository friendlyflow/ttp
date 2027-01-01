# frange.pl (F-39): encode's range check, in the pass that writes the bytes, holds every operand to what its field can
# hold. Before it a negative passed in an unsigned field (aarch64 addi -5 as add #4091), a 32-bit signed field took
# 2^31 .. 2^32-1, and the bits below a scaled field's lowest were dropped (aarch64 ldr 12 of 8 bytes as ldr #8), silently.
# The entry slice_reach keeps of an operand: its fields' highest bracket number (bits 0..7), the lowest (16..23), 0x100
# where it is named imm (signed) and the marks of a slice's range: (data next to the field, in its slice function):
# signed 0x200, magnitude 0x400 (arm's U bit and magnitude: |v| < 2^(n+1)), either sign 0x800 (data: -2^n .. 2^(n+1)-1),
# low bits cut 0x1000 (lui's and auipc's hi20, rex's bit 3); computed (a field worked out of its operand: up, shr16,
# scale ...) sets nothing. exec_call keeps the function it ran last (slice_fn). The stop names the operand, its value,
# the instruction and the function it is in (the outermost open label: scopes).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
my %body = (slice_reach => <<'EOS', encode => <<'EOS');
addi -80 sp sp
sd 0 ra sp
sd 8 s4 sp
sd 16 s5 sp
sd 24 s6 sp
sd 32 s7 sp
sd 40 s8 sp
sd 48 s9 sp
sd 56 s10 sp
mv a0 s4
mv a1 s5
lbu NODE_children_len s4 t0
beqz L3 t0
ld FRAME_count a2 s6
addi FRAME_params a2 s7
L1:
beqz L3 s6
ld NODE_children s4 t0
ld 0 t0 t0
ld NODE_content t0 a0
lbu NODE_content_len t0 a1
ld 0 s7 t0
ld NODE_content t0 a2
lbu NODE_content_len t0 a3
call streq
bnez L2 a0
addi 8 s5 s5
addi 16 s7 s7
addi -1 s6 s6
j L1
L2:
ld 0 s7 t0
ld NODE_content t0 a2
lbu NODE_content_len t0 a3
add a3 a2 t1
lbu -1 t1 t1
li CH_quote t2
beq rel:L3 t2 t1
la str_imm a0
li 3 a1
call streq
slli 8 a0 s8
# the marks of the slice's range: (slice_fn); a computed field leaves the entry
la slice_fn t0
ld 0 t0 s9
beqz LR9 s9
lbu NODE_children_len s9 s10
ld NODE_children s9 s9
LR1:
beqz LR9 s10
ld 0 s9 t0
lbu NODE_content_len t0 t1
li 6 t2
bne rel:LR8 t2 t1
ld NODE_content t0 a0
li 6 a1
la str_range a2
li 6 a3
call streq
beqz LR8 a0
ld 0 s9 t0
lbu NODE_children_len t0 s6
ld NODE_children t0 s7
LR2:
beqz LR8 s6
ld 0 s7 t0
ld NODE_content t0 a0
lbu NODE_content_len t0 a1
la str_range a2
addi 6 a2 a2
li 6 a3
call streq
li 0x200 t3
bnez LR3 a0
ld 0 s7 t0
ld NODE_content t0 a0
lbu NODE_content_len t0 a1
la str_range a2
addi 12 a2 a2
li 9 a3
call streq
li 0x400 t3
bnez LR3 a0
ld 0 s7 t0
ld NODE_content t0 a0
lbu NODE_content_len t0 a1
la str_range a2
addi 21 a2 a2
li 11 a3
call streq
li32 0x800 t3
bnez LR3 a0
ld 0 s7 t0
ld NODE_content t0 a0
lbu NODE_content_len t0 a1
la str_range a2
addi 32 a2 a2
li 12 a3
call streq
li32 0x1000 t3
bnez LR3 a0
ld 0 s7 t0
ld NODE_content t0 a0
lbu NODE_content_len t0 a1
la str_range a2
addi 44 a2 a2
li 8 a3
call streq
bnez L3 a0
la msg_rangew a1
li 81 a2
ld 0 s7 t0
ld NODE_content t0 a3
lbu NODE_content_len t0 a4
j die_name
LR3:
or t3 s8 s8
addi 8 s7 s7
addi -1 s6 s6
j LR2
LR8:
addi 8 s9 s9
addi -1 s10 s10
j LR1
LR9:
# the field's bracket numbers: the highest (t0) and the lowest (t6)
ld NODE_content s4 a0
lbu NODE_content_len s4 a1
add a1 a0 a1
li -1 t0
li 255 t6
li 0 t1
li 0 t2
li 0 a3
li 10 t5
L4:
beq rel:L5 a1 a0
lbu 0 a0 t3
addi 1 a0 a0
addi -91 t3 t4
bnez L6 t4
li 1 t2
j L4
L6:
beqz L4 t2
addi -48 t3 t4
bgeu rel:L7 t5 t4
mul t5 t1 t1
add t4 t1 t1
li 1 a3
j L4
L7:
beqz L4 a3
ble L8 t0 t1
mv t1 t0
L8:
ble L9 t1 t6
mv t1 t6
L9:
li 0 t1
li 0 a3
j L4
L5:
bltz L3 t0
# merged with the entry the operand has from its other fields
ld 0 s5 t1
bltz L10 t1
andi 0xff t1 t2
ble L11 t0 t2
mv t2 t0
L11:
srli 16 t1 t2
andi 0xff t2 t2
ble L12 t2 t6
mv t2 t6
L12:
srli 8 t1 t2
andi 0xff t2 t2
slli 8 t2 t2
or t2 s8 s8
L10:
slli 16 t6 t2
or t2 t0 t2
or t2 s8 t2
sd 0 t2 s5
L3:
ld 0 sp ra
ld 8 sp s4
ld 16 sp s5
ld 24 sp s6
ld 32 sp s7
ld 40 sp s8
ld 48 sp s9
ld 56 sp s10
addi 80 sp sp
ret
EOS
addi -144 sp sp
sd 0 ra sp
sd 8 s4 sp
sd 16 s5 sp
sd 24 s6 sp
sd 32 s7 sp
sd 40 s8 sp
sd 48 s9 sp
sd 56 s10 sp
sd 64 s11 sp
mv a0 s4
mv a1 s5
addi ENC_tops sp t0
li MAX_PARAMS t1
li -1 t2
L11:
sd 0 t2 t0
addi 8 t0 t0
addi -1 t1 t1
bnez L11 t1
call param_count
lbu NODE_children_len s4 s6
sub a0 s6 s6
ld NODE_children s4 s7
slli 3 a0 a0
add a0 s7 s7
li 0 s8
li 0 s9
L1:
beqz L4 s6
ld 0 s7 a0
call is_comment
bnez L15 a0
ld 0 s7 a0
call is_fn
ld 0 s7 t0
beqz L2 a0
lbu NODE_children_len t0 t1
beqz L8 t1
ld NODE_children t0 t1
ld 0 t1 t1
ld NODE_content t1 a0
lbu NODE_content_len t1 a1
mv a1 s10
call parse_bits
j L3
L2:
la slice_fn t1
sd 0 zero t1
mv t0 a0
mv s5 a1
call exec_call
ld 0 s7 a0
addi ENC_tops sp a1
mv s5 a2
call slice_reach
ld 0 s7 t0
ld NODE_content t0 a0
lbu NODE_content_len t0 a1
call slice_width
mv a0 s10
la vregs t0
ld 80 t0 a0
L3:
li 64 t0
beq rel:L10 t0 s10
li 1 t0
sll s10 t0 t0
addi -1 t0 t0
and t0 a0 a0
sll s10 s8 s8
L10:
or a0 s8 s8
add s10 s9 s9
L15:
addi 8 s7 s7
addi -1 s6 s6
j L1
L4:
li 8 t0
beq rel:L5 t0 s9
li 16 t0
beq rel:L5 t0 s9
li 32 t0
beq rel:L5 t0 s9
li 64 t0
bne rel:L9 t0 s9
L5:
la pass t0
ld 0 t0 t0
li 2 t1
bne rel:L7 t1 t0
ld FRAME_count s5 t0
addi ENC_tops sp t1
addi FRAME_params s5 t2
L6:
beqz L7 t0
ld 0 t1 t3
ld 8 t2 t4
bltz L12 t3
andi 0xff t3 t5
srli 8 t3 t6
andi 0xff t6 t6
li 63 a0
beq rel:LL t5 a0
andi 8 t6 a0
bnez LE a0
andi 4 t6 a0
bnez LM a0
andi 3 t6 a0
bnez LS a0
addi 1 t5 a0
srl a0 t4 a0
bnez L13 a0
j LL
LS:
sra t5 t4 a0
beqz LL a0
addi 1 a0 a0
bnez L13 a0
j LL
LE:
sra t5 t4 a0
beqz LL a0
addi 1 a0 a0
beqz LL a0
addi 1 t5 a0
srl a0 t4 a0
bnez L13 a0
j LL
LM:
srai 63 t4 a0
xor a0 t4 a1
sub a0 a1 a1
addi 1 t5 a0
srl a0 a1 a0
bnez L13 a0
LL:
andi 0x10 t6 a0
bnez L12 a0
srli 16 t3 a0
andi 0xff a0 a0
beqz L12 a0
li 255 a1
beq rel:L12 a1 a0
li 1 a1
sll a0 a1 a1
addi -1 a1 a1
and t4 a1 a1
bnez L16 a1
L12:
addi -1 t0 t0
addi 8 t1 t1
addi 16 t2 t2
j L6
L7:
mv s8 a0
mv s9 a1
ld 0 sp ra
ld 8 sp s4
ld 16 sp s5
ld 24 sp s6
ld 32 sp s7
ld 40 sp s8
ld 48 sp s9
ld 56 sp s10
ld 64 sp s11
addi 144 sp sp
ret
L13:
la msg_frange a1
li 43 a2
j L17
L16:
la msg_flow a1
li 61 a2
L17:
mv t2 s10
mv t4 s11
li STDERR a0
li SYS_write a7
ecall
ld 0 s10 t0
ld NODE_content t0 a1
lbu NODE_content_len t0 a2
li STDERR a0
li SYS_write a7
ecall
la msg_fof a1
li 1 a2
li STDERR a0
li SYS_write a7
ecall
addi -48 sp sp
addi 40 sp t5
mv t5 t6
mv s11 a0
li 0 t3
bgez LDP a0
li 1 t3
neg a0 a0
LDP:
li 10 t0
remu t0 a0 t1
addi CH_zero t1 t1
addi -1 t5 t5
sb 0 t1 t5
divu t0 a0 a0
bnez LDP a0
beqz LDQ t3
li CH_minus t1
addi -1 t5 t5
sb 0 t1 t5
LDQ:
mv t5 a1
sub t5 t6 a2
li STDERR a0
li SYS_write a7
ecall
addi 48 sp sp
la msg_fof a1
addi 1 a1 a1
li 5 a2
li STDERR a0
li SYS_write a7
ecall
ld NODE_content s4 a1
lbu NODE_content_len s4 a2
addi -1 a2 a2
li STDERR a0
li SYS_write a7
ecall
la scope_depth t0
ld 0 t0 t1
la scopes t2
li 0 t3
LDS:
li 0 a0
bgeu rel:LDN t1 t3
slli 3 t3 t4
add t2 t4 t4
ld 0 t4 a0
addi 1 t3 t3
beqz LDS a0
ld NODE_content a0 t4
lbu NODE_content_len a0 t5
beqz LDS t5
lbu 0 t4 t6
addi -48 t6 t6
li 10 a1
bltu rel:LDS a1 t6
add t5 t4 t4
lbu -1 t4 t4
li 58 a1
beq rel:LDN a1 t4
j LDS
LDN:
beqz LDE a0
mv a0 s11
ld NODE_content s11 t0
lbu NODE_content_len s11 t1
add t1 t0 t2
lbu -1 t2 t2
addi -58 t2 t2
seqz t2 t2
sub t2 t1 t1
beqz LDE t1
la msg_fof a1
addi 1 a1 a1
li 2 a2
li STDERR a0
li SYS_write a7
ecall
li 105 t0
addi -16 sp sp
sb 0 t0 sp
li 110 t0
sb 1 t0 sp
li 32 t0
sb 2 t0 sp
mv sp a1
li 3 a2
li STDERR a0
li SYS_write a7
ecall
addi 16 sp sp
ld NODE_content s11 a1
lbu NODE_content_len s11 a2
add a2 a1 t0
lbu -1 t0 t0
addi -58 t0 t0
seqz t0 t0
sub t0 a2 a2
li STDERR a0
li SYS_write a7
ecall
LDE:
la newline a1
li 1 a2
j die
L8:
la msg_field a1
li msg_field_len a2
ld NODE_content t0 a3
lbu NODE_content_len t0 a4
j die_name
L9:
la msg_width a1
li msg_width_len a2
ld NODE_content s4 a3
lbu NODE_content_len s4 a4
j die_name
EOS
my %note = (slice_reach => "the entry in tops of the operand of the field run last (slice_fn): its highest bracket number, its lowest, imm and the marks of the slice's range:",
  encode => "in pass 2 each operand within its fields' range (its entry in tops), else a stop naming the operand, its value, the instruction and the outermost open label");
for my $n (qw(slice_reach encode)) {
  my ($f, $e) = find(\$t, $n);
  substr($t, $f, $e - $f) = "  $n:\n    comment\n      $note{$n}\n" . asm(4, $body{$n});
}
edit(\$t, 'exec_call', asm(6, "call run_body\n") . asm(4, "L2:\n") => asm(6, "call run_body\nla slice_fn t0\nsd 0 s6 t0\n") . asm(4, "L2:\n"));
# slice_fn in the bss (3:); the texts before file_end, in a layer with al_seqs (2: holds 255)
once(\$t, "  jit_rng:\n", "  slice_fn:\n    reserve\n      8\n  jit_rng:\n", 'jit_rng');
{ my $a = "  al_seqs:\n"; my $i = index($t, $a); die "frange: no al_seqs\n" if $i < 0 || index($t, $a, $i + 1) >= 0;
  my $j = index($t, "  file_end:\n", $i); my $blk = substr($t, $i, $j - $i); (my $in = $blk) =~ s/^/  /mg;
  substr($t, $i, $j - $i) = "  0:\n" . $in
  . "    str_range:\n      ascii\n        range:signedmagnitudeeither signlow bits cutcomputed\n"
  . "    msg_rangew:\n      ascii\n        ttpc: a range: is signed, magnitude, either sign, low bits cut or computed, not:\\x20\n"
  . "    msg_frange:\n      ascii\n        ttpc: an operand out of its field's range:\\x20\n"
  . "    msg_flow:\n      ascii\n        ttpc: an operand with bits set below its field's lowest bit:\\x20\n"
  . "    msg_fof:\n      ascii\n        \\x20, of\\x20\n"; }
save();

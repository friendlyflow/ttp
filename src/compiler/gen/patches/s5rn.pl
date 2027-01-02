# s5rn.pl: find_fn's and find_reg's last scans from a name index of the common range (lane S5), after s5rc.pl.
#
#   A miss of find_fn's caches ended in find_in over syms..common_end, of find_reg's in reg_in over the same: the top
#   level of the page's trees as collect_syms listed them, every name compared (streq), each register's is_bits on the
#   way (rg x86_64: 1.17M scans of about 45,500 names each, 94% of the names the scans walked). Now those two scans are
#   rn_fi and rn_ri, from an index of the range: rn_tab by find_in's key (the content without its last byte), rn_tabr by
#   reg_in's two (the content before its first space and after it, of a node whose first child is bits), each the
#   first node of its key in the range's order, as the scans answer; a hit is checked against the node's name as it is
#   now. The index is made (rn_build) at the first ask after any of: collect_syms (each start counts rn_st's epoch), a
#   new lookup generation (lookcache + 104: compile_page after collect_syms, cc after each compile-time run; the
#   generation find_fn's and find_reg's caches keep their answers and misses by), another common_end. So it is made
#   again wherever those caches start empty, and answers what the scans would.
#   The tables: 2^20 slots of 32 bytes each, of which a build uses the first 2^k >= 4 times the range's names, at most
#   2^18 names (a table at most half full: rn_tabr has two keys a name); a bigger range is not indexed, its asks go to
#   the scans as before and are counted (rn_st + 48). A slot: the build's stamp (rn_st + 8, a new one each build, so
#   nothing is cleared), the key's FNV-1a hash (of its bytes: nothing of an address), the node, the key's offset in
#   its content | its length << 16. rn_st: +0 the epoch, +8 the stamp, +16 +24 +56 the epoch, common_end and
#   generation built for, +32 1 when indexed, +40 builds, +48 asks answered by the scans, +64 the range's names at the
#   last build, +72 the mask. Every answer is the scan's, so every byte of the output is as before. A hit writes nothing.
#   Instructions (instructions:u, base 33cf92b3): rg x86_64 -25.7% (-25.67..-25.95 over layouts), rg riscv64 -13.9%,
#   glibc stdlib x86_64 -31.7%, openssl x86_64 -28.6%. progs/crnws.ff (make cws) asks for a name missed, defined, missed.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

once(\$t, "  idx_own2:\n", "  rn_tab:\n    reserve\n      33554432\n  rn_tabr:\n    reserve\n      33554432\n  rn_st:\n    reserve\n      128\n  idx_own2:\n", 'idx_own2');

edit(\$t, 'collect_syms', "  collect_syms:\n" => "  collect_syms:\n" . asm(4, "la rn_st t0\nld 0 t0 t1\naddi 1 t1 t1\nsd 0 t1 t0\n"));

my $call = sub { my ($fn) = @_; qr/^( +)la\n\1  syms\n\1  a2\n\1la\n\1  common_end\n\1  a3\n\1ld\n\1  0\n\1  a3\n\1  a3\n\1call\n\1  $fn\n/m };
for ([find_fn => 'find_in', 'rn_fi', 1], [find_reg => 'reg_in', 'rn_ri', 2]) {
  my ($f, $old, $new, $want) = @$_;
  my ($from, $to) = find(\$t, $f);
  my $blk = substr($t, $from, $to - $from); my $re = $call->($old);
  my $n = $blk =~ s/$re/$1call\n$1  $new\n/g;
  die "s5rn: $f: $n calls of $old over the common range, not $want\n" unless $n == $want;
  substr($t, $from, $to - $from) = $blk;
}

my $save = "addi -64 sp sp\nsd 0 ra sp\nsd 8 s4 sp\nsd 16 s5 sp\nsd 24 s6 sp\nsd 32 s7 sp\nsd 40 s8 sp\nsd 48 s9 sp\n";
my $rest = "ld 0 sp ra\nld 8 sp s4\nld 16 sp s5\nld 24 sp s6\nld 32 sp s7\nld 40 sp s8\nld 48 sp s9\naddi 64 sp sp\nret\n";
my $slot = "slli 5 s9 t0\nadd s4 t0 t0\nla rn_st t1\nld 8 t1 t1\nld 0 t0 t2\n";
my $key = "ld 24 t0 t2\nld NODE_content t3 t3\nli32 65535 t1\nsrli 16 t2 a3\nand t1 t2 t2\nadd t2 t3 a2\n";
my $next = "addi 1 s9 s9\nla rn_st t0\nld 72 t0 t0\nand t0 s9 s9\n";
my $hash0 = "call rn_hash\nmv a0 s8\nsrli 16 s8 t0\nxor s8 t0 t0\nla rn_st t1\nld 72 t1 t1\nand t1 t0 s9\n";

my $blk = join '',
  "  comment\n    rn_fi and rn_ri: find_in's and reg_in's answers over syms..common_end from the range's name index (s5rn.pl): a0 a1\n    the name; rn_fi a0 the node or 0, rn_ri a0 the register's bits or -1; where there is no index, the scans themselves\n",
  fn('rn_fi', "
    addi -32 sp sp
    sd 0 ra sp
    sd 8 a0 sp
    sd 16 a1 sp
    call rn_chk
    beqz FS a0
    la rn_tab a0
    ld 8 sp a1
    ld 16 sp a2
    call rn_lk
    ld 0 sp ra
    addi 32 sp sp
    ret
FS:
    la rn_st t0
    ld 48 t0 t1
    addi 1 t1 t1
    sd 48 t1 t0
    ld 8 sp a0
    ld 16 sp a1
    la syms a2
    la common_end a3
    ld 0 a3 a3
    call find_in
    ld 0 sp ra
    addi 32 sp sp
    ret
"),
  fn('rn_ri', "
    addi -32 sp sp
    sd 0 ra sp
    sd 8 a0 sp
    sd 16 a1 sp
    call rn_chk
    beqz RS a0
    la rn_tabr a0
    ld 8 sp a1
    ld 16 sp a2
    call rn_lk
    beqz RM a0
    ld NODE_children a0 t0
    ld 0 t0 t0
    ld NODE_content t0 a0
    lbu NODE_content_len t0 a1
    call parse_bits
    ld 0 sp ra
    addi 32 sp sp
    ret
RM:
    li -1 a0
    ld 0 sp ra
    addi 32 sp sp
    ret
RS:
    la rn_st t0
    ld 48 t0 t1
    addi 1 t1 t1
    sd 48 t1 t0
    ld 8 sp a0
    ld 16 sp a1
    la syms a2
    la common_end a3
    ld 0 a3 a3
    call reg_in
    ld 0 sp ra
    addi 32 sp sp
    ret
"),
  "  comment\n    rn_chk: a0 1 where the common range's index is there for its epoch, end and generation (rn_build makes it when not), else 0 (s5rn.pl)\n",
  fn('rn_chk', "
    la rn_st t0
    ld 0 t0 t1
    ld 16 t0 t2
    bne rel:CB t1 t2
    la common_end t1
    ld 0 t1 t1
    ld 24 t0 t2
    bne rel:CB t1 t2
    la lookcache t1
    ld 104 t1 t1
    ld 56 t0 t2
    bne rel:CB t1 t2
    ld 32 t0 a0
    ret
CB:
    addi -16 sp sp
    sd 0 ra sp
    call rn_build
    ld 0 sp ra
    addi 16 sp sp
    la rn_st t0
    ld 32 t0 a0
    ret
"),
  "  comment\n    rn_build: the index of syms..common_end (at most 2^18 names), a new stamp, a mask of 2^k >= 4 times the names; rn_tab by find_in's key, rn_tabr by reg_in's two, in the range's order (s5rn.pl)\n",
  fn('rn_build', "
$save
    la rn_st s9
    ld 0 s9 t0
    sd 16 t0 s9
    la common_end t0
    ld 0 t0 s5
    sd 24 s5 s9
    la lookcache t0
    ld 104 t0 t0
    sd 56 t0 s9
    ld 8 s9 t0
    addi 1 t0 t0
    sd 8 t0 s9
    ld 40 s9 t0
    addi 1 t0 t0
    sd 40 t0 s9
    li 0 t0
    sd 32 t0 s9
    la syms s4
    sub s4 s5 t0
    srli 3 t0 t0
    sd 64 t0 s9
    li32 262144 t1
    bltu rel:BX t0 t1
    slli 2 t0 t0
    li32 4095 t1
BM:
    addi 1 t1 t2
    bgeu rel:BG t0 t2
    slli 1 t1 t1
    addi 1 t1 t1
    j BM
BG:
    sd 72 t1 s9
BL:
    bgeu rel:BD s5 s4
    ld 0 s4 s6
    addi 8 s4 s4
    lbu NODE_content_len s6 s7
    beqz BL s7
    addi -1 s7 s7
    la rn_tab a0
    mv s6 a1
    li 0 a2
    mv s7 a3
    call rn_ins
    lbu NODE_children_len s6 t0
    beqz BL t0
    ld NODE_children s6 a0
    ld 0 a0 a0
    call is_bits
    beqz BL a0
    ld NODE_content s6 s8
    li 0 t0
BS:
    beq rel:BL t0 s7
    add t0 s8 t1
    lbu 0 t1 t1
    li CH_space t2
    beq rel:BF t1 t2
    addi 1 t0 t0
    j BS
BF:
    mv t0 s8
    la rn_tabr a0
    mv s6 a1
    li 0 a2
    mv s8 a3
    call rn_ins
    la rn_tabr a0
    mv s6 a1
    addi 1 s8 a2
    sub s8 s7 a3
    addi -1 a3 a3
    call rn_ins
    j BL
BD:
    la rn_st s9
    li 1 t0
    sd 32 t0 s9
BX:
$rest"),
  "  comment\n    rn_ins: into the table a0 the node a1's key (a2 its offset in the content, a3 its length) unless the table has it (s5rn.pl)\n",
  fn('rn_ins', "
$save
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    ld NODE_content s5 t0
    add s6 t0 a0
    mv s7 a1
$hash0
IL:
$slot
    bne rel:IE t1 t2
    ld 8 t0 t2
    bne rel:IN s8 t2
    ld 16 t0 t3
$key
    ld NODE_content s5 t0
    add s6 t0 a0
    mv s7 a1
    call streq
    bnez ID a0
IN:
$next
    j IL
IE:
    sd 0 t1 t0
    sd 8 s8 t0
    sd 16 s5 t0
    slli 16 s7 t1
    or s6 t1 t1
    sd 24 t1 t0
ID:
$rest"),
  "  comment\n    rn_lk: the node of the name a1 a2 in the table a0, or 0 (s5rn.pl)\n",
  fn('rn_lk', "
$save
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv s5 a0
    mv s6 a1
$hash0
LL:
$slot
    bne rel:LZ t1 t2
    ld 8 t0 t2
    bne rel:LN s8 t2
    ld 16 t0 s7
    mv s7 t3
$key
    mv s5 a0
    mv s6 a1
    call streq
    bnez LF a0
LN:
$next
    j LL
LZ:
    li 0 a0
    j LR
LF:
    mv s7 a0
LR:
$rest"),
  "  comment\n    rn_hash: the FNV-1a hash (from 0, 32 bits) of the bytes a0 a1 (s5rn.pl)\n",
  fn('rn_hash', "
    li 0 t0
    li32 16777619 t2
HL:
    beqz HD a1
    lbu 0 a0 t1
    xor t1 t0 t0
    mul t2 t0 t0
    slli 32 t0 t0
    srli 32 t0 t0
    addi 1 a0 a0
    addi -1 a1 a1
    j HL
HD:
    mv t0 a0
    ret
");
# layer 0 is full: the functions go at the end of its layer 0: (the functions of hdrdrop on), two deeper
$blk =~ s/^/  /mg;
my $n = $t =~ s/^(?=1:\n)/$blk/m; die "s5rn: no layer 1:\n" unless $n == 1;
save();
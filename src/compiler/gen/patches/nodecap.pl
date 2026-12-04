# nodecap.pl: the trees ttpc reads have room for 8388608 nodes, and past
# it ttpc stops with a message (fault 45, progs4's OpenSSL on x86_64: a
# segfault in is_named, from is_comment, lazyload, lazyrun, program_root,
# on a child that was no node, right after glibc's math.ff was read).
# read_tree's parse_node takes each node (NODE_size, 64 bytes) from nodes
# and its children's pointers from ptrs, with no bound: 268435456 and
# 33554432 bytes, 4194304 of each. OpenSSL's tree has 2694185 nodes and
# x86_64's glibc pages 1950570, 4.6 million together (riscv64's 1269986
# fit, 4.0 million): the nodes ran on into ptrs, and the pointers past it,
# and a page read later found its children overwritten. Now nodes has
# 536870912 bytes and ptrs 67108864 (8388608 of each, memory only, none of
# the file), and parse_node stops at their ends: "ttpc: the trees read have
# too many nodes". No test in compiler-check (one past the old limit is some
# 4.5 million nodes, 200 MB of .ff): its proof is progs4's OpenSSL on
# x86_64 (openssl.ff and x86_64's glibc pages), read past lazyload, 2026-12-03.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
my $mlen = length("ttpc: the trees read have too many nodes\n");

once(\$t, "  nodes:\n    reserve\n      268435456\n  ptrs:\n    reserve\n      33554432\n",
    "  nodes:\n    reserve\n      536870912\n  ptrs:\n    reserve\n      67108864\n", 'nodes');
edit(\$t, 'parse_node', asm(4, "
    addi NODE_size s2 s2
") => asm(4, "
    addi NODE_size s2 s2
    la ptrs t1
    bgtu nodes_full t1 s2
"), asm(6, "
    slli 3 s6 t0
    add t0 s3 s3
") => asm(6, "
    slli 3 s6 t0
    add t0 s3 s3
    la va_node t1
    bgtu nodes_full t1 s3
"));
once(\$t, "  too_large:\n", "  nodes_full:\n" . asm(4, "
    la msg_nodes a1
    li $mlen a2
    j die
") . "  too_large:\n", 'too_large');
once(\$t, "  msg_large:\n", "  msg_nodes:\n    ascii\n      ttpc: the trees read have too many nodes\\n\n  msg_large:\n", 'msg_large');
save();

# ltab.pl: a local array of addresses whose items are all labels of the
# function (L / & address, C's static void *t[] = { &&L, ... } that csema
# keeps as a local, cl_x.c cl_holds_addrlabel) and which the function never
# writes nor passes out, is placed once in the code (read-only), not built
# in the frame (the coordinator's 2(a), 2026-12-12). glibc's __printf_buffer
# and __wprintf_buffer declare six such tables (step0_jumps ... step4_jumps,
# 30 items of 32) inside their do-while body, so each pass of the loop
# zeroed 256 bytes and stored 30 addresses, and the frame kept 1536 bytes
# for them (both printf_positional: step4_jumps). No new syntax: the tree
# is the same, ttpc decides.
#
# decl, for an array local with items (L13), first asks ltab. It takes the
# table when (not in compile time):
#   - the type is an array of addresses (a type run of array alone);
#   - every item is a leaf L, then a leaf & address, and L names no local
#     and is what addr takes for a label (golabel): no definition, or one
#     that is no asm and of kind 0 (addr's AL: a label of the function's
#     top level);
#   - every mention of the name in the function (ltwalk over cc_curfn) is
#     a read of one item: the name with exactly one child (the index), the
#     next sibling not an assignment (= += ... >>=), ++, -- or & address,
#     the sibling before not ++ or --. A bare mention (decay, an argument,
#     sizeof), two children, or any of those writes keeps the frame copy.
# Then the code jumps over the table, which follows aligned to an item:
# each label's address (glabels, final in the second pass as for addr's
# L / & address; both passes the same size), zeros for the rest. The local
# is declared with no room of its own; lt_tab (by var entry, as wa_tab)
# holds the table's address, and vaddr gives it (cc_global, as a global's)
# instead of fp's offset. declare clears the entry, secl's alias copies it,
# vaddrt0 stops loudly if it ever meets one (no path does: the stores are
# decl's own). Tests: progs/cltab (a table read in a loop takes it; one
# written, one passed out, one with an item's address taken and one after
# ++ keep the frame copy, measured by the stack's depth; 4 targets +-O);
# clabels' table (labels of the function's top level) now takes it.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my $msg = 'ttpc: a label table in read-only data taken by its frame address:\x20';
(my $bytes = $msg) =~ s/\\x20/ /;
my $len = length $bytes;

# decl: an array local with items asks ltab first
edit(\$t, 'cc/decl', asm(10, "
    mv s4 a0
    mv s7 a1
    call declare
    mv a0 s9
    mv s9 a0
    seqz s8 a1
") => asm(10, "
    mv s4 a0
    mv s7 a1
    mv s8 a2
    call ltab
    bnez L9 a0
    mv s4 a0
    mv s7 a1
    call declare
    mv a0 s9
    mv s9 a0
    seqz s8 a1
"));

# declare: a new local's lt_tab entry is 0
edit(\$t, 'cc/declare', asm(10, "
    la wa_tab t0
    add t0 t1 t1
    sd 0 zero t1
    call orbind
") => asm(10, "
    la lt_tab t0
    add t0 t1 t2
    sd 0 zero t2
    la wa_tab t0
    add t0 t1 t1
    sd 0 zero t1
    call orbind
"));

# secl: the cleanup's alias has its local's entry
edit(\$t, 'cc/secl', asm(10, "
    sd 0 t4 t6
    slli 8 s5 t0
") => asm(10, "
    sd 0 t4 t6
    sub t5 t6 t6
    la cc_vars t3
    sub t3 s7 t4
    srli 2 t4 t4
    la lt_tab t5
    add t5 t4 t4
    ld 0 t4 t4
    add t5 t6 t6
    sd 0 t4 t6
    slli 8 s5 t0
"));

# vaddr: a table's address is where it lies
edit(\$t, 'cc/vaddr', asm(8, "
    ld VAR_off s4 a0
    neg a0 a0
    li R_a0 a1
") => asm(8, "
    mv s4 a0
    call ltget
    beqz V0 a0
    mv a0 a1
    la cc_auipc_a0 a0
    call seq
    j V1
V0:
    ld VAR_off s4 a0
    neg a0 a0
    li R_a0 a1
"));

# vaddrt0: never a table (decl's stores are not for it)
edit(\$t, 'cc/vaddrt0', asm(8, "
    ld VAR_off a0 a0
    neg a0 a0
    li R_t0 a1
") => asm(8, "
    call ltget
    beqz V0 a0
    ld VAR_name s4 a3
    ld VAR_len s4 a4
    la msg_ltab a1
    li $len a2
    j die_name
V0:
    mv s4 a0
    ld VAR_off a0 a0
    neg a0 a0
    li R_t0 a1
"));

my ($cf, $ct) = find(\$t, 'cc/decl');
substr($t, $ct, 0) = fn('ltab', "
    # a0 an array local's declaration, a1 its type, a2 its number of items:
    # 1 when its table went into the code (see ltab.pl), else 0
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    li 0 s11
    la ccs t0
    ld CC_jit t0 t0
    bnez LT9 t0
    beqz LT9 s6
    la cc_curfn t0
    ld 0 t0 t0
    beqz LT9 t0
    mv s5 a0
    call isarray
    beqz LT9 a0
    mv s5 a0
    call tbase
    mv a0 s7
    call isaddr
    beqz LT9 a0
    lbu NODE_children_len s4 t0
    slli 1 s6 t1
    addi 1 t1 t1
    bne rel:LT9 t1 t0
    ld NODE_children s4 t0
    ld 0 t0 a0
    call kwof
    li KW_array t0
    bne rel:LT9 t0 a0
    li 0 s8
LT1:
    bgeu rel:LT2 s6 s8
    ld NODE_children s4 t0
    slli 4 s8 t1
    add t1 t0 t0
    ld 8 t0 s9
    ld 16 t0 s10
    lbu NODE_children_len s9 t1
    bnez LT9 t1
    lbu NODE_children_len s10 t1
    bnez LT9 t1
    mv s10 a0
    call kwof
    li KW_address t0
    bne rel:LT9 t0 a0
    ld NODE_content s9 a0
    lbu NODE_content_len s9 a1
    call vfind
    bnez LT9 a0
    ld NODE_content s9 a0
    lbu NODE_content_len s9 a1
    mv s9 a2
    call cfind
    beqz LT3 a0
    call ltal
    beqz LT9 a0
LT3:
    addi 1 s8 s8
    j LT1
LT2:
    ld NODE_content s4 t0
    lbu NODE_content_len s4 t1
    add t1 t0 t2
    lbu -1 t2 t2
    addi -58 t2 t2
    seqz t2 t2
    sub t2 t1 t1
    la lt_name t2
    sd 0 t0 t2
    la lt_nlen t2
    sd 0 t1 t2
    la cc_curfn t0
    ld 0 t0 a0
    call ltwalk
    bnez LT9 a0
    mv s5 a0
    call tsize
    mv a0 s9
    mv s7 a0
    call tsize
    mv a0 s10
    call newlabel
    mv a0 s8
    call jump
    call optflush
    la cur_pc t0
    ld 0 t0 t0
    neg t0 a0
    addi -1 s10 t1
    and t1 a0 a0
    call skip
    call optflush
    la cur_pc t0
    ld 0 t0 s11
    li 0 s7
LT4:
    bgeu rel:LT5 s6 s7
    ld NODE_children s4 t0
    slli 4 s7 t1
    add t1 t0 t0
    ld 8 t0 a0
    call golabel
    slli 3 a0 a0
    la glabels t1
    add a0 t1 t1
    ld 0 t1 t1
    la lt_word a0
    sd 0 t1 a0
    mv s10 a1
    call emit_raw
    addi 1 s7 s7
    j LT4
LT5:
    mul s10 s6 t0
    sub t0 s9 a0
    call skip
    mv s8 a0
    call label
    mv s4 a0
    mv s5 a1
    mv s11 a2
    call ltvar
    li 1 s11
LT9:
    mv s11 a0
    leave8
", 6);

($cf, $ct) = find(\$t, 'cc/decl');
substr($t, $ct, 0) = fn('ltwalk', "
    # 1 when a node under a0 mentions lt_name other than as a read of one item
    enter5
    mv a0 s4
    lbu NODE_children_len s4 s5
    ld NODE_children s4 s6
    li 0 s7
W1:
    bgeu rel:W8 s5 s7
    slli 3 s7 t0
    add t0 s6 t0
    ld 0 t0 s8
    ld NODE_content s8 a0
    lbu NODE_content_len s8 a1
    la lt_name t2
    ld 0 t2 a2
    la lt_nlen t2
    ld 0 t2 a3
    call streq
    beqz W5 a0
    lbu NODE_children_len s8 t0
    li 1 t1
    bne rel:W7 t1 t0
    addi 1 s7 t0
    bgeu rel:W3 s5 t0
    slli 3 t0 t0
    add t0 s6 t0
    ld 0 t0 a0
    call ltwrite
    bnez W7 a0
W3:
    beqz W5 s7
    addi -1 s7 t0
    slli 3 t0 t0
    add t0 s6 t0
    ld 0 t0 a0
    call opof
    li 21 t0
    beq rel:W7 t0 a0
    li 22 t0
    beq rel:W7 t0 a0
W5:
    mv s8 a0
    call ltwalk
    bnez W7 a0
    addi 1 s7 s7
    j W1
W7:
    li 1 a0
    leave5
W8:
    li 0 a0
    leave5
", 6);

($cf, $ct) = find(\$t, 'cc/decl');
substr($t, $ct, 0) = fn('ltwrite', "
    # 1 when node a0 (after a mention) writes it or takes its address: an
    # assignment (cc_ops 0 1 2, 25 to 32), ++ --, & address
    enter1
    mv a0 s4
    call kwof
    li KW_address t0
    beq rel:R7 t0 a0
    mv s4 a0
    call opof
    bltz R8 a0
    li 3 t0
    blt rel:R7 t0 a0
    li 21 t0
    beq rel:R7 t0 a0
    li 22 t0
    beq rel:R7 t0 a0
    li 25 t0
    blt rel:R8 t0 a0
    li 32 t0
    bge rel:R7 a0 t0
R8:
    li 0 a0
    leave1
R7:
    li 1 a0
    leave1
", 6);

($cf, $ct) = find(\$t, 'cc/decl');
substr($t, $ct, 0) = fn('ltvar', "
    # local a0 (its declaration) of type a1, its table at a2: a local with
    # no room of its own (declare's entry, lt_tab its address)
    enter3
    mv a0 s4
    mv a1 s5
    mv a2 s6
    call reserved
    la ccs t0
    ld CC_nvars t0 t2
    addi 1 t2 t3
    sd CC_nvars t3 t0
    li VAR_sz t3
    mul t3 t2 t2
    la cc_vars a0
    add t2 a0 a0
    ld NODE_content s4 t2
    sd VAR_name t2 a0
    lbu NODE_content_len s4 t3
    add t3 t2 t2
    lbu -1 t2 t2
    addi -58 t2 t2
    seqz t2 t2
    sub t2 t3 t2
    sd VAR_len t2 a0
    sd VAR_off zero a0
    sd VAR_type s5 a0
    la cc_vars t0
    sub t0 a0 t1
    srli 2 t1 t1
    la wa_tab t0
    add t0 t1 t2
    sd 0 zero t2
    la lt_tab t0
    add t0 t1 t2
    sd 0 s6 t2
    leave3
", 6);

($cf, $ct) = find(\$t, 'cc/decl');
substr($t, $ct, 0) = fn('ltal', "
    # a0 what cfind found for an item: 1 where addr takes it for a C label
    # (its AL: no asm, kind 0), so golabel
    enter1
    mv a0 s4
    call defkw
    li KW_asm t0
    beq rel:A9 t0 a0
    mv s4 a0
    call kind
    seqz a0 a0
    leave1
A9:
    li 0 a0
    leave1
", 6);

($cf, $ct) = find(\$t, 'cc/decl');
substr($t, $ct, 0) = fn('ltget', "
    # var entry a0: its table's address (ltab), 0 for a local in the frame
    la cc_vars t0
    sub t0 a0 t1
    srli 2 t1 t1
    la lt_tab t0
    add t0 t1 t1
    ld 0 t1 a0
    ret
", 6);

once(\$t, "  wa_tab:\n    reserve\n      32768\n",
    "  wa_tab:\n    reserve\n      32768\n  lt_tab:\n    reserve\n      32768\n"
    . "  lt_name:\n    dword\n      0\n  lt_nlen:\n    dword\n      0\n  lt_word:\n    dword\n      0\n", 'wa_tab');
once(\$t, "      msg_wide:\n", "      msg_ltab:\n        ascii\n          $msg\n      msg_wide:\n", 'msg_wide');
save();

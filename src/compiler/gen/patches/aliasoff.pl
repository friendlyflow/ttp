# aliasoff.pl: alias / target / n, a global of data at target's address and
# n bytes (the user's form, 2026-12-02: glibc's vtables.c has .set
# _IO_wfile_jumps, __io_vtables + 840, and csema writes _IO_wfile_jumps:
# alias __io_vtables 840). An alias of one child stays as it was: cfind
# goes on to its target, which a reference then is. For one of two
# children, cfind reaches the target (a library page's target is placed as
# for a plain alias; without one the name is unknown) and gives the alias
# itself. Its kind is data (2), as a global's. Its type (dtype) is the
# target's element where that is an array and n a multiple of the
# element's size, as C declares the name (const struct _IO_jump_t
# _IO_wfile_jumps; __io_vtables[] of them), the target's where n is 0; any
# other stops, naming the alias (the master's rule: no type guessed).
# Its address (gaddr in code, gval in items, gstore) is the target's and
# n (aliasaddr). cc's top level lays out no global for it, as for a
# plain alias, and checks its type there. Test: progs/caliasoff (+defs);
# caliasofffail1 and caliasofffail2 in ctime.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
my $msglen = length("ttpc: alias / target / n needs target an array and n a multiple of its element's size, or n 0: ");

# cfind: an alias of an offset is itself, its target reached
edit(\$t, 'cfind', asm(10, "
    li KW_alias t0
    bne rel:L11 t0 a0
") => asm(10, "
    li KW_alias t0
    bne rel:L11 t0 a0
    lbu NODE_children_len s4 t0
    li 3 t1
    beq rel:LOA t1 t0
"));
{
    my ($from, $to) = find(\$t, 'cfind');
    substr($t, $to, 0) = asm(8, "
LOA:
    ld NODE_children s4 t0
    ld 8 t0 a2
    ld NODE_content a2 a0
    lbu NODE_content_len a2 a1
    call cfind
    beqz LOA9 a0
    mv s4 a0
LOA9:
    leave1
");
}

# kind: an alias of an offset is data (2), as the global it names; a
# plain alias stays 3 (leafval gives its address)
edit(\$t, 'kind', asm(8, "
    li 3 t1
    li KW_alias t0
    beq rel:L22 t0 a0
") => asm(8, "
    li KW_alias t0
    xor t0 a0 t2
    seqz t2 t2
    lbu NODE_children_len s4 t3
    addi -3 t3 t3
    seqz t3 t3
    and t3 t2 t2
    li 3 t1
    xor t2 t1 t1
    beq rel:L22 t0 a0
"));

# cc's top level: an alias of an offset is no global of its own to lay
# out (kind 2 would place it), as a plain alias (kind 3) is not; its type
# is checked there (aliasdef), so a wrong one stops where it is defined
{
    my $old = asm(6, "
    call reserved
    mv s5 a0
    li 3 t0
    beq rel:L8 t0 a0
");
    my $new = asm(6, "
    call reserved
    mv s5 a0
    mv s4 a0
    call aliasdef
    bnez L8 a0
    mv s5 a0
    li 3 t0
    beq rel:L8 t0 a0
");
    once(\$t, $old, $new, 'cc');
}

# the address of a global (code, items, stores) through aliasaddr
for my $f (qw(gaddr gval gstore)) {
    my ($from, $to) = find(\$t, $f);
    my $body = substr($t, $from, $to - $from);
    my $n = ($body =~ s/^( +)call\n\1  label_addr\n/$1call\n$1  aliasaddr\n/mg);
    die "aliasoff: $f: no call of label_addr\n" unless $n;
    substr($t, $from, $to - $from) = $body;
}

# dtype: an alias of an offset has its target's type (its element's)
edit(\$t, 'dtype', "        enter5\n" => "        enter5\n" . asm(8, "
    mv a0 s4
    call alias3
    bnez LAT a0
    mv s4 a0
"));
{
    my ($from, $to) = find(\$t, 'dtype');
    substr($t, $to, 0) = asm(8, "
LAT:
    mv s4 a0
    call aliasty
    leave5
");
}

{
    my ($from, $to) = find(\$t, 'cc/stmts');
    substr($t, $to, 0) = fn('alias3', "
    # 1 where definition a0 is alias / target / n
    enter1
    mv a0 s4
    lbu NODE_children_len s4 t0
    li 3 t1
    bne rel:A30 t1 t0
    call defkw
    li KW_alias t0
    bne rel:A30 t0 a0
    li 1 a0
    leave1
A30:
    li 0 a0
    leave1
", 6) . fn('aliasaddr', "
    # label_addr of definition a0, an alias / target / n's the target's and n (0 while the target's is)
    enter2
    mv a0 s4
    call alias3
    bnez B1 a0
    mv s4 a0
    call label_addr
    leave2
B1:
    ld NODE_children s4 t0
    ld 8 t0 a2
    ld NODE_content a2 a0
    lbu NODE_content_len a2 a1
    call cfind
    beqz B9 a0
    call aliasaddr
    beqz B9 a0
    mv a0 s5
    ld NODE_children s4 t0
    ld 16 t0 a2
    ld NODE_content a2 a0
    lbu NODE_content_len a2 a1
    call parse_num
    add s5 a0 a0
B9:
    leave2
", 6) . fn('aliasty', "
    # the type of alias / target / n (a0): an array target's element, n a multiple of its size; the target's where n is 0; else it stops
    enter3
    mv a0 s4
    ld NODE_children s4 t0
    ld 8 t0 a2
    ld NODE_content a2 a0
    lbu NODE_content_len a2 a1
    call cfind
    call dtype
    mv a0 s5
    ld NODE_children s4 t0
    ld 16 t0 a2
    ld NODE_content a2 a0
    lbu NODE_content_len a2 a1
    call parse_num
    mv a0 s6
    mv s5 a0
    call isarray
    beqz C5 a0
    ld TY_base s5 s5
    mv s5 a0
    call tsize
    beqz C5 a0
    remu a0 s6 t0
    bnez C8 t0
    j C9
C5:
    beqz C9 s6
C8:
    mv s4 a0
    la msg_aliasoff a1
    li $msglen a2
    j diename
C9:
    mv s5 a0
    leave3
", 6) . fn('aliasdef', "
    # 1 where definition a0 is alias / target / n, whose type it checks (aliasty stops on a wrong one)
    enter1
    mv a0 s4
    call alias3
    beqz D9 a0
    mv s4 a0
    call aliasty
    li 1 a0
D9:
    leave1
", 6);
}
my $msg = "ttpc: alias / target / n needs target an array and n a multiple of its element's size, or n 0:";
once(\$t, "      msg_type:\n", "      msg_aliasoff:\n        ascii\n          $msg\\x20\n      msg_type:\n", 'msg_type');
save();

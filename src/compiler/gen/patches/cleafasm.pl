# cleafasm.pl: a leaf of C that names no C value stops the compile (fault
# 60, generic-O's two_paths, fts's FTSENT_FTS). leafval and constval hand a
# leaf they find nowhere else (no number, variable, register of the target,
# enum constant, C name, library section) to the assembler's eval_arg,
# whose constants of the shared page and the macros (SYS_exit ..., small
# functions that set a0 at compile time) and labels are values; but it
# also takes pc (the location counter), a host register's name (its value
# in the compiling ttpc) and a word declared with no body (the shared
# page's C words: ., if, ...: exec_call runs nothing and a0 is what an
# earlier call left). csema wrote fts's ((wrap *) x)->ctl)->cmp with a
# second . in the node, which ttpc took for an index: eval_arg's a0, 0 by
# chance, with -O the push slot (8, aarch64 16, arm 7): ctl[8].cmp, a wild
# call. Now cleafchk stops on those three (al_seqs' message, the leaf
# named): a label keeps its address, a constant its value. Tests: ctime's
# cleafdot, cleafpc (4 targets); progs/cdotcut (a . cut nested, 4 targets,
# -O); glibc's generic-O.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my $L10 = "        L10:\n          li\n            0\n            a0\n          mv\n            s4\n            a1\n          li\n            1\n            a2\n          call\n            eval_arg\n";
edit(\$t, 'cc/leafval', $L10 => "        L10:\n" . asm(10, "
    mv s4 a0
    call cleafchk
") . substr($L10, length "        L10:\n"));
my $L1 = "        L1:\n          li\n            0\n            a0\n          mv\n            s4\n            a1\n          li\n            1\n            a2\n          call\n            eval_arg\n";
edit(\$t, 'cc/constval', $L1 => "        L1:\n" . asm(10, "
    mv s4 a0
    call cleafchk
") . substr($L1, length "        L1:\n"));

# the message, after al_seqs' (allocasp.pl: one label in layer 2)
$t =~ /^  al_seqs:\n    ascii\n      (.*)\n/m or die "cleafasm: no al_seqs\n";
my $old = $1;
(my $dec = $old) =~ s/\\x([0-9a-f]{2})/chr hex $1/ge;
my $off = length $dec;
my $msg = 'ttpc: a leaf of C names no value (pc, a register of the host, a word with no body):\x20';
(my $mdec = $msg) =~ s/\\x([0-9a-f]{2})/chr hex $1/ge;
my $len = length $mdec;
once(\$t, "  al_seqs:\n    ascii\n      $old\n", "  al_seqs:\n    ascii\n      $old$msg\n", 'al_seqs');
$old =~ /\\x20$/ or die "cleafasm: al_seqs ends otherwise\n";

{
    my ($from, $to) = find(\$t, 'cc/wlist');
    substr($t, $to, 0) = fn('cleafchk', "
    # leafval's and constval's leaf a0, before eval_arg: pc, a host
    # register's name, or a function with no children that is no label stop
    # the compile (die_name, the leaf)
    enter2
    mv a0 s4
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    la str_pc a2
    li 2 a3
    call streq
    bnez CK8 a0
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    call find_label
    bnez CK9 a0
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    call find_reg_host
    bgez CK8 a0
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    call find_fn
    beqz CK9 a0
    lbu NODE_children_len a0 t0
    beqz CK8 t0
CK9:
    leave2
CK8:
    mv s4 a0
    la al_seqs a1
    li32 $off t0
    add t0 a1 a1
    li $len a2
    j diename
", 6);
}
save();

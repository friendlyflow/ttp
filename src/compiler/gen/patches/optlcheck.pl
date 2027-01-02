# optlcheck.pl: a check build of -O (lane S3), never in ttpc.ff: make
# check-Ol runs it on a copy (after opt*.pl, optcmp.pl, optimm.pl; it reads
# macros/<target>.ff.txt), the ttpc it makes compiling with -O as ttpc does,
# byte for byte, but stopping where L may be read with a value it would not
# have without -O.
#
#   optimm.pl's primitives of a constant (cc_addpi ... cc_j<cond>ni, and li
#   into L before cc_mul), optspf.pl's cc_spfpi (syncsp's li into L left
#   out) and optrf.pl's cc_raddpi (a cc_addpi of a local in a register) and
#   cc_j<cond>rr (L = r1 left out), optqi.pl's cc_stfp_p of a ++ in
#   place (the pop's address left out) leave L other than it was: each
#   one marks L poisoned (lck_p), and so does a label a cc_j<cond>pi or
#   cc_j<cond>ni jumps to (its target, in pass 2, lck_t). A primitive that
#   sets L clears it; one that reads L while it is poisoned stops ttpc with
#   the function's name (fnbody's node). Every primitive emitted (prim0's
#   Z9) is checked, outside compile time; each function starts with L as
#   its caller left it, not poisoned.
#
#   Which primitive reads or sets L comes from the macros of the four
#   targets (L is t0, r10, x9, r12): a macro reads it where on any target its
#   first use of L reads it, sets it where on every target that has it its
#   first use writes it, a push and pop of it not a use (x86_64: an operand
#   before the last is read, the last
#   too but for mov, lea, set, pop and the like; riscv64, aarch64 and arm:
#   the last is written, but for stores, compares and branches); cc_setreg,
#   cc_li_* with cc_l set it, cc_setreg of cc_l or L's register number
#   (lcknum) sets it, cc_getreg, cc_addreg, cc_subreg of it read it.
#
# A jump back to a label already passed is not followed (the conditions of
# -O jump forward). With -j the second pass's processes do not see each
# other's targets: check-Ol runs on one.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my %L = (riscv64 => qr/^t0$/, x86_64 => qr/^r10[dwb]?$/, aarch64 => qr/^[xw]9$/, arm => qr/^r12$/);
my (%rd, %wr, %has);
for my $k (qw(riscv64 x86_64 aarch64 arm)) {
    open my $h, '<', "macros/$k.ff.txt" or die "optlcheck: macros/$k.ff.txt: $!\n";
    my ($g, $m, @ins, %mac);
    while (<$h>) {
        chomp;
        if (/^(\S+):$/) { $g = $1; $m = undef; next }
        if (/^  (\S+):$/) { $m = ($g eq 'c' || $g eq 'opt') ? $1 : undef; $mac{$m} = [] if defined $m; next }
        next unless defined $m;
        if (/^    (\S+)$/) { push @{ $mac{$m} }, [$1] }
        elsif (/^      (\S+)$/ && @{ $mac{$m} }) { push @{ $mac{$m}[-1] }, $1 }
    }
    for my $m (keys %mac) {
        $has{$m}{$k} = 1;
        my ($first, $saved) = ('', 0);
        for my $i (@{ $mac{$m} }) {
            my ($op, @a) = @$i;
            next unless @a;
            my @l = grep { $a[$_] =~ $L{$k} } 0 .. $#a;
            # (a push of L and its pop keep it: x86_64's pushq r10 ... popq r10)
            if ($op =~ /^push/) { $saved = 1 if @l; next }
            if ($op =~ /^pop/ && $saved) { next }
            next unless @l;
            my $pure;
            if ($k eq 'x86_64') {
                # the last operand is the destination, read too but by these
                my $w = $op =~ /^(mov|lea|set|pop|cvt|movz|movs|bsf|bsr|popcnt|lzcnt|tzcnt)/ && $op !~ /\.mr|\.xr|\.pr/;
                if (grep { $_ < $#a } @l) { $first = 'r'; last }
                $first = $w ? 'w' : 'r'; last;
            } else {
                my $src = $op =~ /^(s[bhwd]|sd|str|stp|strb|strh|stur|cmp|cmn|tst|teq|cmpi|cmni|tsti|subs|adds|beq|bne|blt|bge|bltu|bgeu|cbz|cbnz|vstr|fs[wd]|stm)/
                    && !($op =~ /^(subs|adds)/ && $a[-1] ne 'xzr' && $a[-1] !~ $L{$k});
                if ($src || grep { $_ < $#a } @l) { $first = 'r'; last }
                $first = 'w'; last;
            }
        }
        $rd{$m}++ if $first eq 'r';
        $wr{$m}{$k} = 1 if $first eq 'w';
    }
}
my @readers = sort keys %rd;
my @setters = sort grep { my $m = $_; !$rd{$m} && !grep { !$wr{$m}{$_} } keys %{ $has{$m} } } keys %wr;
die "optlcheck: cc_add is not a reader\n" unless $rd{cc_add};
die "optlcheck: cc_pop is not a setter\n" unless grep { $_ eq 'cc_pop' } @setters;
print STDERR "optlcheck: readers @readers\noptlcheck: setters @setters\n" if $ENV{OPTLCHECK_LIST};
my $tab = sub { my @n = @_; my @l; my $s = ''; for (@n) { $s .= "$_\\x00"; if (length $s > 180) { push @l, $s; $s = '' } } push @l, $s . '\x00'; join '', map { "    ascii\n      $_\n" } @l };

# ---- the variables and the names (at the start of the top's layer 4, the variables' last one, which has room:
# layer 3, optc_s's, is full with them)
once(\$t, "\n4:\n", "\n4:\n" . join('', map { "  $_->[0]:\n    reserve\n      $_->[1]\n" }
    [lck_p => 8], [lck_pend => 8], [lck_fn => 8], [lck_tn => 8], [lck_t => 8 * 2000]), 'layer 4');
# (its lists in optx_tab, at offsets: layer 2 is full)
my @lt = ([lck_msg => "ttpc: -O check: L read where a constant fused into its operator left it other than it was, in:\\x20\\x00"],
    [lck_pw => $tab->(qw(cc_setreg cc_li_pos cc_li_neg cc_li_big cc_li_pos32 cc_li_neg32))],
    [lck_pr => $tab->(qw(cc_getreg cc_addreg cc_subreg))], [lck_lr => $tab->(qw(cc_l t0 r10 x9 r12))],
    [lck_wr => $tab->(@setters)], [lck_rd => $tab->(@readers)]);
my (%loff, $lo);
$lo = 0;
for (@lt) {
    $loff{$_->[0]} = $lo;
    my $v = $_->[1];
    $v = "    ascii\n      $v\n" unless $v =~ /^    ascii/;
    $_->[1] = $v;
    for my $l ($v =~ /^      (.*)$/mg) { (my $b = $l) =~ s/\\x[0-9a-f]{2}/X/g; $lo += length $b }
}
# (appended to optidx.pl's optx_tab, at its offset: layer 2 is full; a byte each escape of FF.pm's, \\ \n \xNN)
$t =~ /^  optx_tab:\n((?:    ascii\n      .*\n)+)/m or die "optlcheck: no optx_tab (optidx.pl first)\n";
my ($xend, $xoff) = ($+[1], 0);
for my $l ($1 =~ /^      (.*)$/mg) { next if $l eq '\e'; (my $b = $l) =~ s/\\(?:\\|n|x[0-9a-fA-F]{2})/X/g; $xoff += length $b }
substr($t, $xend, 0) = join('', map { $_->[1] } @lt);
my $xla = sub { my ($i, $o, $r) = @_; my $c = "${i}la optx_tab $r\n"; while ($o > 2000) { $c .= "${i}addi 2000 $r $r\n"; $o -= 2000 } "$c${i}addi $o $r $r" };
my $lla = sub { my $c = shift; $c =~ s/^(\s*)la (lck_(?:msg|pw|pr|lr|wr|rd)) (\S+)$/$xla->($1, $xoff + $loff{$2}, $3)/mge; $c };

# ---- optc: its fused primitives of a constant mark L (lck_pend, taken by lckprim)
my $pend = "    la lck_pend t0\n    li 1 t1\n    sd 0 t1 t0\n";
edit(\$t, 'optc', asm(8, "
    OIE:
    li 1 s5
    "), asm(8, "
    OIE:
    $pend
    li 1 s5
    "), asm(8, "
    OIB1:
    add t4 s4 s4
    "), asm(8, "
    OIB1:
    $pend
    add t4 s4 s4
    "), asm(10, "
    la optc_in t0
    sd 0 zero t0
    j OCE0
    "), asm(10, "
    la optc_in t0
    sd 0 zero t0
    $pend
    j OCE0
    "));

# ---- optd.pl's stage D, where it is: a fused primitive it holds keeps its
# mark (lck_dc, the one in hand; lck_dm, a bit each held; lck_dr, those being
# emitted) to its emission where it emits them as they were (optdf); at the
# pop, where L = V comes before them, they leave L as the pop did (what
# stage D holds neither reads nor writes L: optpush.pl's okv lists)
if ($t =~ /^      optd:$/m) {
    once(\$t, "  lck_p:\n", "  lck_dc:\n    reserve\n      8\n  lck_dm:\n    reserve\n      8\n  lck_dr:\n    reserve\n      8\n  lck_p:\n", 'lck_p');
    edit(\$t, 'optd', asm(8, "
    mv a5 s9
    "), asm(8, "
    mv a5 s9
    la lck_pend t0
    ld 0 t0 t1
    sd 0 zero t0
    la lck_dc t0
    sd 0 t1 t0
    "), asm(10, "
    mv s9 a5
    call optdem
    leave8
    ") . "        DH:\n", asm(10, "
    mv s9 a5
    la lck_dc t0
    ld 0 t0 t1
    la lck_pend t0
    sd 0 t1 t0
    call optdem
    leave8
    ") . "        DH:\n", asm(10, "
    sd 40 s9 t0
    leave8
    "), asm(10, "
    sd 40 s9 t0
    la optd_n t0
    ld 0 t0 t1
    addi -1 t1 t1
    la lck_dc t0
    ld 0 t0 t2
    sll t1 t2 t2
    la lck_dm t0
    ld 0 t0 t1
    or t2 t1 t1
    sd 0 t1 t0
    leave8
    "));
    # (at the pop, L is set before them, as the pop set it after them: their marks go)
    edit(\$t, 'optd', asm(10, "
    la opt_l a5
    call optdem
    call optdre
    "), asm(10, "
    la opt_l a5
    call optdem
    la lck_dm t0
    sd 0 zero t0
    call optdre
    "));
    edit(\$t, 'optdre', asm(8, "
    DR2:
    li 0 s6
    "), asm(8, "
    DR2:
    la lck_dm t0
    ld 0 t0 t1
    sd 0 zero t0
    la lck_dr t0
    sd 0 t1 t0
    li 0 s6
    "), asm(10, "
    ld 40 t0 a5
    call optdem
    "), asm(10, "
    ld 40 t0 a5
    la lck_dr t1
    ld 0 t1 t2
    andi 1 t2 t3
    srli 1 t2 t2
    sd 0 t2 t1
    la lck_pend t1
    sd 0 t3 t1
    call optdem
    "));
}

# ---- optrf.pl's fused primitive of a local in a register: the mark of the one it was (lck_dc: cc_raddpi a cc_addpi's), where it is
edit(\$t, 'optrem', asm(8, "
    addi -16 sp sp
    sd 0 ra sp
    "), asm(8, "
    addi -16 sp sp
    sd 0 ra sp
    la lck_dc t0
    ld 0 t0 t1
    la lck_pend t0
    sd 0 t1 t0
    ")) if $t =~ /^      optrem:$/m;
# (a cc_j<cond>rr: L not its r1, as after optimm.pl's branches, there and at its target)
edit(\$t, 'optrej', asm(8, "
    addi -16 sp sp
    sd 0 ra sp
    "), asm(8, "
    addi -16 sp sp
    sd 0 ra sp
    $pend
    ")) if $t =~ /^      optrej:$/m;

# ---- optqi.pl's ++ of a pair local in place leaves L other than the pop gave it: its cc_stfp_p marks L, where it is
edit(\$t, 'optq', asm(8, "
    QI9:
"), asm(8, "
    QI9:
    $pend
")) if $t =~ /^ +QI9:$/m;

# ---- prim0: optspf.pl's cc_spfpi marks L too (syncsp's li into L left out), where it is
edit(\$t, 'prim0', asm(10, "
    la opt_spfu t0
    ld 0 t0 t1
    beqz S9 t1
    sd 0 zero t0
    "), asm(10, "
    la opt_spfu t0
    ld 0 t0 t1
    beqz S9 t1
    sd 0 zero t0
    $pend
    ")) if $t =~ /^  opt_spfu:$/m;

# ---- prim0: each primitive emitted checked
edit(\$t, 'prim0', "        Z9:\n", "        Z9:\n" . asm(8, "
    addi -64 sp sp
    sd 0 ra sp
    sd 8 a0 sp
    sd 16 a1 sp
    sd 24 a2 sp
    sd 32 a3 sp
    sd 40 a4 sp
    sd 48 a5 sp
    call lckprim
    ld 0 sp ra
    ld 8 sp a0
    ld 16 sp a1
    ld 24 sp a2
    ld 32 sp a3
    ld 40 sp a4
    ld 48 sp a5
    addi 64 sp sp
"));

# ---- label: a target of a fused branch poisons L (pass 2)
edit(\$t, 'label', "        la\n          pass\n          t0\n", asm(8, "
    addi -48 sp sp
    sd 0 ra sp
    sd 8 a0 sp
    sd 16 a1 sp
    sd 24 t3 sp
    sd 32 t4 sp
    sd 40 t5 sp
    call lcklab
    ld 0 sp ra
    ld 8 sp a0
    ld 16 sp a1
    ld 24 sp t3
    ld 32 sp t4
    ld 40 sp t5
    addi 48 sp sp
") . "        la\n          pass\n          t0\n");

# ---- fnbody: the function's node, for the message; L as its caller left
# it (a variadic function's count of arguments on riscv64, t0), not poisoned
edit(\$t, 'fnbody', "        enter8\n        mv\n          a0\n          s4\n", "        enter8\n        mv\n          a0\n          s4\n" . asm(8, "
    la lck_fn t0
    sd 0 a0 t0
    la lck_p t0
    sd 0 zero t0
    la lck_tn t0
    sd 0 zero t0
"));

my $f = '';
$f .= fn('lckin', "
    enter2
    mv a0 s4
    mv a1 s5
    LI1:
    lbu 0 s5 t0
    beqz LI0 t0
    mv s4 a0
    mv s5 a2
    call cstreq
    bnez LI9 a0
    LI2:
    lbu 0 s5 t0
    addi 1 s5 s5
    bnez LI2 t0
    j LI1
    LI0:
    li 0 a0
    LI9:
    leave2
", 6);
$f .= fn('lcknum', "
    la targ_abi t0
    ld 0 t0 t0
    li 5 a0
    li 4 t1
    beq rel:LN9 t1 t0
    li 10 a0
    li 3 t1
    beq rel:LN9 t1 t0
    li 9 a0
    li 2 t1
    beq rel:LN9 t1 t0
    li 12 a0
    LN9:
    ret
", 6);
$f .= fn('lckprim', $lla->("
    enter8
    mv a0 s4
    mv a2 s6
    mv a5 s9
    mv a3 s7
    la opt_on t0
    ld 0 t0 t0
    beqz LK9 t0
    la ccs t0
    ld CC_jit t0 t0
    bnez LK9 t0
    la lck_p t0
    ld 0 t0 t0
    beqz LK2 t0
    mv s4 a0
    la lck_rd a1
    call lckin
    bnez LKD a0
    mv s4 a0
    la lck_pr a1
    call lckin
    beqz LK2 a0
    bnez LK1 s9
    call lcknum
    beq rel:LKD a0 s6
    j LK2
    LK1:
    mv s9 a0
    la lck_lr a1
    call lckin
    bnez LKD a0
    LK2:
    mv s4 a0
    la lck_wr a1
    call lckin
    bnez LK3 a0
    mv s4 a0
    la lck_pw a1
    call lckin
    beqz LK4 a0
    bnez LK5 s9
    call lcknum
    beq rel:LK3 a0 s6
    j LK4
    LK5:
    mv s9 a0
    la opt_l a2
    call cstreq
    beqz LK4 a0
    LK3:
    la lck_p t0
    sd 0 zero t0
    LK4:
    la lck_pend t0
    ld 0 t0 t1
    beqz LK9 t1
    sd 0 zero t0
    la lck_p t0
    li 1 t1
    sd 0 t1 t0
    lbu 3 s4 t0
    li 106 t1
    bne rel:LK9 t1 t0
    la pass t0
    ld 0 t0 t0
    li 1 t1
    beq rel:LK9 t1 t0
    la lck_tn t0
    ld 0 t0 t1
    li 2000 t2
    bge rel:LK9 t2 t1
    addi 1 t1 t2
    sd 0 t2 t0
    slli 3 t1 t1
    la lck_t t0
    add t1 t0 t0
    sd 0 s7 t0
    LK9:
    leave8
    LKD:
    la lck_msg a1
    li 95 a2
    la lck_fn t0
    ld 0 t0 t0
    ld NODE_content t0 a3
    lbu NODE_content_len t0 a4
    j die_name
"), 6);
$f .= fn('lcklab', "
    la pass t0
    ld 0 t0 t0
    li 1 t1
    beq rel:LB9 t1 t0
    la cur_pc t0
    ld 0 t0 t2
    la lck_tn t0
    ld 0 t0 t1
    LB1:
    beqz LB9 t1
    addi -1 t1 t1
    slli 3 t1 t3
    la lck_t t4
    add t3 t4 t4
    ld 0 t4 t5
    bltu rel:LB2 t2 t5
    bne rel:LB1 t2 t5
    la lck_p t3
    li 1 t5
    sd 0 t5 t3
    LB2:
    la lck_tn t0
    ld 0 t0 t3
    addi -1 t3 t3
    sd 0 t3 t0
    slli 3 t3 t3
    la lck_t t5
    add t3 t5 t5
    ld 0 t5 t5
    sd 0 t5 t4
    j LB1
    LB9:
    ret
", 6);
$f =~ s/^(      lckin:\n)/$1        comment\n          a0 1 when the name a0 is one of the list a1 (names, each ending in a 0 byte, a 0 byte after the last)\n/m;
$f =~ s/^(      lcknum:\n)/$1        comment\n          a0 L's register number on the target (targ_abi): riscv64 5 (t0), x86_64 10 (r10), aarch64 9 (x9), arm 12 (r12)\n/m;
$f =~ s/^(      lckprim:\n)/$1        comment\n          -O's check of L (optlcheck.pl), prim0's a0..a5 the primitive emitted: stops where it reads L poisoned (lck_p), clears it where it sets L, poisons it after a fused constant (lck_pend; a branch's target into lck_t, pass 2)\n/m;
$f =~ s/^(      lcklab:\n)/$1        comment\n          pass 2: the targets of fused branches at cur_pc or before it dropped (lck_t), L poisoned where one is cur_pc\n/m;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

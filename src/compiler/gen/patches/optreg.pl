# optreg.pl: -O, a function's most used scalar locals in callee-saved
# registers (lane S3, item 1: x86_64 rbx r12-r15, riscv64 s1-s7, aarch64
# x19-x25; arm none yet), after optcmp.pl and optimm.pl; run with
# T=macros/<target>.ff.txt for each target (then make refresh), then on
# ttpc.ff (in src/compiler: it reads macros/<target>.ff.txt).
#
#   Before a function's body (frame) orfn scans its tree (orwalk): each name
#   declared in it (name: with children) and how often a node names it; a
#   name whose address is taken (the node before & address, every name under
#   it if it is not a leaf), declared with va_list, or declared twice is
#   out; a function that names a register (xreg), calls one that returns
#   twice (rjname), or holds cleanup, cpuid, cmpxchg8b or cmpxchg16b gets
#   none. A name in the body that is a function in asm (find_fn: its first
#   child asm; c2ff's wrappers of glibc's asm statements keep no register,
#   cpuid's writes ebx) gives the registers its tree names (any width; cpuid:
#   rbx) to or_cm: those hold no local of this function, they are kept and
#   put back as the others are (an entry of or_regs with name 0), also in a
#   function that gets none, so that its callers' locals live through it.
#   (A function in asm called through a pointer is not seen: c2ff's
#   wrappers are only called by name.) The names used most get the other
#   registers of rbx, r12, r13, r14, r15 (or_regs): their
#   old values are kept in slots of the frame (CC_depth 8 more each, sp
#   synced, cc_rsave r off) and put back before the epilogue (cc_rrest).
#   declare binds the local of that declaration (orbind: its name is the
#   declaration node's text, not a temporary of the same letters) to its
#   register when its type is a scalar of 1, 2, 4 or 8 bytes or a pointer
#   (or_bt: its frame offset, the local, its name), while it is in scope
#   (its VAR below CC_nvars: after its block the C layer's pushes reuse the
#   slot, and its loads of them by FP are not the local).
#
#   Every primitive, before stage C (ormap): cc_ldfp_X off, cc_ldfm_X off and cc_ldfx_X off
#   of a bound local are cc_ldr_X r (V = r, extended as the load does),
#   cc_stfp_N off and cc_stfx_N off cc_str_N r (r = V's low N bits, zero
#   extended); li of its offset into V or L, then cc_addfp or cc_addfp_l, is
#   its address held as a symbol (or_v, or_l: no code; never syncsp's li,
#   opt_syn's name, sp = FP - depth), which cc_push and
#   cc_pop carry on a shadow stack (or_ss) and cc_setreg cc_l into L; a
#   cc_load_X through it is cc_ldr_X r, a cc_store_N through L cc_str_N r.
#   (the shadow stack holds each address with its depth below FP: cc_push
#   adds 8, cc_pop takes the slot at the depth, cc_drop and cc_spfp (sp = FP
#   + the li before it) cut it, cc_arg of a slot that holds one stops ttpc;
#   another primitive that moves sp makes the depth unknown, and stops ttpc
#   where it holds an address.) Anything else that reads such an address stops ttpc (a register local's
#   address used: the scan let it through); after a label V and L hold
#   none (what a statement left there), the depth is CC_depth, the shadow
#   stack cut to it.
#
# Not with -g or where the pass records frames (eh_rec: their CFI would not
# describe the registers saved), not inside compile time, not with ttpc's
# own convention (targ_abi 0). Each target's lists (orsel by targ_abi): its
# registers, the bytes of its push (the saves' room rounded to it: aarch64's
# sp stays 16-aligned), what of its macros reads or writes V and L and moves
# sp (from its macros/<target>.ff.txt), the names of its registers in asm. arm keeps no 8-byte local
# in a register (a pair there); r10 stays out (cc_call_l and cc_ctargs use it). The decisions depend only on the tree, the declarations'
# types, the primitives' names and frame offsets: pass 1 and pass 2 make the
# same. Without -O every byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my @tx = qw(i8 i16 i32 i64 u8 u16 u32 u64);
my @tn = qw(8 16 32 64);

# ---- the macros (each target's opt: group)
my %macros = (
    x86_64 => [{ i8 => 'movsbq r rax', i16 => 'movswq r rax', i32 => 'movslq r rax', i64 => 'movq r rax',
        u8 => 'movzbq r rax', u16 => 'movzwq r rax', u32 => 'movl r eax', u64 => 'movq r rax' },
        { 8 => 'movzbl al r', 16 => 'movzwl ax r', 32 => 'movl eax r', 64 => 'movq rax r' },
        "movq.mr r off rbp", "movq.m off rbp r"],
    riscv64 => [{ i8 => "slli 56 r a0\nsrai 56 a0 a0", i16 => "slli 48 r a0\nsrai 48 a0 a0", i32 => 'addiw 0 r a0', i64 => 'addi 0 r a0',
        u8 => 'andi 255 r a0', u16 => "slli 48 r a0\nsrli 48 a0 a0", u32 => "slli 32 r a0\nsrli 32 a0 a0", u64 => 'addi 0 r a0' },
        { 8 => 'andi 255 a0 r', 16 => "slli 48 a0 r\nsrli 48 r r", 32 => "slli 32 a0 r\nsrli 32 r r", 64 => 'addi 0 a0 r' },
        "sd off r s0", "ld off s0 r"],
    aarch64 => [{ i8 => 'sxtb r x0', i16 => 'sxth r x0', i32 => 'sxtw r x0', i64 => 'orr r xzr x0',
        u8 => 'uxtb r w0', u16 => 'uxth r w0', u32 => 'movw r w0', u64 => 'orr r xzr x0' },
        { 8 => 'uxtb w0 r', 16 => 'uxth w0 r', 32 => 'movw w0 r', 64 => 'orr x0 xzr r' },
        "stur off x29 r", "ldur off x29 r"],
    arm => [{ i8 => 'sxtb 0 r r0', i16 => 'sxth 0 r r0', i32 => 'mov r r0', i64 => 'mov r r0',
        u8 => 'uxtb 0 r r0', u16 => 'uxth 0 r r0', u32 => 'mov r r0', u64 => 'mov r r0' },
        { 8 => 'uxtb 0 r0 r', 16 => 'uxth 0 r0 r', 32 => 'mov r0 r', 64 => 'mov r0 r' },
        "str off r11 r", "ldr off r11 r"],
);
if ($tf =~ m{(?:^|/)(x86_64|riscv64|aarch64|arm)\.ff\.txt$}) {
    my ($ld, $st, $sv, $rs) = @{ $macros{$1} };
    my $m = '';
    $m .= fn("cc_ldr_$_", "r\n$ld->{$_}") for @tx;
    $m .= fn("cc_str_$_", "r\n$st->{$_}") for @tn;
    $m .= fn('cc_rsave', "r\noff\n$sv");
    $m .= fn('cc_rrest', "r\noff\n$rs");
    my $line = "    cc_ldr_X r, cc_str_N r (optreg.pl): V = register r as cc_load_X reads (extended), r = V's low N bits (zero extended): a local in a callee-saved register; cc_rsave r off, cc_rrest r off: r kept at FP + off and back.\n";
    $t =~ s/^(opt:\n  comment\n(?:    .*\n)+)/$1$line/m or die "optreg: no opt: group in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$m/m or die "optreg: no opt: group in $tf\n";
    save();
    exit;
}

# ---- each target (at most 7: a byte of bits below 128, ff's text is UTF-8): its registers for locals, the slot of a push, what reads and writes V and L by
# its macros (the first use of it: an operand before the last is read, the last read too for a
# store, compare or branch, else written; a push of it and its pop keep it; a call writes both; a
# macro of the group used as an instruction reads and writes them), what moves sp and by how much
my %tg = (
    x86_64 => { abi => 3, psz => 8, regs => [3, 12, 13, 14, 15], v => qr/^(rax|eax|ax|al|ah)$/, l => qr/^r10[dwb]?$/,
        names => [[qw(rbx ebx bx bl bh cpuid)], map { [ "r$_", "r${_}d", "r${_}w", "r${_}b" ] } 12 .. 15],
        call => qr/^call/, imp => qr/^(divq|idivq|divl|idivl|mulq|imulq\.1|cqo|cdq|cltq|cwtl|syscall|rep|repe|repne|stos[bwlq]|movs[bwlq]|scas[bwlq]|cmpxchg\S*)$/ },
    riscv64 => { abi => 4, psz => 8, regs => [9, 18 .. 23], v => qr/^a0$/, l => qr/^t0$/,
        names => [ map { [ "s$_->[0]", "x$_->[1]" ] } [1, 9], map { [$_, $_ + 16] } 2 .. 7 ],
        call => qr/^call$/, imp => qr/^ecall$/ },
    aarch64 => { abi => 2, psz => 16, regs => [19 .. 25], v => qr/^[xw]0$/, l => qr/^[xw]9$/,
        names => [ map { [ "x$_", "w$_" ] } 19 .. 25 ],
        call => qr/^(bl|blr)$/, imp => qr/^svc$/ },
    # (arm: a local in a register is a word, never a pair, and so is an address: V is r0 and L r12 for what
    # optreg.pl follows, not r1 and lr, their pairs' high halves; lr is X too: cc_addx, cc_mulx read no L)
    arm => { abi => 1, psz => 4, regs => [4 .. 9], v => qr/^r0$/, l => qr/^(r12|ip)$/, vbits => 1, lbits => 0x1000,
        names => [ map { ["r$_"] } 4 .. 9 ],
        call => qr/^(bl|blx)$/, imp => qr/^svc$/ },
);
my $store = qr/^(s[bhwd]|fs[wd]|str\S*|stur\S*|stp\S*|stl\S*|stx\S*|stm\S*|vstr\S*|vst\S*|vpush)$/;
my $test = qr/^(b|b\.\S+|beq|bne|blt|bge|bltu|bgeu|beqz|bnez|bltz|bgez|blez|bgtz|cbz|cbnz|tbz|tbnz|cmp\S*|cmn\S*|tst\S*|teq\S*|fcmp\S*|vcmp\S*|j|jr|ret|bx|cmpi|cmni|bcc|bcs|bhi|bls|bgt|ble|bmi|bpl|bvs|bvc|bhs|blo)$/;
my %per;
for my $tn (sort keys %tg) {
    my $T = $tg{$tn};
    my (%vr, %vw, %lr, %lw, %spk, %spd);
    open my $h, '<', "macros/$tn.ff.txt" or die "optreg: macros/$tn.ff.txt: $!\n";
    my ($g, $m, %mac);
    while (<$h>) {
        chomp;
        if (/^(\S+):$/) { $g = $1; $m = undef; next }
        if (/^  (\S+):$/) { $m = ($g eq 'c' || $g eq 'opt') ? $1 : undef; $mac{$m} = [] if defined $m; next }
        next unless defined $m;
        if (/^    (\S+)$/) { push @{ $mac{$m} }, [$1] } elsif (/^      (\S+)$/ && @{ $mac{$m} }) { push @{ $mac{$m}[-1] }, $1 }
    }
    close $h;
    for my $m (keys %mac) {
        for my $r ([$T->{v}, \%vr, \%vw, $T->{vbits}], [$T->{l}, \%lr, \%lw, $T->{lbits}]) {
            my ($re, $rd, $wr, $bits) = @$r;
            my $saved = 0;
            for my $i (@{ $mac{$m} }) {
                my ($op, @a) = @$i;
                next if $op eq 'comment';
                my @l = grep { $a[$_] =~ $re } 0 .. $#a;
                # (arm's push and pop of a mask of registers)
                if ($tn eq 'arm' && $op =~ /^(push|pop)$/ && @a == 1 && $a[0] =~ /^(0x[0-9a-f]+|\d+)$/) {
                    my $k = oct($a[0] =~ /^0x/ ? $a[0] : $a[0] + 0) & $bits;
                    if ($op eq 'push') { $saved = 1 if $k; next }
                    next unless $k;
                    if ($saved) { next } else { $wr->{$m} = 1; last }
                }
                if ($tn eq 'x86_64' && $op =~ /^push/) { $saved = 1 if @l; next }
                if ($tn ne 'x86_64' && $op =~ /^(str\.pre|sd)$/ && @l && $l[-1] == $#a && grep({ $_ eq 'sp' } @a)) { $saved = 1; next }
                next if $tn eq 'x86_64' && $op =~ /^pop/ && $saved;
                next if $tn ne 'x86_64' && $op =~ /^(ldr\.post|ld)$/ && @l && $saved && grep({ $_ eq 'sp' } @a);
                # (a call writes V and L; what it passes went to the argument registers by cc_arg and
                # cc_toarg before it, checked there: V before a call is what a push left, no argument)
                # (riscv64's jal and jalr call only where they link ra: jal 12 zero, cc_li_big's, jumps)
                if (!@l && ($op =~ $T->{call} || ($tn eq 'riscv64' && $op =~ /^jalr?$/ && $a[-1] eq 'ra'))) { $wr->{$m} = 1; last }
                # (an instruction that reads V without naming it: div, syscall, ecall, svc, ...)
                if (!@l && $rd == \%vr && $op =~ $T->{imp}) { $rd->{$m} = 1; last }
                # (a macro of the group as an instruction or an operand, cc_argreg i: V read, as it may be
                # either (V is the first argument's register); L is no argument's)
                if ($tn ne 'x86_64' && ($mac{$op} || grep { $mac{$_} } @a)) { if ($rd == \%vr) { $rd->{$m} = 1; last } next }
                next unless @l;
                if ($tn eq 'x86_64') {
                    my $w = $op =~ /^(mov|lea|set|pop|cvt|bsf|bsr|popcnt|lzcnt|tzcnt)/ && $op !~ /\.mr|\.xr|\.pr/;
                    if (grep { $_ < $#a } @l) { $rd->{$m} = 1 } elsif ($w) { $wr->{$m} = 1 } else { $rd->{$m} = 1 }
                } else {
                    my $nd = $op =~ /^(ldp|ldnp|ldrd|ldp\.\S+|umull|smull|umlal|smlal)$/ ? 2 : 1;
                    # (movk, movt and the like keep the rest of the register; a conditional one may keep all of it)
                    if ($op =~ $store || $op =~ $test || $op =~ $T->{call} || $op =~ /^(movk\S*|movt\S*|bfi|bfxil|bfm|ins\S*)$|\.if|^cond/ || grep { $_ < @a - $nd } @l) { $rd->{$m} = 1 } else { $wr->{$m} = 1 }
                }
                last;
            }
        }
        # what moves sp: bytes, else unknown
        my ($net, $unk) = (0, 0);
        for my $i (@{ $mac{$m} }) {
            my ($op, @a) = @$i;
            next if $op eq 'comment';
            if ($tn eq 'x86_64') {
                if ($op =~ /^push/) { $net += 8 } elsif ($op =~ /^pop/) { $net -= 8 }
                elsif ($op =~ /^(leave|enter|ret\S*)$/) { $unk = 1 }
                elsif (@a == 2 && $a[-1] eq 'rsp' && $op =~ /^(add|sub)q\.i8?$/ && $a[0] =~ /^\d+$/) { $net += ($op =~ /^sub/ ? 1 : -1) * $a[0] }
                elsif (@a && $a[-1] eq 'rsp' && $op !~ /\.(mr|mi|mi8|xr|xi|xi8|m1|mcl)$/ && !($op =~ /\.m$/ && @a == 2)) { $unk = 1 }
                next;
            }
            # (arm's push and pop of a mask of registers name no sp: 4 bytes a register)
            if ($tn eq 'arm' && $op =~ /^(push|pop)$/) {
                if (@a == 1 && $a[0] =~ /^(0x[0-9a-f]+|\d+)$/) { my $k = oct($a[0] =~ /^0x/ ? $a[0] : $a[0] + 0); my $c = 0; while ($k) { $c += $k & 1; $k >>= 1 } $net += ($op eq 'push' ? 4 : -4) * $c } else { $unk = 1 }
                next;
            }
            my $sp = grep { $_ eq 'sp' } @a;
            next unless $sp;
            if ($op =~ /^(str|stp|ldr|ldp)\.(pre|post)$/ && $a[0] =~ /^-?\d+$/ && $a[1] eq 'sp') { $net -= $a[0] }
            elsif ($tn eq 'riscv64' && $op eq 'addi' && $a[0] =~ /^-?\d+$/ && $a[1] eq 'sp' && $a[2] eq 'sp') { $net -= $a[0] }
            elsif ($tn eq 'arm' && $op =~ /^(addi|subi)$/ && @a == 4 && $a[0] eq '0' && $a[1] =~ /^\d+$/ && $a[2] eq 'sp' && $a[3] eq 'sp') { $net += ($op eq 'subi' ? 1 : -1) * $a[1] }
            elsif ($op =~ $store || ($a[-1] ne 'sp' && $op !~ /^(ldm\S*|stm\S*)$/)) { }
            else { $unk = 1 }
        }
        if ($unk) { $spk{$m} = 1 } elsif ($net) { die "optreg: $tn $m moves sp by $net, not by fours\n" if $net % 4; $spd{$m} = $net / 4 }
    }
    delete @spk{qw(cc_push cc_pop cc_drop cc_spfp cc_arg cc_call cc_calll cc_call_l)};
    delete @spd{qw(cc_push cc_pop cc_drop cc_spfp cc_arg)};
    for (keys %spd) { die "optreg: $tn $_ moves sp by more than the list holds\n" if abs $spd{$_} > 60 }
    my @spd = sort keys %spd;
    my $P = $per{$tn} = { spd => \@spd, spdv => join('', map { sprintf '\\x%02x', 64 + $spd{$_} } @spd),
        vw => [sort grep { !$vr{$_} } keys %vw], vr => [sort keys %vr], lw => [sort grep { !$lr{$_} } keys %lw], lr => [sort keys %lr], spk => [sort keys %spk] };
    die "optreg: $tn cc_global writes V\n" unless grep { $_ eq 'cc_global' } @{ $P->{vw} };
    die "optreg: $tn cc_add reads V and L\n" unless $vr{cc_add} && $lr{cc_add};
    print STDERR "optreg $tn: V read @{$P->{vr}}\nV written @{$P->{vw}}\nL read @{$P->{lr}}\nL written @{$P->{lw}}\nsp @{$P->{spk}}\nsp by @spd ($P->{spdv})\n" if $ENV{OPTREG_LIST};
}
my $list = sub { my $s = join('', map { "$_\\x00" } @_) . '\x00'; my @l; while (length $s > 200) { $s =~ s/^(.{150,200}?\\x00)//s or die; push @l, $1 } push @l, $s; join '', map { "    ascii\n      $_\n" } @l };

# ---- the variables
once(\$t, "  optc_s:\n    reserve\n      8\n", "  optc_s:\n    reserve\n      8\n" . join('', map { "  $_->[0]:\n    reserve\n      $_->[1]\n" }
    [or_on => 8], [or_bad => 8], [or_n => 8], [or_tab => 48 * 512], [or_k => 8], [or_regs => 24 * 8], [or_bn => 8], [or_bt => 32 * 8],
    [or_sv => 8 * 8], [or_v => 8], [or_l => 8], [or_sn => 8], [or_ss => 16 * 128], [or_dep => 8], [or_lv => 8], [or_pk => 8], [or_pr => 8], [or_pb => 48], [or_fn => 8], [or_ring => 24 * 32], [or_ri => 8], [or_stmt => 8], [or_cm => 8], [or_nr => 8], [or_psz => 8], (map { ["or_p$_" => 8] } qw(rnum cmr cmb spdv vw vr spd lw spk lr))), 'optc_s');

# ---- the names (one label, or_names, its lists at offsets: layer 2 is full)
my @nt = (
    [or_badw => 'cleanup\x00cpuid\x00cmpxchg8b\x00cmpxchg16b\x00cmpxchg8b.m\x00cmpxchg16b.m\x00\x00'],
    [or_valist => 'va_list\x00array\x00vector\x00struct\x00union\x00\x00'],
    [or_ldr => join('', map { "cc_ldr_$_" . ('\x00' x (12 - length "cc_ldr_$_")) } @tx)],
    [or_str => join('', map { "cc_str_$_" . ('\x00' x (12 - length "cc_str_$_")) } @tn)],
    [or_rsv => 'cc_rsave\x00'], [or_rrs => 'cc_rrest\x00'],
    [or_bit => '\x01\x02\x04\x08\x10\x20\x40'], [or_asmw => 'asm\x00\x00'], [or_vdot => '...\x00\x00'], [or_vaops => 'va_start\x00va_arg\x00va_end\x00va_copy\x00\x00'],
    [or_li => 'cc_li_pos\x00cc_li_neg\x00cc_li_big\x00\x00'], [or_sysarg => 'cc_sysarg\x00'],
    [or_msg => 'ttpc: -O: the address of a local in a register is used, in:\x20\x00'], [or_pm => 'ttpc: -O: the last primitives:\x20\x00'], [or_sm => '\x0attpc: -O: the statement:\x20\x00'], [or_sp => '\x20\x00'], [or_lp => '(\x00'], [or_rp => ')\x00'], [or_nl => '\x0a\x00'], [or_ps => '\x0attpc: -O: in pass\x20\x00'],
    (map { my $tn = $_; my $T = $tg{$tn}; my $P = $per{$tn}; my $a = $T->{abi};
        my @n = map { my $i = $_; map { [$_, $i] } @{ $T->{names}[$i] } } 0 .. $#{ $T->{names} };
        (["or_rnum_$a" => join('', map { sprintf '\\x%02x', $_ } @{ $T->{regs} })],
         ["or_cmr_$a" => join('', map { "$_->[0]\\x00" } @n) . '\\x00'], ["or_cmb_$a" => join('', map { sprintf '\\x%02x', 1 << $_->[1] } @n)],
         ["or_spdv_$a" => $P->{spdv} eq '' ? '\\x40' : $P->{spdv}], map { ["or_${_}_$a" => undef, $P->{$_}] } qw(vw vr spd lw spk lr)) } sort keys %tg));
my %noff; my $no = 0;
my $nt = '';
for (@nt) {
    my $v = defined $_->[1] ? "    ascii\n      $_->[1]\n" : $list->(@{ $_->[2] });
    $noff{$_->[0]} = $no;
    for my $l ($v =~ /^      (.*)$/mg) { (my $b = $l) =~ s/\\x[0-9a-f]{2}/X/g; $no += length $b }
    $nt .= $v;
}

once(\$t, "  optc_nm:\n", "  or_names:\n$nt  optc_nm:\n", 'optc_nm');
# (an offset past 2047 by addi of 2000 at most each)
my $adds = sub { my ($i, $o, $r) = @_; my $c = ''; while ($o > 2000) { $c .= "${i}addi 2000 $r $r\n"; $o -= 2000 } "$c${i}addi $o $r $r" };
# (a list of the target's: its address from or_p<list>, set by orsel)
my $la = sub { my $c = shift; $c =~ s/^(\s*)la or_(rnum|cmr|cmb|spdv|vw|vr|spd|lw|spk|lr) (\S+)$/$1la or_p$2 $3\n$1ld 0 $3 $3/mg;
    $c =~ s/^(\s*)la (or_\w+) (\S+)$/exists $noff{$2} ? "$1la or_names $3\n" . $adds->($1, $noff{$2}, $3) : $&/mge; $c };
(my $msglen = '-O: the address of a local in a register is used, in: ') =~ s/^/ttpc: /;

# ---- optsync's list again, with the new macros
{
    my (%all, %kill, %body);
    for my $k (qw(riscv64 x86_64 aarch64 arm)) {
        open my $h, '<', "macros/$k.ff.txt" or die "optreg: macros/$k.ff.txt: $!\n";
        my ($g, $m, $op, $last);
        my $done = sub {
            $kill{$m}++ if defined $op && $op =~ /^(jal|jalr)$/ && ($last // '') ne 'zero';
            $op = $last = undef;
        };
        while (<$h>) {
            if (/^(\S+):$/) { $done->() if defined $m; $g = $1; $m = undef; next }
            if (/^  (\S+):$/) { $done->() if defined $m; $m = "$k $1"; $all{$1}++ if $g eq 'c' || $g eq 'opt'; next }
            next unless defined $m;
            if (/^( +)(\S+)$/) {
                my ($i, $w) = (length $1, $2);
                if ($i == 4) { $done->(); $op = $w } elsif ($i == 6) { $last = $w }
                $kill{$m}++ if $w =~ /^(sp|rsp|esp|wsp)$/
                    || ($i == 4 && $w =~ /^(push\S*|pop\S*|call\S*|leave|enter|ret|retr|bl|blr|blx|svc|ecall|syscall|stm\S*|ldm\S*)$/);
                push @{ $body{$m} }, $w;
            }
        }
        $done->() if defined $m;
    }
    for (my $more = 1; $more;) {
        $more = 0;
        for my $m (keys %body) {
            next if $kill{$m};
            my ($k) = split ' ', $m;
            if (grep { $kill{"$k $_"} } @{ $body{$m} }) { $kill{$m}++; $more = 1 }
        }
    }
    my %dead = map { (split ' ')[1] => 1 } keys %kill;
    my @keep = sort grep { !$dead{$_} } keys %all;
    die "optreg: cc_ldr_i64 not in the macros (T=macros/x86_64.ff.txt first)\n" unless grep { $_ eq 'cc_ldr_i64' } @keep;
    sub h { my $h = 0; $h = ($h * 31 + ord) & 0xffffffff for split //, $_[0]; $h & 511 }
    my (@slot, $blob, $off) = ((0) x 512);
    $blob = "\\x00"; $off = 1;
    for my $n (@keep) {
        my $i = h($n);
        $i = ($i + 1) & 511 while $slot[$i];
        $slot[$i] = $off;
        $blob .= "$n\\x00"; $off += length($n) + 1;
    }
    die "optreg: the names are past 32 KiB\n" if $off > 32767;
    my $tab = '';
    for my $d (0 .. 127) {
        my $v = join "", map { sprintf "%04x", $slot[4 * $d + 3 - $_] } 0 .. 3;
        $tab .= "    dword\n      0x$v\n";
    }
    my @nm;
    while (length $blob > 200) { $blob =~ s/^(.{180,200}?\\x00)//s or $blob =~ s/^(.{200})//s; push @nm, $1 }
    push @nm, $blob if length $blob;
    my $nm = join '', map { "    ascii\n      $_\n" } @nm;
    $t =~ s/^  opt_spnm:\n.*?^  opt_spht:\n(?:    dword\n      0x[0-9a-f]+\n){128}/  opt_spnm:\n$nm  align\n    8\n  opt_spht:\n$tab/ms or die "optreg: optsync's table\n";
}

# ---- prim0: ormap first where a function has registers (not stage C's own)
edit(\$t, 'prim0', asm(8, "
    bnez ZQ t0
    j optc
    ZQ:
"), asm(8, "
    bnez ZQ t0
    la or_on t0
    ld 0 t0 t0
    beqz ZR t0
    j ormap
    ZR:
    j optc
    ZQ:
"));
$t =~ s/^(      prim0:\n        comment\n)/$1          with -O a function's locals in registers first (ormap, optreg.pl), then stage C\n/m or die;

# ---- F0 (optflush): ormap's held li before stage C's
edit(\$t, 'opt', "          call\n            EJ\n          call\n            optcf\n", "          call\n            EJ\n          call\n            ormf\n          call\n            optcf\n");

# ---- each pass and generic's compile: none held; each pass no function's registers
my $n = ($t =~ s/^( {6}| {8})(la\n\1  optc_s\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n)/$1 . $2 . join('', map { "$1la\n$1  $_\n$1  t0\n$1sd\n$1  0\n$1  zero\n$1  t0\n" } (length $1 == 8 ? qw(or_pk or_v or_l or_sn) : qw(or_on or_pk or_v or_l or_sn or_bn or_k)))/mge);
$n == 2 or die "optreg: the resets: $n\n";

# ---- frame: the scan and the saves before the body, the restores before the epilogue
edit(\$t, 'frame', "        jalr\n          0\n          s5\n          ra\n", asm(8, "
    mv s4 a0
    call orfn
    mv s4 a0
") . "        jalr\n          0\n          s5\n          ra\n",
    "        la\n          cc_epilogue\n          a1\n", asm(8, "
    call orend
    mv s4 a0
") . "        la\n          cc_epilogue\n          a1\n");
$t =~ s/^(      frame:\n)/$1        comment\n          with -O orfn before the body (its locals in registers, optreg.pl), orend before the epilogue\n/m or die "optreg: frame\n";

# ---- declare: a local of a chosen name bound to its register
{
    my ($from, $to) = find(\$t, 'declare');
    my $e = substr($t, $from, $to - $from);
    $e =~ s/^(( +)leave3\n)\z/$2call\n$2  orbind\n$1/m or die "optreg: declare's end\n";
    $e =~ s/^(      declare:\n)/$1        comment\n          with -O a local of a name orfn chose bound to its register (orbind, optreg.pl)\n/m;
    substr($t, $from, $to - $from) = $e;
}

# ---- dbgstmt (each statement): its node, for ordie's message
edit(\$t, 'dbgstmt', "    li\n      0\n      a1\n", asm(4, "
    la or_stmt t0
    sd 0 a0 t0
") . "    li\n      0\n      a1\n");

# ---- label: what V and L held is not known after it; the depth is the
# C layer's (CC_depth: every way into a label has its sp there, the way that
# falls into it may be dead after a jump), the shadow stack cut to it; not in compile time's JIT, which pass 1
# alone may run inside a function: orfn and orend there leave its state
edit(\$t, 'label', "        la\n          pass\n          t0\n", asm(8, "
    la or_on t0
    ld 0 t0 t0
    beqz ORL9 t0
    la ccs t0
    ld CC_jit t0 t1
    bnez ORL9 t1
    ld CC_depth t0 t1
    la or_dep t0
    sd 0 t1 t0
    la or_v t0
    sd 0 zero t0
    la or_l t0
    sd 0 zero t0
    ORL1:
    la or_sn t0
    ld 0 t0 t2
    beqz ORL9 t2
    addi -1 t2 t3
    slli 4 t3 t3
    la or_ss t4
    add t3 t4 t4
    ld 0 t4 t4
    bge rel:ORL9 t4 t1
    addi -1 t2 t2
    sd 0 t2 t0
    j ORL1
    ORL9:
") . "        la\n          pass\n          t0\n");

my $f = '';
# a0 node, a1 content length 0 when none: the entry of or_tab for its name (a0 ptr, a1 len), made if new; 0 when full
$f .= fn('orname', "
    enter3
    mv a0 s4
    mv a1 s5
    la or_n t0
    ld 0 t0 s6
    la or_tab t1
    NM1:
    beqz NM5 s6
    ld 8 t1 t2
    bne rel:NM4 t2 s5
    ld 0 t1 t3
    li 0 t4
    NM2:
    beq rel:NM3 t4 s5
    add t4 t3 t5
    lbu 0 t5 t5
    add t4 s4 t6
    lbu 0 t6 t6
    bne rel:NM4 t6 t5
    addi 1 t4 t4
    j NM2
    NM3:
    mv t1 a0
    leave3
    NM4:
    addi 48 t1 t1
    addi -1 s6 s6
    j NM1
    NM5:
    la or_n t0
    ld 0 t0 t2
    li 512 t3
    bge rel:NM9 t3 t2
    addi 1 t2 t3
    sd 0 t3 t0
    sd 0 s4 t1
    sd 8 s5 t1
    sd 16 zero t1
    sd 24 zero t1
    sd 32 zero t1
    mv t1 a0
    leave3
    NM9:
    li 0 a0
    leave3
", 6);
# a0 node: a name's entry (orname of its content), 0 when it is no name (not a letter or _ first)
$f .= fn('ornode', "
    ld NODE_content a0 t0
    lbu NODE_content_len a0 a1
    li 0 a2
    beqz ND9 a1
    lbu 0 t0 t1
    li 95 t2
    beq rel:ND1 t2 t1
    li 32 t2
    or t2 t1 t1
    addi -97 t1 t1
    li 26 t2
    bgeu rel:ND9 t2 t1
    ND1:
    mv t0 a0
    j orname
    ND9:
    li 0 a0
    ret
", 6);
# a0 node: every name in it (and under it) address-taken
$f .= fn('ormark', "
    enter3
    mv a0 s4
    call ornode
    beqz MK1 a0
    lbu 24 a0 t0
    li 1 t1
    or t1 t0 t0
    sb 24 t0 a0
    MK1:
    lbu NODE_children_len s4 s5
    ld NODE_children s4 s6
    MK2:
    beqz MK9 s5
    ld 0 s6 a0
    call ormark
    addi 8 s6 s6
    addi -1 s5 s5
    j MK2
    MK9:
    leave3
", 6);
# a0 node (a child, not & address): a function excluded where it must be, a declaration or a use counted
$f .= fn('orone', $la->("
    enter2
    mv a0 s4
    la or_vdot a1
    call lookup
    bltz OV1 a0
    la targ_abi t0
    ld 0 t0 t0
    li 3 t1
    bne rel:OBAD t1 t0
    OV1:
    mv s4 a0
    la or_vaops a1
    call lookup
    bltz OV2 a0
    la targ_abi t0
    ld 0 t0 t0
    li 3 t1
    beq rel:OV2 t1 t0
    mv s4 a0
    call ormark
    leave2
    OV2:
    mv s4 a0
    call xreg
    bgez OBAD a0
    mv s4 a0
    call rjname
    bgez OBAD a0
    mv s4 a0
    la or_badw a1
    call lookup
    bgez OBAD a0
    ld NODE_content s4 t0
    lbu NODE_content_len s4 t1
    li 2 t2
    blt rel:O2 t2 t1
    lbu NODE_children_len s4 t2
    beqz O2 t2
    add t1 t0 t2
    lbu -1 t2 t2
    li 58 t3
    bne rel:O2 t3 t2
    mv t0 a0
    addi -1 t1 a1
    call orname
    beqz O9 a0
    mv a0 s5
    lbu 25 a0 t1
    addi 1 t1 t1
    sb 25 t1 a0
    ld NODE_content s4 t1
    sd 32 t1 a0
    ld NODE_children s4 t0
    lbu NODE_children_len s4 s4
    O1:
    beqz O9 s4
    ld 0 t0 a0
    addi -16 sp sp
    sd 0 t0 sp
    la or_valist a1
    call lookup
    ld 0 sp t0
    addi 16 sp sp
    bltz O11 a0
    lbu 24 s5 t1
    li 1 t2
    or t2 t1 t1
    sb 24 t1 s5
    j O9
    O11:
    addi 8 t0 t0
    addi -1 s4 s4
    j O1
    O2:
    mv s4 a0
    call orcall
    mv s4 a0
    call ornode
    beqz O9 a0
    ld 16 a0 t1
    addi 1 t1 t1
    sd 16 t1 a0
    O9:
    leave2
    OBAD:
    la or_bad t0
    li 1 t1
    sd 0 t1 t0
    leave2
"), 6);
# the target's lists (or_p<list>), the slot of its push (or_psz) and how many registers it gives locals (or_nr, 0 for none)
{
    my $c = "    la targ_abi t0\n    ld 0 t0 t0\n";
    $c .= "    li $tg{$_}{abi} t1\n    beq rel:OS$tg{$_}{abi} t1 t0\n" for sort keys %tg;
    $c .= "    la or_nr t2\n    sd 0 zero t2\n    ret\n";
    for my $tn (sort keys %tg) {
        my $T = $tg{$tn};
        $c .= "    OS$T->{abi}:\n";
        $c .= "    la or_${_}_$T->{abi} t1\n    la or_p$_ t2\n    sd 0 t1 t2\n" for qw(rnum cmr cmb spdv vw vr spd lw spk lr);
        $c .= "    li $T->{psz} t1\n    la or_psz t2\n    sd 0 t1 t2\n    li " . scalar(@{ $T->{regs} }) . " t1\n    la or_nr t2\n    sd 0 t1 t2\n    ret\n";
    }
    $f .= fn('orsel', $la->($c), 6);
}
# a0 node (a use): where its name is a function in asm (find_fn), the callee-saved registers its tree names into or_cm
$f .= fn('orcall', $la->("
    enter2
    mv a0 s4
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    beqz OC9 a1
    lbu 0 a0 t1
    li 95 t2
    beq rel:OC1 t2 t1
    li 32 t2
    or t2 t1 t1
    addi -97 t1 t1
    li 26 t2
    bgeu rel:OC9 t2 t1
    OC1:
    call find_fn
    beqz OC9 a0
    mv a0 s5
    lbu NODE_children_len s5 t0
    beqz OC9 t0
    ld NODE_children s5 t0
    ld 0 t0 a0
    la or_asmw a1
    call lookup
    bltz OC9 a0
    mv s5 a0
    call orasm
    la or_cm t0
    ld 0 t0 t1
    or a0 t1 t1
    sd 0 t1 t0
    OC9:
    leave2
"), 6);
# a0 node: the callee-saved registers of or_rnum (bits 1 2 4 8 16) it and its tree name (any width; cpuid: rbx)
$f .= fn('orasm', $la->("
    enter5
    mv a0 s4
    li 0 s7
    la or_cmr a1
    call lookup
    bltz AS1 a0
    la or_cmb t0
    add a0 t0 t0
    lbu 0 t0 s7
    AS1:
    lbu NODE_children_len s4 s5
    ld NODE_children s4 s6
    AS2:
    beqz AS9 s5
    ld 0 s6 a0
    call orasm
    or a0 s7 s7
    addi 8 s6 s6
    addi -1 s5 s5
    j AS2
    AS9:
    mv s7 a0
    leave5
"), 6);
# a0 node: its children classified (orone), the node before & address marked (ormark), each walked
$f .= fn('orwalk', "
    enter5
    mv a0 s4
    lbu NODE_children_len s4 s5
    ld NODE_children s4 s6
    li 0 s7
    W1:
    beqz W9 s5
    ld 0 s6 s8
    mv s8 a0
    call kwof
    li KW_address t0
    bne rel:W2 t0 a0
    beqz W3 s7
    mv s7 a0
    call ormark
    j W3
    W2:
    mv s8 a0
    call orone
    W3:
    lbu NODE_children_len s8 t0
    beqz W4 t0
    mv s8 a0
    call orwalk
    W4:
    mv s8 s7
    addi 8 s6 s6
    addi -1 s5 s5
    j W1
    W9:
    leave5
", 6);
# a0 the function's node: with -O (x86_64, not in compile time, not with -g or frames recorded) the scan, the 5 names, the saves
$f .= fn('orfn', $la->("
    la ccs t0
    ld CC_jit t0 t0
    beqz FJ t0
    ret
    FJ:
    enter5
    mv a0 s4
    la or_on t0
    sd 0 zero t0
    la or_bn t0
    sd 0 zero t0
    la or_k t0
    sd 0 zero t0
    la or_sn t0
    sd 0 zero t0
    la or_v t0
    sd 0 zero t0
    la or_l t0
    sd 0 zero t0
    la or_pk t0
    sd 0 zero t0
    la or_dep t0
    sd 0 zero t0
    la or_cm t0
    sd 0 zero t0
    la opt_on t0
    ld 0 t0 t0
    beqz F9 t0
    la ccs t0
    ld CC_jit t0 t0
    bnez F9 t0
    la dbg_on t0
    ld 0 t0 t0
    bnez F9 t0
    la eh_rec t0
    ld 0 t0 t0
    bnez F9 t0
    la targ_abi t0
    ld 0 t0 t0
    beqz F9 t0
    call orsel
    la or_nr t0
    ld 0 t0 t0
    beqz F9 t0
    la or_fn t0
    sd 0 s4 t0
    la or_n t0
    sd 0 zero t0
    la or_bad t0
    sd 0 zero t0
    mv s4 a0
    call orwalk
    li 0 s5
    li 0 s8
    la or_bad t0
    ld 0 t0 t0
    bnez FP0 t0
    F1:
    la or_nr t0
    ld 0 t0 t0
    beq rel:FP0 t0 s8
    la or_cm t0
    ld 0 t0 t0
    la or_bit t1
    add s8 t1 t1
    lbu 0 t1 t1
    and t1 t0 t0
    beqz F10 t0
    addi 1 s8 s8
    j F1
    F10:
    li 0 s6
    li 0 s7
    la or_tab t1
    la or_n t0
    ld 0 t0 t2
    F2:
    beqz F4 t2
    lbu 25 t1 t3
    li 1 t4
    bne rel:F3 t4 t3
    lbu 24 t1 t3
    andi 3 t3 t3
    bnez F3 t3
    ld 16 t1 t3
    bge rel:F3 t3 s7
    mv t3 s7
    mv t1 s6
    F3:
    addi 48 t1 t1
    addi -1 t2 t2
    j F2
    F4:
    beqz FP0 s6
    lbu 24 s6 t3
    li 2 t4
    or t4 t3 t3
    sb 24 t3 s6
    li 24 t0
    mul t0 s5 t0
    la or_regs t1
    add t0 t1 t1
    ld 32 s6 t2
    sd 0 t2 t1
    ld 8 s6 t2
    sd 8 t2 t1
    la or_rnum t2
    add s8 t2 t2
    lbu 0 t2 t2
    sd 16 t2 t1
    addi 1 s5 s5
    addi 1 s8 s8
    j F1
    FP0:
    li 0 s8
    FP1:
    la or_nr t0
    ld 0 t0 t0
    beq rel:F5 t0 s8
    la or_cm t0
    ld 0 t0 t0
    la or_bit t1
    add s8 t1 t1
    lbu 0 t1 t1
    and t1 t0 t0
    beqz FP2 t0
    li 24 t0
    mul t0 s5 t0
    la or_regs t1
    add t0 t1 t1
    sd 0 zero t1
    sd 8 zero t1
    la or_rnum t2
    add s8 t2 t2
    lbu 0 t2 t2
    sd 16 t2 t1
    addi 1 s5 s5
    FP2:
    addi 1 s8 s8
    j FP1
    F5:
    beqz F9 s5
    la or_k t0
    sd 0 s5 t0
    la or_on t0
    li 1 t1
    sd 0 t1 t0
    la ccs t0
    ld CC_depth t0 s6
    slli 3 s5 t1
    la or_psz t2
    ld 0 t2 t2
    add t2 t1 t1
    addi -1 t1 t1
    sub t2 zero t3
    and t3 t1 t1
    add t1 s6 t1
    sd CC_depth t1 t0
    call syncsp
    li 0 s7
    F6:
    beq rel:F9 s7 s5
    addi 8 s6 s6
    slli 3 s7 t0
    la or_sv t1
    add t0 t1 t1
    sub s6 zero t2
    sd 0 t2 t1
    li 24 t0
    mul t0 s7 t0
    la or_regs t1
    add t0 t1 t1
    la or_rsv a0
    li 2 a1
    ld 16 t1 a2
    sub s6 zero a3
    li 0 a5
    call prim
    addi 1 s7 s7
    j F6
    F9:
    leave5
"), 6);
# before the epilogue: the registers back (cc_rrest), no registers after it
$f .= fn('orend', $la->("
    la ccs t0
    ld CC_jit t0 t0
    beqz EJ0 t0
    ret
    EJ0:
    enter2
    la or_on t0
    ld 0 t0 t0
    beqz E9 t0
    la or_k t0
    ld 0 t0 s4
    li 0 s5
    E1:
    beq rel:E8 s5 s4
    li 24 t0
    mul t0 s5 t0
    la or_regs t1
    add t0 t1 t1
    slli 3 s5 t0
    la or_sv t2
    add t0 t2 t2
    la or_rrs a0
    li 2 a1
    ld 16 t1 a2
    ld 0 t2 a3
    li 0 a5
    call prim
    addi 1 s5 s5
    j E1
    E8:
    call optflush
    la or_on t0
    sd 0 zero t0
    la or_bn t0
    sd 0 zero t0
    E9:
    leave2
"), 6);
# end of declare, a0 the local: bound to its register where its name is one of or_regs and its type a scalar or a pointer
$f .= fn('orbind', "
    la or_on t0
    ld 0 t0 t0
    beqz BI1 t0
    la ccs t0
    ld CC_jit t0 t0
    beqz BI0 t0
    BI1:
    ret
    BI0:
    addi -112 sp sp
    sd 0 a1 sp
    sd 8 a2 sp
    sd 16 a3 sp
    sd 24 a4 sp
    sd 32 a5 sp
    sd 40 t0 sp
    sd 48 t1 sp
    sd 56 t2 sp
    sd 64 t3 sp
    sd 72 t4 sp
    sd 80 t5 sp
    sd 88 t6 sp
    sd 96 ra sp
    call BIN
    ld 0 sp a1
    ld 8 sp a2
    ld 16 sp a3
    ld 24 sp a4
    ld 32 sp a5
    ld 40 sp t0
    ld 48 sp t1
    ld 56 sp t2
    ld 64 sp t3
    ld 72 sp t4
    ld 80 sp t5
    ld 88 sp t6
    ld 96 sp ra
    addi 112 sp sp
    ret
    BIN:
    enter3
    mv a0 s4
    ld VAR_name s4 t0
    ld VAR_len s4 t1
    la or_k t2
    ld 0 t2 s5
    la or_regs s6
    B1:
    beqz B9 s5
    ld 0 s6 t2
    beq rel:B3 t2 t0
    B4:
    addi 24 s6 s6
    addi -1 s5 s5
    j B1
    B3:
    ld VAR_type s4 t0
    lui TY_REC t1
    bgeu rel:B5 t1 t0
    li 1 t1
    beq rel:B6 t1 t0
    li 2 t1
    beq rel:B6 t1 t0
    li 4 t1
    beq rel:B6 t1 t0
    li 8 t1
    beq rel:B7 t1 t0
    li 17 t1
    beq rel:B6 t1 t0
    li 18 t1
    beq rel:B6 t1 t0
    li 20 t1
    beq rel:B6 t1 t0
    li 24 t1
    beq rel:B7 t1 t0
    li 65 t1
    beq rel:B6 t1 t0
    j B9
    B7:
    la targ_abi t1
    ld 0 t1 t1
    li 1 t2
    beq rel:B9 t2 t1
    j B6
    B5:
    ld TY_kind t0 t1
    li TY_ADDRESS t2
    bne rel:B9 t2 t1
    B6:
    mv s4 a0
    call waget
    bnez B9 a0
    la or_bn t0
    ld 0 t0 t1
    li 8 t2
    bge rel:B9 t2 t1
    addi 1 t1 t2
    sd 0 t2 t0
    slli 5 t1 t1
    la or_bt t0
    add t1 t0 t0
    ld VAR_off s4 t1
    sub t1 zero t1
    sd 0 t1 t0
    sd 8 s4 t0
    ld VAR_name s4 t1
    sd 16 t1 t0
    ld 16 s6 t1
    sd 24 t1 t0
    B9:
    mv s4 a0
    leave3
", 6);
# a0 a frame offset (as li and ldfp have it): a0 the register of the bound local there (still that local), else -1
$f .= fn('orreg', "
    la or_bn t0
    ld 0 t0 t1
    la or_bt t2
    G1:
    beqz G9 t1
    ld 0 t2 t3
    bne rel:G2 t3 a0
    ld 8 t2 t4
    ld VAR_off t4 t5
    sub t5 zero t5
    bne rel:G2 t5 a0
    ld VAR_name t4 t5
    ld 16 t2 t6
    bne rel:G2 t6 t5
    la ccs t5
    ld CC_nvars t5 t5
    li VAR_sz t6
    mul t6 t5 t5
    la cc_vars t6
    add t6 t5 t5
    bgeu rel:G2 t5 t4
    ld 24 t2 a0
    ret
    G2:
    addi 32 t2 t2
    addi -1 t1 t1
    j G1
    G9:
    li -1 a0
    ret
", 6);
# a0 name, a1 a list (names each ending in a 0 byte, a 0 byte after the last), a2 its stride (0: by their lengths): a0 the index, -1 when none
$f .= fn('orin', "
    enter5
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s8
    li 0 s7
    I1:
    beqz I0 s8
    beq rel:I8 s8 s7
    I0:
    lbu 0 s5 t0
    beqz I8 t0
    mv s4 a0
    mv s5 a2
    call cstreq
    bnez I9 a0
    addi 1 s7 s7
    beqz I2 s6
    add s6 s5 s5
    j I1
    I2:
    lbu 0 s5 t0
    addi 1 s5 s5
    bnez I2 t0
    j I1
    I8:
    li -1 s7
    I9:
    mv s7 a0
    leave5
", 6);
# ormap's die: the function's name
$f .= fn('orput', "
    addi -16 sp sp
    sd 0 ra sp
    sd 8 a0 sp
    call strlen
    mv a0 a2
    ld 8 sp a1
    li STDERR a0
    li SYS_write a7
    ecall
    ld 0 sp ra
    addi 16 sp sp
    ret
", 6);
$f .= fn('orputn', "
    ld NODE_content a0 a1
    lbu NODE_content_len a0 a2
    li STDERR a0
    li SYS_write a7
    ecall
    ret
", 6);
$f .= fn('ornum', "
    addi -48 sp sp
    sd 0 ra sp
    addi 8 sp a1
    call itoa
    mv a0 a2
    addi 8 sp a1
    li STDERR a0
    li SYS_write a7
    ecall
    ld 0 sp ra
    addi 48 sp sp
    ret
", 6);
$f .= fn('ordie', $la->("
    la or_pm a0
    call orput
    li 32 s4
    DI1:
    beqz DI2 s4
    la or_ri t1
    ld 0 t1 t2
    sub s4 t2 t2
    andi 31 t2 t2
    li 24 t3
    mul t3 t2 t2
    la or_ring t0
    add t2 t0 s5
    ld 0 s5 a0
    beqz DI3 a0
    call orput
    la or_lp a0
    call orput
    ld 8 s5 a0
    call ornum
    la or_sp a0
    call orput
    ld 16 s5 a0
    call ornum
    la or_rp a0
    call orput
    la or_sp a0
    call orput
    DI3:
    addi -1 s4 s4
    j DI1
    DI2:
    la or_sm a0
    call orput
    la or_stmt t0
    ld 0 t0 s4
    beqz DI8 s4
    mv s4 a0
    call orputn
    la or_lp a0
    call orput
    lbu NODE_children_len s4 s5
    ld NODE_children s4 s6
    DI4:
    beqz DI5 s5
    ld 0 s6 a0
    call orputn
    la or_sp a0
    call orput
    addi 8 s6 s6
    addi -1 s5 s5
    j DI4
    DI5:
    la or_rp a0
    call orput
    DI8:
    la or_ps a0
    call orput
    la pass t0
    ld 0 t0 a0
    call ornum
    la or_nl a0
    call orput
    la or_msg a1
    li " . length($msglen) . " a2
    la or_fn t0
    ld 0 t0 t0
    ld NODE_content t0 a3
    lbu NODE_content_len t0 a4
    j die_name
"), 6);
# optflush: ormap's held li out (into stage C)
$f .= fn('ormf', "
    la or_pk t0
    ld 0 t0 t1
    bnez MF1 t1
    ret
    MF1:
    sd 0 zero t0
    la or_v t0
    li 1 t2
    beq rel:MF2 t2 t1
    la or_l t0
    MF2:
    sd 0 zero t0
    addi -16 sp sp
    sd 0 ra sp
    la or_pb t0
    ld 0 t0 a0
    ld 8 t0 a1
    ld 16 t0 a2
    ld 24 t0 a3
    ld 32 t0 a4
    ld 40 t0 a5
    call optc
    ld 0 sp ra
    addi 16 sp sp
    ret
", 6);
# prim0's a0..a5 where the function has registers: the locals' loads and stores by their registers, their addresses as symbols, then stage C
$f .= fn('ormap', $la->("
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    mv a4 s8
    mv a5 s9
    la or_ri t1
    ld 0 t1 t2
    andi 31 t2 t3
    li 24 t4
    mul t4 t3 t3
    la or_ring t0
    add t3 t0 t0
    sd 0 a0 t0
    sd 8 a2 t0
    sd 16 a3 t0
    addi 1 t2 t2
    sd 0 t2 t1
    la or_pk t0
    ld 0 t0 t1
    beqz RM1 t1
    li 1 t2
    bne rel:RM0 t2 t1
    mv s4 a0
    la opt_addfp a2
    call cstreq
    beqz RMF a0
    la or_pr t0
    ld 0 t0 t1
    la or_v t0
    sd 0 t1 t0
    la or_pk t0
    sd 0 zero t0
    leave8
    RM0:
    mv s4 a0
    la opt_addfpl a2
    call cstreq
    beqz RMF a0
    la or_pr t0
    ld 0 t0 t1
    la or_l t0
    sd 0 t1 t0
    la or_pk t0
    sd 0 zero t0
    leave8
    RMF:
    call ormf
    RM1:
    mv s4 a0
    la opt_fps a1
    li 12 a2
    li 12 a3
    call orin
    bgez RLD a0
    mv s4 a0
    la opt_fms a1
    li 12 a2
    li 12 a3
    call orin
    bgez RLD a0
    mv s4 a0
    la opt_fxs a1
    li 12 a2
    li 12 a3
    call orin
    bltz RM2 a0
    RLD:
    mv a0 s10
    mv s6 a0
    call orreg
    bltz RM2 a0
    mv a0 s11
    la or_v t0
    sd 0 zero t0
    li 8 t0
    bge rel:RST t0 s10
    li 12 t0
    mul t0 s10 t0
    la or_ldr s4
    add t0 s4 s4
    j ROUT
    RST:
    addi -8 s10 t0
    li 12 t1
    mul t1 t0 t0
    la or_str s4
    add t0 s4 s4
    ROUT:
    li 1 s5
    mv s11 s6
    li 0 s9
    j REMIT
    RM2:
    beqz RM3 s9
    li 2 t0
    bne rel:RM3 t0 s5
    mv s9 a0
    la opt_l a2
    call cstreq
    beqz RM20 a0
    la or_lv t0
    sd 0 s6 t0
    RM20:
    la opt_syn t0
    sub t0 s4 t1
    li 30 t2
    bltu rel:RM3 t2 t1
    mv s4 a0
    la or_li a1
    li 0 a2
    li 0 a3
    call orin
    bltz RM3 a0
    mv s6 a0
    call orreg
    bltz RM3 a0
    addi 1 a0 s11
    mv s9 a0
    la opt_v a2
    call cstreq
    li 1 s10
    bnez RM21 a0
    mv s9 a0
    la opt_l a2
    call cstreq
    li 2 s10
    beqz RM3 a0
    RM21:
    la or_pk t0
    sd 0 s10 t0
    la or_pr t0
    sd 0 s11 t0
    la or_pb t0
    sd 0 s4 t0
    sd 8 s5 t0
    sd 16 s6 t0
    sd 24 s7 t0
    sd 32 s8 t0
    sd 40 s9 t0
    la opt_held t0
    li 1 t1
    sd 0 t1 t0
    leave8
    RM3:
    la or_v t0
    ld 0 t0 s10
    beqz RM5 s10
    mv s4 a0
    la opt_lds a1
    li 12 a2
    li 8 a3
    call orin
    bltz RM31 a0
    li 12 t0
    mul t0 a0 t0
    la or_ldr s4
    add t0 s4 s4
    li 1 s5
    addi -1 s10 s6
    li 0 s9
    la or_v t0
    sd 0 zero t0
    j REMIT
    RM31:
    mv s4 a0
    la opt_push a2
    call cstreq
    bnez RM5 a0
    beqz RM32 s9
    mv s4 a0
    la opt_setreg a2
    call cstreq
    beqz RM32 a0
    mv s9 a0
    la opt_l a2
    call cstreq
    beqz RM32 a0
    la or_l t0
    sd 0 s10 t0
    j REMIT
    RM32:
    mv s4 a0
    la or_vw a1
    li 0 a2
    li 0 a3
    call orin
    bgez RM33 a0
    beqz RM34 s9
    mv s9 a0
    la opt_v a2
    call cstreq
    bnez RM33 a0
    RM34:
    mv s4 a0
    la or_vr a1
    li 0 a2
    li 0 a3
    call orin
    bgez RDIE a0
    j RM5
    RM33:
    la or_v t0
    sd 0 zero t0
    RM5:
    la or_l t0
    ld 0 t0 s10
    beqz RM7 s10
    mv s4 a0
    la opt_sts a1
    li 12 a2
    li 4 a3
    call orin
    bltz RM51 a0
    li 12 t0
    mul t0 a0 t0
    la or_str s4
    add t0 s4 s4
    li 1 s5
    addi -1 s10 s6
    li 0 s9
    j REMIT
    RM51:
    mv s4 a0
    la opt_pop a2
    call cstreq
    bnez RM7 a0
    mv s4 a0
    la or_lw a1
    li 0 a2
    li 0 a3
    call orin
    bgez RM52 a0
    beqz RM53 s9
    mv s9 a0
    la opt_l a2
    call cstreq
    bnez RM52 a0
    RM53:
    mv s4 a0
    la or_lr a1
    li 0 a2
    li 0 a3
    call orin
    bgez RDIE a0
    j RM7
    RM52:
    la or_l t0
    sd 0 zero t0
    RM7:
    mv s4 a0
    la opt_push a2
    call cstreq
    beqz RM71 a0
    la or_dep t0
    ld 0 t0 t1
    bltz RM70 t1
    la or_psz t3
    ld 0 t3 t3
    add t3 t1 t1
    sd 0 t1 t0
    la or_v t3
    ld 0 t3 t3
    beqz REMIT t3
    la or_sn t0
    ld 0 t0 t2
    li 127 t4
    bge rel:RDIE t4 t2
    addi 1 t2 t4
    sd 0 t4 t0
    slli 4 t2 t2
    la or_ss t4
    add t2 t4 t4
    sd 0 t1 t4
    sd 8 t3 t4
    j REMIT
    RM70:
    la or_v t3
    ld 0 t3 t3
    bnez RDIE t3
    j REMIT
    RM71:
    mv s4 a0
    la opt_pop a2
    call cstreq
    beqz RM72 a0
    la or_dep t0
    ld 0 t0 t1
    li 0 t5
    bltz RM713 t1
    call RMTOP
    beq rel:RM711 t1 t2
    li 0 t5
    j RM712
    RM711:
    la or_sn t0
    ld 0 t0 t2
    addi -1 t2 t2
    sd 0 t2 t0
    RM712:
    la or_dep t0
    ld 0 t0 t1
    la or_psz t2
    ld 0 t2 t2
    sub t2 t1 t1
    sd 0 t1 t0
    RM713:
    la or_l t0
    sd 0 t5 t0
    j REMIT
    RM72:
    mv s4 a0
    la opt_drop a2
    call cstreq
    beqz RM73 a0
    la or_dep t0
    ld 0 t0 t1
    bltz REMIT t1
    sub s6 t1 t1
    sd 0 t1 t0
    call RMCUT
    j REMIT
    RM73:
    mv s4 a0
    la opt_arg a2
    call cstreq
    bnez RM730 a0
    mv s4 a0
    la or_sysarg a2
    call cstreq
    beqz RM74 a0
    RM730:
    la or_dep t0
    ld 0 t0 t1
    bltz REMIT t1
    sub s7 t1 t1
    la or_sn t0
    ld 0 t0 t2
    la or_ss t3
    RM731:
    beqz REMIT t2
    ld 0 t3 t4
    beq rel:RDIE t4 t1
    addi 16 t3 t3
    addi -1 t2 t2
    j RM731
    RM74:
    mv s4 a0
    la cc_sp_s0_t0 a2
    addi 1 a2 a2
    call cstreq
    beqz RM75 a0
    la or_lv t0
    ld 0 t0 t1
    sub t1 zero t1
    la or_dep t0
    sd 0 t1 t0
    call RMCUT
    j REMIT
    RM75:
    mv s4 a0
    la or_spd a1
    li 0 a2
    li 0 a3
    call orin
    bltz RM76X a0
    la or_spdv t1
    add a0 t1 t1
    lbu 0 t1 t1
    addi -64 t1 t1
    slli 2 t1 t1
    la or_dep t0
    ld 0 t0 t2
    bltz REMIT t2
    add t1 t2 t2
    sd 0 t2 t0
    bltz REMIT t1
    la or_sn t0
    ld 0 t0 t3
    beqz REMIT t3
    addi -1 t3 t3
    slli 4 t3 t3
    la or_ss t4
    add t3 t4 t4
    ld 0 t4 t4
    blt rel:RDIE t4 t2
    j REMIT
    RM76X:
    mv s4 a0
    la or_spk a1
    li 0 a2
    li 0 a3
    call orin
    bltz REMIT a0
    la or_sn t0
    ld 0 t0 t1
    bnez RDIE t1
    la or_dep t0
    li -1 t1
    sd 0 t1 t0
    j REMIT
    RMTOP:
    la or_sn t0
    ld 0 t0 t2
    li -1 t4
    beqz RT9 t2
    addi -1 t2 t2
    slli 4 t2 t2
    la or_ss t4
    add t2 t4 t4
    ld 8 t4 t5
    ld 0 t4 t4
    RT9:
    mv t4 t2
    ret
    RMCUT:
    la or_dep t0
    ld 0 t0 t1
    RC1:
    la or_sn t0
    ld 0 t0 t2
    beqz RC9 t2
    addi -1 t2 t3
    slli 4 t3 t3
    la or_ss t4
    add t3 t4 t4
    ld 0 t4 t4
    bge rel:RC9 t4 t1
    addi -1 t2 t2
    sd 0 t2 t0
    j RC1
    RC9:
    ret
    REMIT:
    mv s4 a0
    mv s5 a1
    mv s6 a2
    mv s7 a3
    mv s8 a4
    mv s9 a5
    call optc
    leave8
    RDIE:
    la pass t0
    ld 0 t0 t0
    li 1 t1
    beq rel:REMIT t1 t0
    j ordie
"), 6);
my %cmt = (orname => 'a0 a1 a name: its entry of or_tab (its name, length, uses; 24: 1 address taken, 2 chosen; 25: its declarations; 32: its declaration\'s text), made if new; 0 when full',
    ornode => 'a0 node: its name\'s entry (orname), 0 when it is no name (no letter or _ first)',
    ormark => 'a0 node: every name in it and under it address-taken (or_tab)',
    orone => 'a0 a node of the function: va_*\'s names address-taken (not x86_64); or_bad at ... (variadic; not x86_64), a register, a fn returning twice, cleanup, cpuid, cmpxchg8b(16b); else a declaration (va_list, array, vector, struct, union: out) or a use counted',
    orsel => 'the target\'s lists of optreg.pl (or_p<list>), the bytes of its push (or_psz), how many registers it gives locals (or_nr: 0 none)',
    orcall => 'a0 a node that uses a name: where the name is a function in asm (find_fn: its first child asm), the callee-saved registers its tree names (orasm) into or_cm',
    orasm => 'a0 node: the bits (1 the first of or_rnum, 2 the second, ...) of the registers it and its tree name, any width (x86_64 cpuid: rbx)',
    orwalk => 'a0 node: its children classified (orone), the one before & address marked (ormark), each walked',
    orfn => 'a0 a function\'s node, before its body (-O, an ABI, no -g, frames, JIT): its names used most, declared once, not address-taken, in or_rnum\'s registers no asm it names has (or_cm; those kept, name 0) (or_regs); old values in slots (or_sv); or_on if any',
    orend => 'before the epilogue: the registers of orfn back from their slots, none after',
    orbind => 'a0 a local declared (every register kept), not in compile time: bound to its register (or_bt) where it is the declaration orfn chose (its name\'s address: not a temporary of the C layer) and a scalar of 1 2 4 8 bytes or a pointer',
    orreg => 'a0 a frame offset: the register of the local bound there (still it, by its name, and in scope: its VAR below CC_nvars; after its block the slot holds the C layer\'s pushes), else -1',
    orin => 'a0 name, a1 list of names, a2 their stride or 0 (each its 0 byte), a3 their count or 0 (a 0 byte after the last): a0 its index, -1 when none',
    ordie => 'ttpc stops: a local in a register had its address used; first the last 32 primitives ormap saw (or_ring, two arguments each) and the statement (or_stmt, its children), then the function (or_fn)',
    orput => 'a0 a string (to its 0 byte) to stderr', ornum => 'a0 a number in decimal to stderr', orputn => 'a0 a node: its text to stderr', ormf => 'with optflush: the li ormap holds (or_pb) into stage C, V or L no address then',
    ormap => 'prim0\'s a0..a5 where the function has locals in registers: their loads and stores by the registers (cc_ldr_X, cc_str_N), their addresses as symbols (or_v, or_l, the shadow stack or_ss), then stage C (optc)');
$f =~ s/^(      (\w+):\n)/$1 . ($cmt{$2} ? "        comment\n          $cmt{$2}\n" : '')/mge;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

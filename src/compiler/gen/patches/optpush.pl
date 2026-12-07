# optpush.pl: -O, a push and its pop left out where nothing between them
# needs the slot (lane S3, item 5), after optidx.pl and optloop.pl; run on
# ttpc.ff (in src/compiler: it reads macros/<target>.ff.txt).
#
#   The C layer keeps an operand on the stack while it works out the next:
#   cc_push, ..., cc_pop (into L). opt.pl's stage A makes push, a few
#   primitives of V, pop into L = V before them, but before ormap, which
#   makes a local in a register a cc_ldr: x = y + z of such locals still
#   pushed. And the address of a local in a register (a symbol of ormap's,
#   no value: x = ..., x++, x += ...) was pushed and popped for nothing.
#   With -O stage C (optc, first) holds a cc_push (optsync.pl's opt_spv, sp
#   before it, in optp_v: the slot is below it; 2^62 where it is not known),
#   then the primitives after it (optp_buf), up to its pop:
#     the push of a symbol (or_on and or_v, optreg.pl: its pop gives L the
#       symbol, no value): up to 32 primitives, pushes and pops of their own
#       among them (optp_d, each with what it pushes, as ormap had it
#       then: optp_fm when it goes through again); its pop comes: the push
#       and the pop are left out, the primitives held go through stage C
#       again (optpre);
#     the push of a value: up to 8 primitives that neither read nor write L
#       nor push; its pop comes: cc_setreg cc_l (L = V, as the pop would
#       give it) and the primitives held go through stage C.
#   A primitive is held only where it can do without the slot: it is in the
#   group c: or opt: of every target that has it, there neither jumps,
#   branches, calls nor returns, nor names sp, nor names fp (but the loads
#   and stores of a local at fp + off, cc_ldfp_* cc_stfp_* cc_ldfx_* ...,
#   whose off is at or above what sp was before the push: a local, not the
#   slot or a later one, which the C layer may read by fp), nor uses a macro
#   that does (optp_ok, optp_fp, optp_nl: the names of the four targets').
#   Anything else, a label (optflush, optcf), or too many, emits the push
#   as it was and the primitives held through stage C (optpf), then itself.
#   What sp is, is then as the code has it: the push and pop left out move
#   it by nothing (optsync and optspk see the code).
#
# The decisions depend only on the primitives' names and arguments, what sp
# is (opt_spv) and ormap's symbols, the same in both passes. Not inside
# compile time (stage C is not run there). Without -O every byte is as
# before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
# (optidx.pl's table optx_tab, the last room of layer 2: what a later patch adds is appended there, at its offset)
sub xtab_add {
    my ($asc) = @_;
    $t =~ /^  optx_tab:\n((?:    ascii\n      .*\n)+)/m or die "no optx_tab (optidx.pl first)\n";
    my ($end, $body) = ($+[1], $1);
    my $off = 0;
    # (a byte each escape of FF.pm's: \\ \n \xNN; \e is none)
    for my $l ($body =~ /^      (.*)$/mg) { next if $l eq '\e'; (my $b = $l) =~ s/\\(?:\\|n|x[0-9a-fA-F]{2})/X/g; $off += length $b }
    substr($t, $end, 0) = $asc;
    $off;
}
my $xadds = sub { my ($i, $o, $r) = @_; my $c = "${i}la optx_tab $r\n"; while ($o > 2000) { $c .= "${i}addi 2000 $r $r\n"; $o -= 2000 } "$c${i}addi $o $r $r" };

# ---- the lists, from the macros of the four targets
my %tg = (
    x86_64 => { fp => qr/^(rbp|ebp)$/, sp => qr/^(rsp|esp)$/, l => qr/^r10[dwb]?$/,
        ctl => qr/^(j\S*|call\S*|ret\S*|syscall|sysenter|int\S*|ud2|hlt|leave|enter|loop\S*)$/ },
    riscv64 => { fp => qr/^(s0|fp|x8)$/, sp => qr/^(sp|x2)$/, l => qr/^t0$/,
        ctl => qr/^(beq\S*|bne\S*|blt\S*|bge\S*|bgt\S*|ble\S*|j|jal|jalr|jr|call|tail|ret|ecall|ebreak|mret|sret)$/ },
    aarch64 => { fp => qr/^(x29|fp)$/, sp => qr/^(sp|wsp)$/, l => qr/^[xw]9$/,
        ctl => qr/^(b|bl|blr|br|ret|retaa|retab|cbz|cbnz|tbz|tbnz|b\.\S+|svc|hvc|smc|brk|hlt|eret)$/ },
    arm => { fp => qr/^(r11|fp)$/, sp => qr/^(sp|r13)$/, l => qr/^(r12|ip|lr|r14)$/,
        ctl => qr/^(b|bl|blx|bx|bxj|beq|bne|bcs|bcc|bhs|blo|bmi|bpl|bvs|bvc|bhi|bls|bge|blt|bgt|ble|bal|svc|swi|bkpt|udf|push|pop|ldm\S*|stm\S*|pc)$/ },
);
my %abi = (arm => 1, aarch64 => 2, x86_64 => 3, riscv64 => 4);
my (%lists, @chk);
for my $k (sort keys %tg) {
    my (%all, %deny, %denyl, %fam);
    my $T = $tg{$k};
    open my $h, '<', "macros/$k.ff.txt" or die "optpush: macros/$k.ff.txt: $!\n";
    my ($g, $m, %mac, %params);
    while (<$h>) {
        chomp;
        if (/^(\S+):$/) { $g = $1; $m = undef; next }
        if (/^  (\S+):$/) { $m = ($g eq 'c' || $g eq 'opt') ? $1 : undef; $mac{$m} = [] if defined $m; next }
        next unless defined $m;
        # every word of the body at any depth: an instruction (4 spaces) and its operands
        if (/^    (\S+)$/) { push @{ $mac{$m} }, [$1] } elsif (/^ {6,}(\S+)$/ && @{ $mac{$m} }) { push @{ $mac{$m}[-1] }, $1 }
    }
    close $h;
    my (%d, %dl);
    for my $n (keys %mac) {
        $all{$n} = 1;
        my $isfam = $n =~ /^cc_(ld|st)f[pxm]_\w+$/;
        my @body = @{ $mac{$n} };
        # (a parameter is a word alone before the first instruction: no operands)
        my @p; while (@body && @{ $body[0] } == 1 && $body[0][0] ne 'comment' && !$mac{ $body[0][0] }) { last if $body[0][0] =~ $T->{ctl}; push @p, (shift @body)->[0] }
        $fam{$n} = 1, (@p && $p[0] eq 'off' or die "optpush: $k $n: its first parameter is not off\n") if $isfam;
        for my $i (@body) {
            my ($op, @a) = @$i;
            next if $op eq 'comment';
            $d{$n} = 1 if $op =~ $T->{ctl} || grep { $_ =~ $T->{sp} } @a;
            $d{$n} = 1 if !$isfam && grep { $_ =~ $T->{fp} } @a;
            $d{$n} = 1 if $isfam && grep({ $_ =~ $T->{fp} } @a) && !grep { $_ eq 'off' } @a;
            $dl{$n} = 1 if grep { $_ =~ $T->{l} } $op, @a;
        }
        # (x86_64's push and pop name no sp: a macro that does not pop what it pushes moves it)
        if ($k eq 'x86_64') { my $b = 0; for (@body) { $b++ if $_->[0] =~ /^push/; $b-- if $_->[0] =~ /^pop/ } $d{$n} = 1 if $b }
    }
    # a macro that uses one of them (as an instruction or an operand) is one too
    for (my $more = 1; $more;) {
        $more = 0;
        for my $n (keys %mac) {
            my @w = map { @$_ } @{ $mac{$n} };
            if (!$d{$n} && grep { $_ ne $n && $mac{$_} && $d{$_} } @w) { $d{$n} = 1; $more = 1 }
            if (!$dl{$n} && grep { $_ ne $n && $mac{$_} && $dl{$_} } @w) { $dl{$n} = 1; $more = 1 }
        }
    }
    $deny{$_} = 1 for keys %d;
    $denyl{$_} = 1 for keys %dl;
    for (qw(cc_push cc_pop cc_spfp cc_drop cc_arg cc_call cc_addfp cc_addfp_l cc_jmp cc_text cc_enter cc_leave)) { die "optpush: $k $_ is not denied\n" if $all{$_} && !$deny{$_} }
    for (qw(cc_ldr_i64 cc_load_i64 cc_li_pos cc_mulx)) { die "optpush: $k $_ is denied\n" if $deny{$_} || !$all{$_} }
    die "optpush: $k cc_ldfp_i64 not one of the loads by fp\n" unless $fam{cc_ldfp_i64} && !$deny{cc_ldfp_i64};
    my @ok = sort grep { !$deny{$_} && !$fam{$_} } keys %all;
    my @fam = sort grep { !$deny{$_} } keys %fam;
    $lists{"ok_$abi{$k}"} = \@ok;
    $lists{"okv_$abi{$k}"} = [grep { !$denyl{$_} } @ok];
    $lists{"fp_$abi{$k}"} = \@fam;
    $lists{"fpv_$abi{$k}"} = [grep { !$denyl{$_} } @fam];
    print STDERR "optpush $k: held @ok\noptpush $k: by fp @fam\noptpush $k: not with a value: @{[ sort grep { $denyl{$_} } @ok, @fam ]}\n" if $ENV{OPTPUSH_LIST};
}
my $list = sub { my $s = join('', map { "$_\\x00" } @_) . '\x00'; my @l; while (length $s > 200) { $s =~ s/^(.{150,200}?\\x00)//s or die; push @l, $1 } push @l, $s; join '', map { "    ascii\n      $_\n" } @l };

# ---- the variables, the lists (in optx_tab: layer 2 is full)
once(\$t, "  optc_s:\n    reserve\n      8\n", "  optc_s:\n    reserve\n      8\n" . join('', map { "  $_->[0]:\n    reserve\n      $_->[1]\n" }
    [optp_m => 8], [optp_n => 8], [optp_d => 8], [optp_v => 8], [optp_fm => 8], [optp_buf => 48 * 32]), 'optc_s');
my @pt = map { ["optp_$_" => $lists{$_}] } sort keys %lists;
my (%poff, $po, $ptxt);
$po = 0; $ptxt = '';
for (@pt) {
    my $v = $list->(@{ $_->[1] });
    $poff{ $_->[0] } = $po;
    for my $l ($v =~ /^      (.*)$/mg) { (my $b = $l) =~ s/\\x[0-9a-f]{2}/X/g; $po += length $b }
    $ptxt .= $v;
}
my $pbase = xtab_add($ptxt);
my $adds = sub { my ($i, $o, $r) = @_; my $c = ''; while ($o > 2000) { $c .= "${i}addi 2000 $r $r\n"; $o -= 2000 } "$c${i}addi $o $r $r" };
my $pla = sub { my $c = shift; $c =~ s/^(\s*)la (optp_(?:okv|ok|fpv|fp)_\d) (\S+)$/$xadds->($1, $pbase + $poff{$2}, $3)/mge; $c };
# (the list of the target: a1 its address, by targ_abi 1..4; t0 t1)
my $sel = sub { my ($l, $lab) = @_; join '', map { "    li $_ t1\n    bne rel:${lab}$_ t1 t0\n    la optp_${l}_$_ a1\n    ${lab}$_:\n" } 1 .. 4 };

# ---- optc: state 60 first (its own flushes and optimm's, optidx's come back here)
my $c = find(\$t, 'optc');
{
    my ($from, $to) = find(\$t, 'optc');
    my $e = substr($t, $from, $to - $from);
    my $n = ($e =~ s/^(\s+j\n\s+)OXT$/$1OPT/mg);
    $n == 2 or die "optpush: optc's jumps to OXT: $n\n";
    $e =~ s/^        OXT:\n/asm(8, $pla->("
    OPT:
    li 60 t0
    beq rel:OP1 t0 s10
    bnez OXT s10
    bnez OXT s5
    mv s4 a0
    la opt_push a2
    call cstreq
    beqz OXT a0
    li 1 t1
    slli 62 t1 t1
    la opt_spk t0
    ld 0 t0 t0
    beqz OPK t0
    la opt_spv t0
    ld 0 t0 t1
    OPK:
    la optp_v t0
    sd 0 t1 t0
    li 0 t1
    la optp_fm t0
    ld 0 t0 t2
    beqz OPM t2
    sd 0 zero t0
    addi -1 t2 t1
    j OP0
    OPM:
    la or_on t0
    ld 0 t0 t0
    beqz OP0 t0
    la or_v t0
    ld 0 t0 t0
    beqz OP0 t0
    li 1 t1
    OP0:
    la optp_m t0
    sd 0 t1 t0
    la optp_n t0
    sd 0 zero t0
    la optp_d t0
    sd 0 zero t0
    li 60 s10
    j OCH
    OP1:
    bnez OP2 s5
    mv s4 a0
    la opt_pop a2
    call cstreq
    beqz OP3 a0
    la optp_d t0
    ld 0 t0 t1
    beqz OP5 t1
    addi -1 t1 t1
    sd 0 t1 t0
    j OPA
    OP3:
    mv s4 a0
    la opt_push a2
    call cstreq
    beqz OP2 a0
    la optp_m t0
    ld 0 t0 t0
    beqz OPF t0
    la optp_d t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    li 1 s6
    la or_on t0
    ld 0 t0 t0
    beqz OPA t0
    la or_v t0
    ld 0 t0 t0
    beqz OPA t0
    li 2 s6
    j OPA
    OP2:
    call optpok
    beqz OPF a0
    OPA:
    la optp_n t0
    ld 0 t0 t1
    li 8 t2
    la optp_m t3
    ld 0 t3 t3
    beqz OPA1 t3
    li 32 t2
    OPA1:
    bge rel:OPF t2 t1
    addi 1 t1 t3
    sd 0 t3 t0
    li 48 t2
    mul t2 t1 t1
    la optp_buf t0
    add t1 t0 t0
    sd 0 s4 t0
    sd 8 s5 t0
    sd 16 s6 t0
    sd 24 s7 t0
    sd 32 s8 t0
    sd 40 s9 t0
    j OCH
    OP5:
    la optc_s t0
    sd 0 zero t0
    li 0 s10
    la optp_m t0
    ld 0 t0 t0
    bnez OP6 t0
    la opt_setreg a0
    li 1 a1
    li 0 a2
    li 0 a3
    li 0 a4
    la opt_l a5
    call optc
    OP6:
    call optpre
    leave8
    OPF:
    call optpf
    la optc_s t0
    ld 0 t0 s10
    j OPT
")) . "        OXT:\n"/me or die "optpush: optc's OXT\n";
    substr($t, $from, $to - $from) = $e;
}
$t =~ s/^(      optc:\n        comment\n)/$1          60 a cc_push held with what came after it (optp_buf), up to its pop: the push of a symbol and its pop left out, of a value its pop L = V before them (optpush.pl)\n/m or die;

# ---- optcf: state 60 emitted, and what that leaves held after it
edit(\$t, 'optcf', "        la\n          optc_s\n          t0\n        ld\n          0\n          t0\n          t1\n        bnez\n          OF1\n          t1\n        ret\n",
    asm(8, "
    OFP:
    la optc_s t0
    ld 0 t0 t1
    li 60 t2
    bne rel:OFP9 t2 t1
    addi -16 sp sp
    sd 0 ra sp
    call optpf
    ld 0 sp ra
    addi 16 sp sp
    j OFP
    OFP9:
") . "        la\n          optc_s\n          t0\n        ld\n          0\n          t0\n          t1\n        bnez\n          OF1\n          t1\n        ret\n");

my $f = '';
# a0 1 where stage C may hold prim0's s4..s9 (optc's) after a push: by its name, an fp offset at or above optp_v
$f .= fn('optpok', $pla->("
    enter2
    la optp_m t0
    ld 0 t0 s5
    la targ_abi t0
    ld 0 t0 t0
    beqz PKV s5
" . $sel->('ok', 'PKA') . "
    j PK1
    PKV:
" . $sel->('okv', 'PKB') . "
    PK1:
    mv s4 a0
    li 0 a2
    li 0 a3
    call orin
    bgez PK8 a0
    la targ_abi t0
    ld 0 t0 t0
    beqz PKW s5
" . $sel->('fp', 'PKC') . "
    j PK2
    PKW:
" . $sel->('fpv', 'PKD') . "
    PK2:
    mv s4 a0
    li 0 a2
    li 0 a3
    call orin
    bltz PK9 a0
    la optp_v t0
    ld 0 t0 t0
    blt rel:PK9 t0 s6
    PK8:
    li 1 a0
    leave2
    PK9:
    li 0 a0
    leave2
"), 6);
# the primitives held (a copy on the stack: stage C may hold a push again) through stage C
$f .= fn('optpre', "
    enter3
    la optp_n t0
    ld 0 t0 s4
    la optp_n t0
    sd 0 zero t0
    li 48 t0
    mul t0 s4 s5
    sub s5 sp sp
    li 0 s6
    PR1:
    bge rel:PR2 s5 s6
    la optp_buf t0
    add s6 t0 t0
    ld 0 t0 t1
    add s6 sp t2
    sd 0 t1 t2
    addi 8 s6 s6
    j PR1
    PR2:
    li 0 s6
    PR3:
    bge rel:PR9 s5 s6
    add s6 sp t0
    ld 0 t0 a0
    ld 8 t0 a1
    ld 16 t0 a2
    ld 24 t0 a3
    ld 32 t0 a4
    ld 40 t0 a5
    bnez PR4 a1
    mv a0 t3
    la opt_push t4
    PR5:
    lbu 0 t3 t5
    lbu 0 t4 t6
    bne rel:PR4 t5 t6
    addi 1 t3 t3
    addi 1 t4 t4
    bnez PR5 t5
    la optp_fm t1
    sd 0 a2 t1
    PR4:
    call optc
    la optp_fm t0
    sd 0 zero t0
    addi 48 s6 s6
    j PR3
    PR9:
    add s5 sp sp
    leave3
", 6);
# state 60 emitted as it was: the push, then the primitives held through stage C
$f .= fn('optpf', "
    addi -16 sp sp
    sd 0 ra sp
    la optc_s t0
    sd 0 zero t0
    la optc_in t0
    li 1 t1
    sd 0 t1 t0
    la opt_push a0
    li 0 a1
    li 0 a5
    call prim0
    la optc_in t0
    sd 0 zero t0
    call optpre
    ld 0 sp ra
    addi 16 sp sp
    ret
", 6);
my %cmt = (optpok => 'a0 1 where stage C may hold optc\'s s4..s9 after a push (optpush.pl): its name in optp_ok (a value\'s push: optp_okv, no L), or a load or store at fp + off (optp_fp, optp_fpv) with off at or above optp_v',
    optpre => 'the primitives optc holds after a push (optp_buf, optp_n), copied onto the stack, each through stage C again (optc); a push among them with its mode as it was held (optp_fm: 1 a value, 2 a symbol)',
    optpf => 'state 60 emitted as it was: the push, then the primitives held through stage C (optpre)');
$f =~ s/^(      (\w+):\n)/$1 . ($cmt{$2} ? "        comment\n          $cmt{$2}\n" : '')/mge;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

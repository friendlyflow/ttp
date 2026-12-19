# optsc.pl: -O, stage D's push kept in a scratch register where what comes
# before its pop needs L (lane S4, item 1), after optpc.pl; run with
# T=macros/<target>.ff.txt (then make refresh), then on ttpc.ff (in
# src/compiler: it reads macros/<target>.ff.txt).
#
#   Stage D (optd.pl) leaves a push and its pop out where what comes between
#   them neither reads nor writes L (L = V at the pop, before them). Where
#   one does (x + a[i]: push x, the base into L, add, load, pop, add), the
#   push stayed: riscv64 addi sp, sd, ..., ld t0, addi sp (roundtrip under
#   qemu: 7.7% of riscv64's instructions are addi sp, sp, N). Stage D now
#   holds such a primitive too where it names neither the target's scratch
#   register (riscv64 t6, aarch64 x12) nor sp, nor jumps, calls or returns,
#   nor names fp but as a local's load or store at fp + off with off at or
#   above what sp was before the push (optdsc: the lists made here from the
#   macros, at or_names' end; optdok tries it after its own lists, and sets
#   optd_sc); at the pop, where optd_sc is set, it emits cc_tosc (the
#   scratch register = V), what it held, cc_fromsc (L = the scratch
#   register): riscv64 mv t6, a0 ... mv t0, t6. x86_64 and arm keep their
#   pushes (no macros: optdsc says no). The scratch register holds nothing
#   else: no macro of what stage D holds names it, a call ends the hold, and
#   the C layer names no register by number but V, L, X, its locals' (s1 ..
#   s11, x19 .. x28), the arguments' and the system call's.
#
# The decisions depend only on the primitives' names and arguments and what
# sp is, the same in both passes. Not inside compile time. Without -O every
# byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my %SC = (riscv64 => 't6', aarch64 => 'x12');
my %ABI = (arm => 1, aarch64 => 2, x86_64 => 3, riscv64 => 4);
my %RL = (riscv64 => 't0', aarch64 => 'x9');
my %V = (riscv64 => 'a0', aarch64 => 'x0');

# ---- the macros (T=macros/<target>.ff.txt: riscv64 and aarch64)
if ($tf =~ m{macros/} && $tf =~ m{(?:^|/)(\w+)\.ff\.txt$}) {
    my $k = $1;
    exit unless $SC{$k};
    die "optsc: $tf has cc_tosc already\n" if $t =~ /^  cc_tosc:$/m;
    die "optsc: $tf: cc_setreg is not addi 0 $V{$k} r\n" unless $t =~ /^  cc_setreg:\n    r\n    addi\n      0\n      $V{$k}\n      r\n/m;
    my $m = fn('cc_tosc', "addi 0 $V{$k} $SC{$k}") . fn('cc_fromsc', "addi 0 $SC{$k} $RL{$k}");
    my $c = "    cc_tosc, cc_fromsc (optsc.pl): $SC{$k} = V, L = $SC{$k}: with -O stage D keeps a push there where what comes before its pop needs L.\n";
    $t =~ s/^(opt:\n  comment\n(?:    .*\n)+)/$1$c/m or die "optsc: no opt: group in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$m/m or die "optsc: no opt: group in $tf\n";
    save();
    exit;
}

# ---- the lists of each target with a scratch register (optpush.pl's rules, the scratch register in place of L)
my %tg = (
    riscv64 => { fp => qr/^(s0|fp|x8)$/, sp => qr/^(sp|x2)$/, sc => qr/^(t6|x31)$/,
        ctl => qr/^(beq\S*|bne\S*|blt\S*|bge\S*|bgt\S*|ble\S*|j|jal|jalr|jr|call|tail|ret|ecall|ebreak|mret|sret)$/ },
    aarch64 => { fp => qr/^(x29|fp)$/, sp => qr/^(sp|wsp)$/, sc => qr/^[xw]12$/,
        ctl => qr/^(b|bl|blr|br|ret|retaa|retab|cbz|cbnz|tbz|tbnz|b\.\S+|svc|hvc|smc|brk|hlt|eret)$/ },
);
my %lists;
for my $k (sort keys %tg) {
    my $T = $tg{$k};
    open my $h, '<', "macros/$k.ff.txt" or die "optsc: macros/$k.ff.txt: $!\n";
    my ($g, $m, %mac);
    while (<$h>) {
        chomp;
        if (/^(\S+):$/) { $g = $1; $m = undef; next }
        if (/^  (\S+):$/) { $m = ($g eq 'c' || $g eq 'opt') ? $1 : undef; $mac{$m} = [] if defined $m; next }
        next unless defined $m;
        if (/^    (\S+)$/) { push @{ $mac{$m} }, [$1] } elsif (/^ {6,}(\S+)$/ && @{ $mac{$m} }) { push @{ $mac{$m}[-1] }, $1 }
    }
    close $h;
    die "optsc: macros/$k.ff.txt has no cc_tosc (T=macros/<target>.ff.txt first)\n" unless $mac{cc_tosc} && $mac{cc_fromsc};
    my (%d, %fam);
    for my $n (keys %mac) {
        my $isfam = $n =~ /^cc_(ld|st)f[pxm]_\w+$/;
        my @body = @{ $mac{$n} };
        my @p; while (@body && @{ $body[0] } == 1 && $body[0][0] ne 'comment' && !$mac{ $body[0][0] }) { last if $body[0][0] =~ $T->{ctl}; push @p, (shift @body)->[0] }
        $fam{$n} = 1, (@p && $p[0] eq 'off' or die "optsc: $k $n: its first parameter is not off\n") if $isfam;
        for my $i (@body) {
            my ($op, @a) = @$i;
            next if $op eq 'comment';
            $d{$n} = 1 if $op =~ $T->{ctl} || grep { $_ =~ $T->{sp} || $_ =~ $T->{sc} } $op, @a;
            $d{$n} = 1 if !$isfam && grep { $_ =~ $T->{fp} } @a;
            $d{$n} = 1 if $isfam && grep({ $_ =~ $T->{fp} } @a) && !grep { $_ eq 'off' } @a;
        }
    }
    for (my $more = 1; $more;) {
        $more = 0;
        for my $n (keys %mac) {
            next if $d{$n};
            if (grep { $_ ne $n && $mac{$_} && $d{$_} } map { @$_ } @{ $mac{$n} }) { $d{$n} = 1; $more = 1 }
        }
    }
    for (qw(cc_push cc_pop cc_spfp cc_drop cc_arg cc_call cc_jmp cc_enter cc_leave cc_tosc cc_fromsc)) { die "optsc: $k $_ is held\n" if $mac{$_} && !$d{$_} }
    for (qw(cc_add cc_setreg cc_load_u8 cc_ldr_i64 cc_li_pos cc_mulx cc_addsl)) { die "optsc: $k $_ is not held\n" if $d{$_} || !$mac{$_} }
    $lists{$k} = [[sort grep { !$d{$_} && !$fam{$_} } keys %mac], [sort grep { !$d{$_} } keys %fam]];
    print STDERR "optsc: $k held @{ $lists{$k}[0] }\noptsc: $k by fp @{ $lists{$k}[1] }\n" if $ENV{OPTSC_LIST};
}

# (optreg.pl's or_names: appended at its end, at its offset; optx_tab has no room)
sub names_add {
    my ($asc) = @_;
    $t =~ /^  or_names:\n((?:    ascii\n      .*\n)+)/m or die "optsc: no or_names\n";
    my ($end, $body) = ($+[1], $1);
    my $off = 0;
    for my $l ($body =~ /^      (.*)$/mg) { (my $b = $l) =~ s/\\(?:\\|n|x[0-9a-fA-F]{2})/X/g; $off += length $b }
    substr($t, $end, 0) = $asc;
    $off;
}
my $pack = sub { my @l = (''); for (@_, '') { push @l, '' if length($l[-1]) + length($_) + 1 > 240; $l[-1] .= $_ . "\0" } join '', map { "    ascii\n      " . s/\0/\\x00/gr . "\n" } @l };
my %off;
for my $k (sort keys %lists) { $off{$k} = [names_add($pack->(@{ $lists{$k}[0] })), names_add($pack->(@{ $lists{$k}[1] }))] }
my $nm = names_add("    ascii\n      cc_tosc\\x00cc_fromsc\\x00\n");
my $la = sub { my ($o, $r) = @_; "la or_names $r\nli32 $o t3\nadd t3 $r $r" };

# ---- the variable
once(\$t, "  optd_buf:\n    reserve\n      384\n", "  optd_buf:\n    reserve\n      384\n  optd_sc:\n    reserve\n      8\n  optd_rt:\n    reserve\n      8\n  optu_scb:\n    reserve\n      8\n", 'optd_buf');

# ---- optd: a push held clears optd_sc; its pop with optd_sc set is cc_tosc, the primitives held, cc_fromsc (DSC)
{
    my ($fa, $ta) = find(\$t, 'optd');
    die "optsc: optd has DSC\n" if substr($t, $fa, $ta - $fa) =~ /^ +DSC:$/m;
}
edit(\$t, 'optd', asm(8, "
    DV:
    la optd_v t0
    sd 0 t1 t0
    la optd_n t0
    sd 0 zero t0
    li 1 t1
    la optd_s t0
    sd 0 t1 t0
    la opt_held t0
    sd 0 t1 t0
    leave8
"), asm(8, "
    DV:
    la optd_v t0
    sd 0 t1 t0
    la optd_n t0
    sd 0 zero t0
    li 1 t1
    la optd_s t0
    sd 0 t1 t0
    la opt_held t0
    sd 0 t1 t0
    la optd_sc t0
    sd 0 zero t0
    leave8
"), asm(8, "
    DH:
    bnez DH2 s5
    mv s4 a0
    la opt_pop a2
    call cstreq
    beqz DH2 a0
    la optd_s t0
    sd 0 zero t0
    la opt_setreg a0
"), asm(8, "
    DH:
    bnez DH2 s5
    mv s4 a0
    la opt_pop a2
    call cstreq
    beqz DH2 a0
    la optd_s t0
    sd 0 zero t0
    la optd_sc t0
    ld 0 t0 t1
    bnez DSC t1
    la opt_setreg a0
"), asm(8, "
    DF:
    call optdf
    j DT
"), asm(8, "
    DF:
    call optdf
    j DT
    DSC:
    sd 0 zero t0
    @{[ $la->($nm, 'a0') ]}
    li 0 a1
    li 0 a2
    li 0 a3
    li 0 a4
    li 0 a5
    call optdem
    la optd_rt t0
    li 1 t1
    sd 0 t1 t0
    call optdre
    la optd_rt t0
    sd 0 zero t0
    @{[ $la->($nm + 8, 'a0') ]}
    li 0 a1
    li 0 a2
    li 0 a3
    li 0 a4
    li 0 a5
    call optd
    leave8
"));
# ---- optdok: what its lists do not take, optdsc may (optd_sc)
edit(\$t, 'optdok', asm(8, "
    DK9:
    li 0 a0
    leave2
"), asm(8, "
    DK9:
    call optdsc
    leave2
"));
# ---- optdf: emitted as it was, optd_sc cleared
edit(\$t, 'optdf', asm(8, "
    DFA:
    sd 0 zero t0
"), asm(8, "
    DFA:
    sd 0 zero t0
    la optd_sc t1
    sd 0 zero t1
"));

# ---- optdem: while optd_rt is set (DSC), what optdre emits goes through stage D again (optd: its register-local
# fusions, optrh and optgh, which hold nothing while a push is held), optd_rt cleared meanwhile
edit(\$t, 'optdem', asm(8, "
    addi -16 sp sp
    sd 0 ra sp
    call optut
"), asm(8, "
    la optd_rt t0
    ld 0 t0 t1
    beqz DM0 t1
    sd 0 zero t0
    addi -16 sp sp
    sd 0 ra sp
    call optd
    la optd_rt t0
    li 1 t1
    sd 0 t1 t0
    ld 0 sp ra
    addi 16 sp sp
    ret
    DM0:
    addi -16 sp sp
    sd 0 ra sp
    call optut
"));
# ---- optut (optu.pl): cc_tosc keeps V's zero extension (optu_scb), cc_fromsc gives it to L; V and L kept
edit(\$t, 'optut', asm(8, "
    li 1 t1
    beq rel:UXK t1 t0
    call optuk
"), asm(8, "
    li 1 t1
    beq rel:UXK t1 t0
    mv s4 a0
    @{[ $la->($nm, 'a2') ]}
    call cstreq
    bnez USC1 a0
    mv s4 a0
    @{[ $la->($nm + 8, 'a2') ]}
    call cstreq
    bnez USC2 a0
    mv s4 a0
    call optuk
"), asm(8, "
    UXR:
    mv s10 a0
    mv s5 a1
    mv s6 a2
    mv s7 a3
    mv s8 a4
    mv s9 a5
    leave8
"), asm(8, "
    UXR:
    mv s10 a0
    mv s5 a1
    mv s6 a2
    mv s7 a3
    mv s8 a4
    mv s9 a5
    leave8
    USC1:
    la optu_v t0
    ld 0 t0 t1
    la optu_scb t0
    sd 0 t1 t0
    j UXK
    USC2:
    la optu_scb t0
    ld 0 t0 t1
    la optu_l t0
    sd 0 t1 t0
    j UXK
"));

# ---- the function: a0 1 (and optd_sc 1) where stage D may hold s4..s9 with the push in the scratch register
my $sel = join '', map { my $k = $_; "    li $ABI{$k} t1\n    bne rel:SCA$ABI{$k} t1 t0\n" . join('', map { "    " . s/\n/\n    /gr . "\n" } $la->($off{$k}[0], 'a1')) . "    j SCB\n    SCA$ABI{$k}:\n" } sort keys %lists;
my $self = join '', map { my $k = $_; "    li $ABI{$k} t1\n    bne rel:SCF$ABI{$k} t1 t0\n" . join('', map { "    " . s/\n/\n    /gr . "\n" } $la->($off{$k}[1], 'a1')) . "    j SCG\n    SCF$ABI{$k}:\n" } sort keys %lists;
my $f = fn('optdsc', "
    enter2
    la targ_abi t0
    ld 0 t0 t0
$sel
    j SC9
    SCB:
    mv s4 a0
    li 0 a2
    li 0 a3
    call orin
    bgez SC8 a0
    la targ_abi t0
    ld 0 t0 t0
$self
    j SC9
    SCG:
    mv s4 a0
    li 0 a2
    li 0 a3
    call orin
    bltz SC9 a0
    la optd_v t0
    ld 0 t0 t0
    blt rel:SC9 t0 s6
    SC8:
    la optd_sc t0
    li 1 t1
    sd 0 t1 t0
    li 1 a0
    leave2
    SC9:
    li 0 a0
    leave2
", 6);
$f =~ s/^(      optdsc:\n)/$1        comment\n          a0 1 and optd_sc 1 where stage D may hold s4..s9 after a push kept in the scratch register (riscv64 t6, aarch64 x12): by name (its lists at or_names' end), an fp offset at or above optd_v; else a0 0 (optsc.pl)\n/m;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
$t =~ s/^(      optd:\n        comment\n)/$1          a push kept in the scratch register where what it holds needs L (optd_sc): cc_tosc, what it held, cc_fromsc (optsc.pl)\n/m or die "optsc: optd's comment\n";
save();

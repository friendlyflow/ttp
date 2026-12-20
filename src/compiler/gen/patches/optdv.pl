# optdv.pl: -O, stage D's push of a value on arm by arm's own lists (lane
# S4), after optia.pl; run on ttpc.ff (in src/compiler: it reads
# macros/arm.ff.txt).
#
#   Stage D (optd.pl) holds a push of a value and what comes after it up
#   to its pop where each primitive is in optpush.pl's lists of a value
#   (optp_okv, optp_fpv: neither reads nor writes L). Those were made from
#   the macros as they were then: arm's lack what came later (cc_ldfp_p
#   ...: optlp.pl), and on arm they count lr as L, which is right for a
#   pair (L is r12 with lr) but not for cc_push and cc_pop (L is r12 alone;
#   lr is X): cc_mulx and cc_addx were not held. So a[i] (mov r0, r7, the
#   push, ldr, ldr of i, mul, pop {ip}, add, ldrb) kept its push and pop.
#   Stage D now takes arm's lists made again here from macros/arm.ff.txt
#   as optpush.pl makes them, L r12 (ip) alone: optdok reads them where
#   targ_abi is 1, at or_names' end (optreg.pl's names; optx_tab has no
#   room, check-Ol's optlcheck.pl adds to it). Stage C's own push
#   (optpush.pl) keeps its lists.
#
# The decisions depend only on the primitives' names and arguments and what
# sp is, the same in both passes. Not inside compile time. Without -O every
# byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# ---- arm's lists of a value, as optpush.pl makes them, L r12 alone
my ($okv, $fpv);
{
    my %T = (fp => qr/^(r11|fp)$/, sp => qr/^(sp|r13)$/, l => qr/^(r12|ip)$/,
        ctl => qr/^(b|bl|blx|bx|bxj|beq|bne|bcs|bcc|bhs|blo|bmi|bpl|bvs|bvc|bhi|bls|bge|blt|bgt|ble|bal|svc|swi|bkpt|udf|push|pop|ldm\S*|stm\S*|pc)$/);
    open my $h, '<', "macros/arm.ff.txt" or die "optdv: macros/arm.ff.txt: $!\n";
    my ($g, $m, %mac);
    while (<$h>) {
        chomp;
        if (/^(\S+):$/) { $g = $1; $m = undef; next }
        if (/^  (\S+):$/) { $m = ($g eq 'c' || $g eq 'opt') ? $1 : undef; $mac{$m} = [] if defined $m; next }
        next unless defined $m;
        if (/^    (\S+)$/) { push @{ $mac{$m} }, [$1] } elsif (/^ {6,}(\S+)$/ && @{ $mac{$m} }) { push @{ $mac{$m}[-1] }, $1 }
    }
    close $h;
    my (%d, %dl, %fam);
    for my $n (keys %mac) {
        my $isfam = $n =~ /^cc_(ld|st)f[pxm]_\w+$/;
        my @body = @{ $mac{$n} };
        my @p; while (@body && @{ $body[0] } == 1 && $body[0][0] ne 'comment' && !$mac{ $body[0][0] }) { last if $body[0][0] =~ $T{ctl}; push @p, (shift @body)->[0] }
        $fam{$n} = 1, (@p && $p[0] eq 'off' or die "optdv: $n: its first parameter is not off\n") if $isfam;
        for my $i (@body) {
            my ($op, @a) = @$i;
            next if $op eq 'comment';
            $d{$n} = 1 if $op =~ $T{ctl} || grep { $_ =~ $T{sp} } @a;
            $d{$n} = 1 if !$isfam && grep { $_ =~ $T{fp} } @a;
            $d{$n} = 1 if $isfam && grep({ $_ =~ $T{fp} } @a) && !grep { $_ eq 'off' } @a;
            $dl{$n} = 1 if grep { $_ =~ $T{l} } $op, @a;
        }
    }
    for (my $more = 1; $more;) {
        $more = 0;
        for my $n (keys %mac) {
            my @w = map { @$_ } @{ $mac{$n} };
            if (!$d{$n} && grep { $_ ne $n && $mac{$_} && $d{$_} } @w) { $d{$n} = 1; $more = 1 }
            if (!$dl{$n} && grep { $_ ne $n && $mac{$_} && $dl{$_} } @w) { $dl{$n} = 1; $more = 1 }
        }
    }
    for (qw(cc_push cc_pop cc_spfp cc_drop cc_arg cc_call cc_addfp cc_jmp cc_text cc_enter cc_leave)) { die "optdv: $_ is not denied\n" if $mac{$_} && !$d{$_} }
    for (qw(cc_add cc_pop cc_stfx_p)) { die "optdv: $_ is held\n" unless $d{$_} || $dl{$_} }
    for (qw(cc_mulx cc_addx cc_li_pos cc_load_u8)) { die "optdv: $_ is not held\n" if $d{$_} || $dl{$_} || $fam{$_} || !$mac{$_} }
    die "optdv: cc_ldfp_p is not one of the loads by fp\n" unless $fam{cc_ldfp_p} && !$d{cc_ldfp_p} && !$dl{cc_ldfp_p};
    $okv = [sort grep { !$d{$_} && !$dl{$_} && !$fam{$_} } keys %mac];
    $fpv = [sort grep { !$d{$_} && !$dl{$_} } keys %fam];
    print STDERR "optdv: arm held @$okv\noptdv: arm by fp @$fpv\n" if $ENV{OPTDV_LIST};
}

# (optreg.pl's or_names: appended at its end, at its offset)
sub names_add {
    my ($asc) = @_;
    $t =~ /^  or_names:\n((?:    ascii\n      .*\n)+)/m or die "optdv: no or_names\n";
    my ($end, $body) = ($+[1], $1);
    my $off = 0;
    for my $l ($body =~ /^      (.*)$/mg) { (my $b = $l) =~ s/\\(?:\\|n|x[0-9a-fA-F]{2})/X/g; $off += length $b }
    substr($t, $end, 0) = $asc;
    $off;
}
# (packed: up to 240 bytes a node, each name whole; the list ends with an empty name)
my $pack = sub { my @l = (''); for (@_, '') { push @l, '' if length($l[-1]) + length($_) + 1 > 240; $l[-1] .= $_ . "\0" } join '', map { "    ascii\n      " . s/\0/\\x00/gr . "\n" } @l };
my $ook = names_add($pack->(@$okv));
my $ofp = names_add($pack->(@$fpv));

# ---- optdok: arm's (targ_abi 1) lists are these
{
    my ($from, $to) = find(\$t, 'optdok');
    my $c = substr($t, $from, $to - $from);
    for ([DKA => $ook], [DKB => $ofp]) {
        my ($lab, $o) = @$_;
        $c =~ s/^((?<i> +)li\n\k<i>  1\n\k<i>  t1\n\k<i>bne\n\k<i>  rel\n\k<i>    ${lab}1\n\k<i>  t1\n\k<i>  t0\n)(\k<i>la\n\k<i>  optx_tab\n\k<i>  a1\n(?:\k<i>addi\n\k<i>  \d+\n\k<i>  a1\n\k<i>  a1\n)+)( *${lab}1:\n)/$1 . asm(length $+{i}, "la or_names a1\nli32 $o t1\nadd t1 a1 a1") . $4/me
            or die "optdv: optdok's arm list $lab\n";
    }
    $c =~ s/^(        comment\n          a0 1 where stage D may hold s4\.\.s9 after a push \(optd\.pl\): optpok's test of a value's push \(optp_okv, optp_fpv\))/$1 (arm: its own, L r12 alone, optdv.pl)/m or die "optdv: optdok's comment\n";
    substr($t, $from, $to - $from) = $c;
}
save();

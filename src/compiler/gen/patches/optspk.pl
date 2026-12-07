# optspk.pl: -O, what sp is kept through pushes, pops, drops and calls
# (lane S3, item 6), after optsync.pl and optidx.pl; run on ttpc.ff (in
# src/compiler: it reads macros/<target>.ff.txt).
#
#   optsync.pl keeps what sp is (fp + opt_spv) after syncsp's cc_spfp and
#   drops the next syncsp where sp is that already, but a primitive not in
#   its list (one that moves sp) forgets it: after x = y + z with a push in
#   it, or a call, every statement set sp again (x86_64 mov, lea). Now the
#   primitives that move sp by what is known keep it, moved: cc_push (sp -
#   the slot: 8, aarch64 16, arm 4), cc_pop (sp + the slot), cc_drop n (sp +
#   n), and those that leave it as it was: cc_arg and cc_sysarg (they read
#   the stack), cc_call, cc_calll, cc_x64_callp (a call: the callee comes
#   back with sp as it was, as the ABI wants). Any other primitive that is
#   not in optsync's list forgets it as before, and so does a label (every
#   way into it may have another sp).
#
#   Each target's macros are checked to move sp so (a call is one call
#   instruction, a jalr into ra; nothing else names sp but the stack's
#   loads of cc_arg and cc_sysarg); ttpc.ff's patch stops where one does not.
#
# The decisions depend only on the primitives' names and cc_drop's n, the
# same in both passes. Not inside compile time (prim0's -O part is not run
# there). Without -O every byte is as before.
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

my @names = qw(cc_push cc_pop cc_drop cc_arg cc_sysarg cc_call cc_calll cc_x64_callp);
my %slot = (riscv64 => 8, x86_64 => 8, aarch64 => 16, arm => 4);

# ---- each target's macros move sp as said
for my $k (sort keys %slot) {
    open my $h, '<', "macros/$k.ff.txt" or die "optspk: macros/$k.ff.txt: $!\n";
    my ($g, $m, %mac);
    while (<$h>) {
        chomp;
        if (/^(\S+):$/) { $g = $1; $m = undef; next }
        if (/^  (\S+):$/) { $m = ($g eq 'c' || $g eq 'opt') ? $1 : undef; $mac{$m} = [] if defined $m; next }
        next unless defined $m;
        if (/^    (\S+)$/) { push @{ $mac{$m} }, [$1] } elsif (/^      (\S+)$/ && @{ $mac{$m} }) { push @{ $mac{$m}[-1] }, $1 }
    }
    my $s = $slot{$k};
    my $sp = $k eq 'x86_64' ? 'rsp' : 'sp';
    for my $n (@names) {
        next unless $mac{$n};
        my @i = grep { $_->[0] ne 'comment' } @{ $mac{$n} };
        my $body = join ' / ', map { join ' ', @$_ } @i;
        my $ok;
        if ($n eq 'cc_push') {
            $ok = $k eq 'x86_64' ? $body eq 'pushq rax'
                : $k eq 'riscv64' ? $body eq "addi -$s sp sp / sd 0 a0 sp"
                : $body =~ /^str\.pre -$s sp [xr]0$/;
        } elsif ($n eq 'cc_pop') {
            $ok = $k eq 'x86_64' ? $body eq 'popq r10'
                : $k eq 'riscv64' ? $body eq "ld 0 sp t0 / addi $s sp sp"
                : $body =~ /^ldr\.post $s sp (x9|r12)$/;
        } elsif ($n eq 'cc_drop') {
            # (n bytes: x86_64 addq.i n rsp; riscv64 and aarch64 addi n sp sp; arm the low byte, then n's bits 8 and up rotated in)
            $ok = $k eq 'x86_64' ? $body eq 'n / addq.i n rsp'
                : $k eq 'arm' ? $body eq 'n / addi 0 andi sp sp / addi 24 bits sp sp'
                : $body eq 'n / addi n sp sp';
        } elsif ($n eq 'cc_arg' || $n eq 'cc_sysarg') {
            # (a load at sp + off into an argument's register)
            my @ld = grep { join(' ', @$_) =~ /\b$sp\b/ } @i;
            $ok = @ld == 1 && $ld[0][0] =~ /^(movq\.m|ld|ldr|ldur|vldr\.32)$/ && grep({ $_ eq $sp } @{ $ld[0] }) && $ld[0][-1] ne $sp && !grep { join(' ', @$_) =~ /\b(push\S*|pop\S*|call\S*)\b/ } @i;
        } else {
            # (one call: x86_64 call, call.r, call.m off rsp; riscv64 jalr into ra; aarch64 bl, blr; arm bl, blx)
            my @c = grep { $_->[0] =~ /^(call|call\.r|call\.m|bl|blr|blx)$/ || ($_->[0] eq 'jalr' && $_->[-1] eq 'ra') } @i;
            my @o = grep { join(' ', @$_) =~ /\b$sp\b/ && !($_->[0] eq 'call.m') } @i;
            $ok = @c == 1 && !@o && !grep { $_->[0] =~ /^(push\S*|pop\S*|ret|leave|enter)$/ } @i;
        }
        die "optspk: $k $n does not move sp as optspk.pl takes it: $body\n" unless $ok;
    }
}

# ---- the names (in optx_tab: layers 1 and 2 are full)
(my $nl = join('', map { "$_\\x00" } @names) . '\x00');
my $koff = xtab_add("    ascii\n      $nl\n");

# ---- prim0: a primitive not in optsync's list, where sp is known: one of the names keeps it, moved
edit(\$t, 'prim0', "        SK:\n", "        SK:\n" . asm(10, "
" . $xadds->('', $koff, 't2') . "
    li 0 t1
    OK1:
    lbu 0 t2 t3
    beqz OK9 t3
    mv a0 t4
    OK2:
    lbu 0 t2 t5
    lbu 0 t4 t6
    bne rel:OK3 t5 t6
    beqz OK5 t5
    addi 1 t2 t2
    addi 1 t4 t4
    j OK2
    OK3:
    lbu 0 t2 t5
    addi 1 t2 t2
    bnez OK3 t5
    addi 1 t1 t1
    j OK1
    OK5:
    la opt_spv t0
    ld 0 t0 t3
    la targ_abi t4
    ld 0 t4 t4
    li 8 t5
    li 2 t6
    bne rel:OK6 t6 t4
    li 16 t5
    OK6:
    li 1 t6
    bne rel:OK7 t6 t4
    li 4 t5
    OK7:
    bnez OKA t1
    sub t5 t3 t3
    j OKE
    OKA:
    li 1 t6
    bne rel:OKB t6 t1
    add t5 t3 t3
    j OKE
    OKB:
    li 2 t6
    bne rel:OKE t6 t1
    add a2 t3 t3
    OKE:
    sd 0 t3 t0
    j S9
    OK9:
"));
$t =~ s/^(      prim0:\n        comment\n)/$1          with -O what sp is is kept through cc_push, cc_pop, cc_drop n (moved), cc_arg, cc_sysarg and the calls (optx_tab's names, optspk.pl)\n/m or die "optspk: prim0\n";
save();

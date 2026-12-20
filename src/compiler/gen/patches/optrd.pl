# optrd.pl: -O, a field of a local in a register loaded in place (lane S4),
# after optgl.pl, before optsh.pl; run with T=macros/<target>.ff.txt for
# each target (then make refresh), then on ttpc.ff (in src/compiler: it
# reads macros/<target>.ff.txt).
#
#   p->f with p a local in a register was V = p, then the load at V + d
#   (optidxn.pl's cc_lddx_X d): a move and the load. Stage D's optrh
#   (optrf.pl) holding the cc_ldr_i64 or cc_ldr_u64 r now takes a cc_lddx_X d
#   after it as cc_ldrd_X r d: V = the load at r + d (x86_64 movq 8(%rbx),
#   %rax; riscv64 ld a0, 8(s1); aarch64 ldur x0, [x19, #8]), the cc_lddx_X
#   macro with r in place of V as the address. d fits as it did.
#   x + y of two locals in registers was cc_ldr x, cc_setreg cc_l (stage
#   C's push and pop of it), cc_ldr y, cc_add: three moves and the add.
#   optrh holds the cc_ldr x and cc_setreg cc_l after it (optr_h 4); a
#   cc_ldr y after them makes them cc_ldrl_X x (optr_h 3: L = x, as
#   cc_ldr_X reads it; V is set by the next one), and with optr_h 3 a
#   cc_add is cc_raddrr x y: V = x + y (x86_64 leaq (%rbx,%r12), %rax;
#   riscv64 add a0, s1, s2; aarch64 add x0, x19, x20), L not x after it
#   (check-Ol's optlcheck.pl takes it as unknown, as after cc_j<cond>rr).
#   Anything else after optr_h 4 gets the cc_ldr and cc_setreg as they
#   were.
#   optsync.pl's list of the primitives that keep sp is made again, with
#   the macros added since optrf.pl (cc_ldrd_X, optgl.pl's cc_ldg_X).
#
# The decisions depend only on the primitives' names and arguments, the
# same in both passes. Not inside compile time; arm keeps no local in a
# register. Without -O every byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my @tx = qw(i8 i16 i32 i64 u8 u16 u32 u64);

# ---- the macros
if ($tf =~ m{(?:^|/)(x86_64|riscv64|aarch64|arm)\.ff\.txt$}) {
    my $k = $1;
    exit if $k eq 'arm';
    my $V = { x86_64 => 'rax', riscv64 => 'a0', aarch64 => 'x0' }->{$k};
    my $m = '';
    for my $x (@tx) {
        $t =~ /^  cc_lddx_$x:\n    d\n    (\S+)\n      d\n      \Q$V\E\n      (\S+)\n(?=  \S)/m or die "optrd: $k cc_lddx_$x not one load at V + d\n";
        $m .= "  cc_ldrd_$x:\n    r\n    d\n    $1\n      d\n      r\n      $2\n";
    }
    $m .= "  cc_raddrr:\n    r1\n    r2\n" . { x86_64 => "    leaq.x\n      0\n      r1\n      r2\n      1\n      rax\n",
        riscv64 => "    add\n      r1\n      r2\n      a0\n", aarch64 => "    add\n      r2\n      r1\n      x0\n" }->{$k};
    my $line = "    cc_ldrd_X r d, cc_raddrr r1 r2 (optrd.pl): V = the load at register r + d (as cc_lddx_X d, r in place of V), V = r1 + r2 (L not set).\n";
    $t =~ s/^(opt:\n  comment\n(?:    .*\n)+)/$1$line/m or die "optrd: no opt: group in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$m/m or die "optrd: no opt: group in $tf\n";
    save();
    exit;
}
for my $k (qw(x86_64 riscv64 aarch64)) {
    open my $h, '<', "macros/$k.ff.txt" or die "optrd: macros/$k.ff.txt: $!\n";
    local $/; my $s = <$h>;
    $s =~ /^  cc_raddrr:\n/m && $s =~ /^  cc_ldrd_u64:\n/m or die "optrd: macros/$k.ff.txt has no cc_ldrd_u64 (T=macros/<target>.ff.txt first)\n";
}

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
my $s12 = sub { join '', map { $_ . ('\x00' x (12 - length)) } @_ };
my %ro;
$ro{lddx} = xtab_add("    ascii\n      " . $s12->(map { "cc_lddx_$_" } @tx) . "\n");
$ro{ldrd} = xtab_add("    ascii\n      " . $s12->(map { "cc_ldrd_$_" } @tx) . "\n");
$ro{ldr} = xtab_add("    ascii\n      " . $s12->(qw(cc_ldr_i64 cc_ldr_u64)) . "\n");
$ro{ldrl} = xtab_add("    ascii\n      " . $s12->(qw(cc_ldrl_i64 cc_ldrl_u64)) . "\n");
$ro{add} = xtab_add("    ascii\n      cc_add\\x00\n");
$ro{raddrr} = xtab_add("    ascii\n      cc_raddrr\\x00\n");
my $dla = sub { my $c = shift; $c =~ s{^(\s*)la optrd:(\w+) (\S+)$}{$xadds->($1, $ro{$2} // die("optrd: $2\n"), $3)}mge; $c };

# ---- optsync's list again, with the new macros (as optrf.pl makes it)
{
    my (%all, %kill, %body);
    for my $k (qw(riscv64 x86_64 aarch64 arm)) {
        open my $h, '<', "macros/$k.ff.txt" or die "optrd: macros/$k.ff.txt: $!\n";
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
    die "optrd: cc_ldrd_X not kept by optsync\n" unless 8 == grep { /^cc_ldrd_/ } @keep;
    sub h { my $h = 0; $h = ($h * 31 + ord) & 0xffffffff for split //, $_[0]; $h & 511 }
    # (512 slots hold 511 names; past them the rest is left out here: optspt.pl makes the list again, of 1024 slots)
    @keep = @keep[0 .. 510] if @keep > 511;
    my (@slot, $blob, $off) = ((0) x 512);
    $blob = "\\x00"; $off = 1;
    for my $n (@keep) {
        my $i = h($n);
        $i = ($i + 1) & 511 while $slot[$i];
        $slot[$i] = $off;
        $blob .= "$n\\x00"; $off += length($n) + 1;
    }
    die "optrd: the names are past 32 KiB\n" if $off > 32767;
    my $tab = '';
    for my $d (0 .. 127) {
        my $v = join "", map { sprintf "%04x", $slot[4 * $d + 3 - $_] } 0 .. 3;
        $tab .= "    dword\n      0x$v\n";
    }
    my @nm;
    while (length $blob > 200) { $blob =~ s/^(.{180,200}?\\x00)//s or $blob =~ s/^(.{200})//s; push @nm, $1 }
    push @nm, $blob if length $blob;
    my $nm = join '', map { "    ascii\n      $_\n" } @nm;
    $t =~ s/^  opt_spnm:\n.*?^  opt_spht:\n(?:    dword\n      0x[0-9a-f]+\n){128}/  opt_spnm:\n$nm  align\n    8\n  opt_spht:\n$tab/ms or die "optrd: optsync's table\n";
}

# ---- optrh: a cc_lddx_X d after the cc_ldr held is cc_ldrd_X r d (RH5: the cc_ldrl held emitted, the fused one)
edit(\$t, 'optrh', asm(10, "
    beqz RH4 a0
"), asm(10, $dla->("
    bnez RH5 a0
    mv s4 a0
    la optrd:lddx a1
    li 12 a2
    li 8 a3
    call orin
    bltz RH4 a0
    slli 2 a0 t1
    slli 3 a0 t2
    add t1 t2 t1
    la optrd:ldrd s11
    add t1 s11 s11
")));
# ---- optrh: with optr_h 1 a cc_setreg cc_l is held too (4); anything but a cc_ldr after them emits them (RH4)
edit(\$t, 'optrh', asm(10, "
    li 2 t0
    beq rel:RH4 t0 s10
    li 1 t0
    bne rel:RH3 t0 s5
    mv s4 a0
"), asm(10, "
    li 2 t0
    beq rel:RH4 t0 s10
    li 4 t0
    beq rel:RH4 t0 s10
    li 1 t0
    bne rel:RH3 t0 s5
    li 1 t0
    bne rel:RS0 t0 s10
    beqz RS0 s9
    mv s4 a0
    la opt_setreg a2
    call cstreq
    beqz RS0 a0
    mv s9 a0
    la opt_l a2
    call cstreq
    beqz RS0 a0
    li 4 t1
    la optr_h t0
    sd 0 t1 t0
    li 1 a0
    leave8
") . asm(8, "
    RS0:
    mv s4 a0
"));
# ---- optrh: a cc_ldr after optr_h 4: the cc_ldr held and cc_setreg are cc_ldrl_X (2, then 3 as after a cc_ldrl)
edit(\$t, 'optrh', asm(8, "
    RHC:
    li 2 t0
"), asm(8, $dla->("
    RHC:
    li 4 t0
    bne rel:RHC4 t0 s10
    la optr_n t0
    ld 0 t0 a0
    la optrd:ldr a1
    li 12 a2
    li 2 a3
    call orin
    slli 2 a0 t1
    slli 3 a0 t2
    add t1 t2 t1
    la optrd:ldrl a0
    add t1 a0 a0
    la optr_ln t0
    sd 0 a0 t0
    la optr_r t0
    ld 0 t0 t1
    la optr_l t0
    sd 0 t1 t0
    li 2 s10
    RHC4:
    li 2 t0
")));
# ---- optrh: with optr_h 3 a cc_add is cc_raddrr r1 r2 (optrej: L not r1 after it)
edit(\$t, 'optrh', asm(8, "
    RH3:
    bnez RH4 s5
"), asm(8, $dla->("
    RH3:
    li 3 t0
    bne rel:RA0 t0 s10
    bnez RA0 s5
    mv s4 a0
    la optrd:add a2
    call cstreq
    beqz RA0 a0
    la optr_h t0
    sd 0 zero t0
    la optrd:raddrr a0
    li 2 a1
    la optr_l t0
    ld 0 t0 a2
    la optr_r t0
    ld 0 t0 a3
    li 0 a5
    call optrej
    li 1 a0
    leave8
    RA0:
    bnez RH4 s5
")));
# ---- optrfl: optr_h 4 holds no cc_ldrl
edit(\$t, 'optrfl', asm(8, "
    RL1:
    addi -16 sp sp
"), asm(8, "
    RL1:
    li 4 t2
    bne rel:RL4 t2 t1
    ret
    RL4:
    addi -16 sp sp
"));
# ---- optrf0: optr_h 4, the cc_setreg cc_l after the cc_ldr
edit(\$t, 'optrf0', asm(10, "
    beqz RF9 t1
    sd 0 zero t0
"), asm(10, "
    beqz RF9 t1
    sd 0 zero t0
    sd 8 t1 sp
"));
edit(\$t, 'optrf0', asm(10, "
    call optdem
") . asm(8, "
    RF9:
"), asm(10, "
    call optdem
    ld 8 sp t1
    li 4 t2
    bne rel:RF9 t2 t1
    la opt_setreg a0
    li 1 a1
    li 0 a2
    li 0 a3
    li 0 a4
    la opt_l a5
    call optdem
") . asm(8, "
    RF9:
"));
my $n = ($t =~ s/^(      optrh:\n        comment\n(?:          .*\n)*?          or with what is held one primitive, cc_ldrm_X r, )/$1cc_ldrd_X r d, cc_raddrr r1 r2 (optrd.pl), /m);
$n += ($t =~ s/^(      optrh:\n        comment\n          a0 1 where .*?, 3 both)\)/$1, 4 the cc_ldr and a cc_setreg cc_l (optrd.pl))/m);
$n == 2 or die "optrd: optrh's comment\n";
save();

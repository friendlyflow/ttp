# optxcheck.pl: a check build of -O (lane S3), never in ttpc.ff: make
# check-Ol runs it on the copy optlcheck.pl made (after optidx.pl; it reads
# macros/<target>.ff.txt of x86_64, riscv64 and aarch64), the ttpc it makes
# compiling with -O as ttpc does, byte for byte, but stopping where X may be
# read with a value it would not have without -O.
#
#   optidx.pl's primitives of an element (cc_leaix, cc_ldix_X; optidxn.pl's
#   cc_addsl) stand for li k into X, cc_mulx, cc_add (and li e into X,
#   cc_addx), those of a field (cc_addxd, optrf.pl's cc_raddxd, cc_lddx_X)
#   for li d into X, cc_addx: without -O X is k (or d, e) after them, with
#   -O what it was before. Each one marks X poisoned (xck_p); a primitive
#   that sets X clears it; one that reads X while it is poisoned stops ttpc with the
#   function's name (lck_fn, optlcheck.pl's). Every primitive emitted
#   (prim0's Z9) is checked, on x86_64, riscv64 and aarch64 (where optidx.pl
#   and optidxn.pl make them), outside compile time; each function starts
#   with X not poisoned. A label leaves it as it is (a reader after a label
#   stops even where the way into it set X).
#
#   Which primitive reads or sets X comes from the target's macros (lane S4:
#   each target's lists, xck_s): a macro reads it where its first use of X
#   (x86_64 r11, riscv64 t1, aarch64 x10 w10) reads it, sets it where that
#   first use writes it or a call comes first (a call leaves X unknown). On
#   x86_64 an operand before the last is read, the last too of an
#   instruction that is no mov, lea, set, pop and the like; a push and pop
#   of it are no use. On riscv64 and aarch64 the last operand is written but
#   by a store, a compare or a branch, an operand before it read. cc_setreg,
#   cc_li_* with cc_x or X's name set it, cc_getreg, cc_addreg, cc_subreg
#   of it read it (by its name, or its register number: 11, 6, 10); a macro
#   whose first parameter is a register it writes first sets it, given X's
#   number (cc_rv_ld8 6 368 sets t1).
#
# progs/cOxcheck.ff, which reads r11 after a[i], must stop it.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# (each target's X: its names and number, and which of its instructions write their last operand)
my %tg = (x86_64 => [3, qr/^r11[dwb]?$/, 11, [qw(r11 r11d r11w r11b)]],
    riscv64 => [4, qr/^t1$/, 6, ['t1']], aarch64 => [2, qr/^[xw]10$/, 10, [qw(x10 w10)]]);
my (%rd, %wr, %pwr);
for my $k (sort keys %tg) {
    my ($abi, $X) = @{ $tg{$k} };
    my %mac;
    open my $h, '<', "macros/$k.ff.txt" or die "optxcheck: macros/$k.ff.txt: $!\n";
    my ($g, $m);
    while (<$h>) {
        chomp;
        if (/^(\S+):$/) { $g = $1; $m = undef; next }
        if (/^  (\S+):$/) { $m = ($g eq 'c' || $g eq 'opt') ? $1 : undef; $mac{$m} = [] if defined $m; next }
        next unless defined $m;
        if (/^    (\S+)$/) { push @{ $mac{$m} }, [$1] }
        elsif (/^      (\S+)$/ && @{ $mac{$m} }) { push @{ $mac{$m}[-1] }, $1 }
    }
    close $h;
    my (@readers, @setters, @psetters);
    for my $m (sort keys %mac) {
        my $saved = 0;
        # (its first parameter, where it is the register an instruction writes, before any other use: cc_rv_ld8 6 368 sets t1;
        # one read is not taken, an immediate would look the same)
        my @ps = map { $_->[0] } grep { @$_ == 1 } @{ $mac{$m} }[0 .. ((grep { @{ $mac{$m}[$_] } > 1 } 0 .. $#{ $mac{$m} })[0] // 0) - 1];
        if (@ps) {
            for my $i (@{ $mac{$m} }) {
                my ($op, @a) = @$i;
                next if $op eq 'comment';
                my @l = grep { $a[$_] eq $ps[0] } 0 .. $#a;
                next unless @l;
                my $w = $k eq 'x86_64' ? $op =~ /^(mov|lea|set|pop|cvt|movz|movs)/ && $op !~ /\.mr|\.xr|\.pr/
                    : $op !~ ($k eq 'riscv64' ? qr/^(s[bhwd]|fs[wd]|b|j|amo|sc\.)/ : qr/^(st|cmp|cmn|tst|ccmp|fcmp|b|cb|tb)/);
                push @psetters, $m if $w && $op !~ /^(dword|word|half|byte|ascii|align)$/ && !grep { $_ < $#a } @l;
                last;
            }
        }
        for my $i (@{ $mac{$m} }) {
            my ($op, @a) = @$i;
            next if $op eq 'comment';
            my @l = grep { $a[$_] =~ $X } 0 .. $#a;
            # (a call leaves X unknown: x86_64 call, riscv64 jal and jalr but to zero, aarch64 bl and blr)
            if (!@l) { if ($op =~ /^call/ || ($op =~ /^(jal|jalr)$/ && ($a[-1] // '') ne 'zero') || $op =~ /^(bl|blr)$/) { push @setters, $m; last } next }
            if ($k eq 'x86_64') {
                if ($op =~ /^push/) { $saved = 1; next }
                if ($op =~ /^pop/ && $saved) { next }
                my $w = $op =~ /^(mov|lea|set|pop|cvt|movz|movs|bsf|bsr|popcnt|lzcnt|tzcnt)/ && $op !~ /\.mr|\.xr|\.pr/;
                if (grep { $_ < $#a } @l) { push @readers, $m } elsif ($w) { push @setters, $m } else { push @readers, $m }
            } else {
                # (the last operand is written, but by a store, a compare or a branch; an operand before it is read)
                my $nw = $k eq 'riscv64' ? qr/^(s[bhwd]|fs[wd]|b|j|amo|sc\.)/ : qr/^(st|cmp|cmn|tst|ccmp|fcmp|b|cb|tb)/;
                if (grep { $_ < $#a } @l) { push @readers, $m } elsif ($op !~ $nw) { push @setters, $m } else { push @readers, $m }
            }
            last;
        }
    }
    die "optxcheck: $k cc_mulx is not a reader\n" unless grep { $_ eq 'cc_mulx' } @readers;
    ($rd{$k}, $wr{$k}, $pwr{$k}) = (\@readers, \@setters, \@psetters);
    die "optxcheck: no cc_leaix (optidx.pl first)\n" if $k eq 'x86_64' && !$mac{cc_leaix};
    print STDERR "optxcheck $k: readers @readers\noptxcheck $k: setters @setters\noptxcheck $k: setters by the first argument @psetters\n" if $ENV{OPTXCHECK_LIST};
}
my $tab = sub { my @n = @_; my @l; my $s = ''; for (@n) { $s .= "$_\\x00"; if (length $s > 180) { push @l, $s; $s = '' } } push @l, $s . '\x00'; join '', map { "    ascii\n      $_\n" } @l };

# ---- the variable and the names (at the start of the top's layer 4, the variables' last one, which has room:
# layer 3, optc_s's, is full with them)
once(\$t, "\n4:\n", "\n4:\n  xck_p:\n    reserve\n      8\n  xck_s:\n    reserve\n      40\n", 'layer 4');
my $msg = 'ttpc: -O check: X read where an element\'s lea or load (optidx.pl) left it other than it was, in: ';
(my $msgt = $msg) =~ s/ $/\\x20\\x00/;
# (in optidx.pl's optx_tab, its lists at offsets: layers 1 and 2 are full)
my @xt = ([xck_msg => $msgt],
    [xck_pw => $tab->(qw(cc_setreg cc_li_pos cc_li_neg cc_li_big cc_li_pos32 cc_li_neg32))],
    [xck_pr => $tab->(qw(cc_getreg cc_addreg cc_subreg))],
    [xck_fu => $tab->('cc_leaix', 'cc_addxd', 'cc_raddxd', 'cc_ptrd1', 'cc_ptrdp', 'cc_addsl', map { ("cc_ldix_$_", "cc_lddx_$_") } qw(i8 i16 i32 i64 u8 u16 u32 u64))],
    map { my $k = $_; (["xck_xr_$tg{$k}[0]" => $tab->('cc_x', @{ $tg{$k}[3] })], ["xck_wr_$tg{$k}[0]" => $tab->(@{ $wr{$k} })], ["xck_rd_$tg{$k}[0]" => $tab->(@{ $rd{$k} })], ["xck_qw_$tg{$k}[0]" => $tab->(@{ $pwr{$k} })]) } sort keys %tg);
my (%xoff, $xo);
$xo = 0;
for (@xt) {
    $xoff{$_->[0]} = $xo;
    my $v = $_->[1];
    $v = "    ascii\n      $v\n" unless $v =~ /^    ascii/;
    $_->[1] = $v;
    for my $l ($v =~ /^      (.*)$/mg) { (my $b = $l) =~ s/\\x[0-9a-f]{2}/X/g; $xo += length $b }
}
# (what is appended to optx_tab is at its offset: a byte each escape of FF.pm's, \\ \n \xNN)
my $xbase = do {
    $t =~ /^  optx_tab:\n((?:    ascii\n      .*\n)+)/m or die "optxcheck: no optx_tab (optidx.pl first)\n";
    my ($end, $body) = ($+[1], $1);
    my $off = 0;
    for my $l ($body =~ /^      (.*)$/mg) { next if $l eq '\e'; (my $b = $l) =~ s/\\(?:\\|n|x[0-9a-fA-F]{2})/X/g; $off += length $b }
    substr($t, $end, 0) = join('', map { $_->[1] } @xt);
    $off;
};
my $xadd = sub { my ($i, $o, $r) = @_; my $c = "${i}la optx_tab $r\n"; while ($o > 2000) { $c .= "${i}addi 2000 $r $r\n"; $o -= 2000 } "$c${i}addi $o $r $r" };
my $xla = sub { my $c = shift; $c =~ s/^(\s*)la (xck_(?:msg|pw|pr|fu|xr_\d|wr_\d|rd_\d|qw_\d)) (\S+)$/$xadd->($1, $xbase + $xoff{$2}, $3)/mge; $c };

# ---- prim0: each primitive emitted checked (before optlcheck's own)
edit(\$t, 'prim0', "        Z9:\n", "        Z9:\n" . asm(8, "
    addi -64 sp sp
    sd 0 ra sp
    sd 8 a0 sp
    sd 16 a1 sp
    sd 24 a2 sp
    sd 32 a3 sp
    sd 40 a4 sp
    sd 48 a5 sp
    call xckprim
    ld 0 sp ra
    ld 8 sp a0
    ld 16 sp a1
    ld 24 sp a2
    ld 32 sp a3
    ld 40 sp a4
    ld 48 sp a5
    addi 64 sp sp
"));

# ---- fnbody: X not poisoned
edit(\$t, 'fnbody', "        enter8\n        mv\n          a0\n          s4\n", "        enter8\n        mv\n          a0\n          s4\n" . asm(8, "
    la xck_p t0
    sd 0 zero t0
"));

my $f = fn('xckprim', $xla->("
    enter8
    mv a0 s4
    mv a2 s6
    mv a5 s9
    la opt_on t0
    ld 0 t0 t0
    beqz XK9 t0
    la ccs t0
    ld CC_jit t0 t0
    bnez XK9 t0
    la targ_abi t0
    ld 0 t0 t1
    la xck_s t0
    li 3 t2
    beq rel:XKS3 t2 t1
    li 4 t2
    beq rel:XKS4 t2 t1
    li 2 t2
    beq rel:XKS2 t2 t1
    j XK9
    XKS3:
    la xck_rd_3 t1
    sd 0 t1 t0
    la xck_wr_3 t1
    sd 8 t1 t0
    la xck_xr_3 t1
    sd 16 t1 t0
    li 11 t1
    sd 24 t1 t0
    la xck_qw_3 t1
    sd 32 t1 t0
    j XKS9
    XKS4:
    la xck_rd_4 t1
    sd 0 t1 t0
    la xck_wr_4 t1
    sd 8 t1 t0
    la xck_xr_4 t1
    sd 16 t1 t0
    li 6 t1
    sd 24 t1 t0
    la xck_qw_4 t1
    sd 32 t1 t0
    j XKS9
    XKS2:
    la xck_rd_2 t1
    sd 0 t1 t0
    la xck_wr_2 t1
    sd 8 t1 t0
    la xck_xr_2 t1
    sd 16 t1 t0
    li 10 t1
    sd 24 t1 t0
    la xck_qw_2 t1
    sd 32 t1 t0
    j XKS9
    XKS9:
    la xck_p t0
    ld 0 t0 t0
    beqz XK2 t0
    mv s4 a0
    la xck_s t0
    ld 0 t0 a1
    call lckin
    bnez XKD a0
    mv s4 a0
    la xck_pr a1
    call lckin
    beqz XK2 a0
    bnez XK1 s9
    la xck_s t0
    ld 24 t0 t0
    beq rel:XKD t0 s6
    j XK2
    XK1:
    mv s9 a0
    la xck_s t0
    ld 16 t0 a1
    call lckin
    bnez XKD a0
    XK2:
    mv s4 a0
    la xck_s t0
    ld 8 t0 a1
    call lckin
    bnez XK3 a0
    bnez XKW s9
    mv s4 a0
    la xck_s t0
    ld 32 t0 a1
    call lckin
    beqz XKW a0
    la xck_s t0
    ld 24 t0 t0
    beq rel:XK3 t0 s6
    XKW:
    mv s4 a0
    la xck_pw a1
    call lckin
    beqz XK4 a0
    bnez XK5 s9
    la xck_s t0
    ld 24 t0 t0
    beq rel:XK3 t0 s6
    j XK4
    XK5:
    mv s9 a0
    la xck_s t0
    ld 16 t0 a1
    call lckin
    beqz XK4 a0
    XK3:
    la xck_p t0
    sd 0 zero t0
    XK4:
    mv s4 a0
    la xck_fu a1
    call lckin
    beqz XK9 a0
    la xck_p t0
    li 1 t1
    sd 0 t1 t0
    XK9:
    leave8
    XKD:
    la xck_msg a1
    li " . length($msg) . " a2
    la lck_fn t0
    ld 0 t0 t0
    ld NODE_content t0 a3
    lbu NODE_content_len t0 a4
    j die_name
"), 6);
$f =~ s/^(      xckprim:\n)/$1        comment\n          -O's check of X (optxcheck.pl), prim0's a0..a5 the primitive emitted: on x86_64, riscv64 and aarch64 (xck_s: the target's lists, X's number, the setters by the first argument)\n          stops where it reads X poisoned (xck_p), clears it where it sets X, poisons it after an element's lea or load of optidx.pl (optidxn.pl's too)\n/m;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

# optlp.pl: -O, arm's 64-bit locals by one fp-relative load or store
# pair (lane S4), after optvd.pl; run with T=macros/arm.ff.txt (then make
# refresh), then on ttpc.ff.
#
#   On arm an i64 or u64 is a pair (V r0 with r1, L r12 with lr): a local
#   of 8 bytes is cc_li off V, cc_addfp, cc_load_p (movw, movt, add r0, fp,
#   r0, ldr r1, [r0, #4], ldr r0, [r0]) and stage B (opt.pl, optwide.pl)
#   left it so: its tables (opt_lds, opt_sts) hold only the scalar loads
#   and stores, and stages C and E read them too. In headers under qemu
#   that is about 30% of arm's instructions. Stage B now takes cc_load_p
#   after li and cc_addfp (kind 12 of SEL) and cc_store_p after li into L
#   and cc_addfp_l (kind 13): cc_ldfp_p off (ldr r1, [fp, #off+4], ldr r0,
#   [fp, #off]) and cc_stfp_p off (str r0, str r1), off in -4091..4091
#   (off + 4 is the high word's: ldr's 12 bits), else cc_ldfx_p and
#   cc_stfx_p (movw, movt into r0 or r12, add fp, the two loads or stores:
#   as before, one name). The names are found by their text (cstreq): the
#   tables of the other stages stay as they are. Only on arm (targ_abi 1):
#   the 64-bit targets' pairs (__int128) keep li, add and the pair's load
#   or store; the macros are arm's alone. arm keeps no pair in a register
#   (optreg.pl), so ormap binds none of these locals.
#
# The decisions depend only on the primitives' names and li's values
# (frame offsets, known in both passes): pass 1 and 2 make the same. Not
# inside compile time (opt holds nothing there). Without -O every byte is
# as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# ---- the macros (T=macros/arm.ff.txt; the other targets have no pairs)
if ($tf =~ m{macros/} && $tf =~ m{(?:^|/)(\w+)\.ff\.txt$}) {
    exit unless $1 eq 'arm';
    my $m = "  cc_ldfp_p:\n    off\n    ldr\n      addi\n        4\n        off\n        a0\n      r11\n      r1\n    ldr\n      off\n      r11\n      r0\n"
        . "  cc_stfp_p:\n    off\n    str\n      off\n      r11\n      r0\n    str\n      addi\n        4\n        off\n        a0\n      r11\n      r1\n"
        . "  cc_ldfx_p:\n    off\n    movw\n      lo16\n        off\n      r0\n    movt\n      hi16\n        off\n      r0\n    add\n      r0\n      r11\n      r0\n"
        . "    ldr\n      4\n      r0\n      r1\n    ldr\n      0\n      r0\n      r0\n"
        . "  cc_stfx_p:\n    off\n    movw\n      lo16\n        off\n      r12\n    movt\n      hi16\n        off\n      r12\n    add\n      r12\n      r11\n      r12\n"
        . "    str\n      0\n      r12\n      r0\n    str\n      4\n      r12\n      r1\n";
    die "optlp: $tf has cc_ldfp_p already\n" if $t =~ /^  cc_ldfp_p:$/m;
    # the bodies as cc_addfp, cc_addfp_l, cc_load_p and cc_store_p have them
    $t =~ /^  cc_addfp:\n    add\n      r0\n      r11\n      r0\n/m or die "optlp: cc_addfp is not add r0 r11 r0\n";
    $t =~ /^  cc_addfp_l:\n    add\n      r12\n      r11\n      r12\n/m or die "optlp: cc_addfp_l is not add r12 r11 r12\n";
    $t =~ /^  cc_load_p:\n    ldr\n      4\n      r0\n      r1\n    ldr\n      0\n      r0\n      r0\n/m or die "optlp: cc_load_p\n";
    $t =~ /^  cc_store_p:\n    str\n      0\n      r12\n      r0\n    str\n      4\n      r12\n      r1\n/m or die "optlp: cc_store_p\n";
    my $c = "    cc_ldfp_p off, cc_stfp_p off (optlp.pl): V = the pair at FP + off, [FP + off] = V, as cc_li off, cc_addfp, cc_load_p and cc_store_p do (off in -4091..4091: off + 4 is the high word's);\n    cc_ldfx_p, cc_stfx_p the same for any offset (movw + movt into r0 or r12, add, the two loads or stores).\n";
    $t =~ s{^(opt:\n  comment\n(?:    .*\n)+)}{$1$c}m or die "optlp: no opt group comment in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$m/m or die "optlp: no opt: group in $tf\n";
    save();
    exit;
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
my $nm = xtab_add("    ascii\n      cc_load_p\\x00cc_store_p\\x00\n");
# (li32 and add: stage B runs this for every primitive of its state 2)
my $ldp = "la optx_tab a2\nli32 $nm t0\nadd t0 a2 a2";
my $stp = "la optx_tab a2\nli32 " . ($nm + 10) . " t0\nadd t0 a2 a2";

# (optreg.pl's or_names, the names of its lists: appended at its end, at its offset; optx_tab has no room for them,
# check-Ol's optlcheck.pl adds to it)
sub names_add {
    my ($asc) = @_;
    $t =~ /^  or_names:\n((?:    ascii\n      .*\n)+)/m or die "optlp: no or_names\n";
    my ($end, $body) = ($+[1], $1);
    my $off = 0;
    for my $l ($body =~ /^      (.*)$/mg) { (my $b = $l) =~ s/\\(?:\\|n|x[0-9a-fA-F]{2})/X/g; $off += length $b }
    substr($t, $end, 0) = $asc;
    $off;
}

# ormap (optreg.pl) stops ttpc at a name its lists do not know while V holds a register local's address: arm's
# lists (orsel's OS1: or_pvw, or_pvr, or_plw, offsets in or_names) made again at or_names' end with the new names
# (cc_ldfp_p, cc_ldfx_p write V; cc_stfp_p, cc_stfx_p read it; cc_stfx_p writes L, r12, first)
{
    my ($nb) = $t =~ /^  or_names:\n((?:    ascii\n      .*\n)+)/m or die "optlp: no or_names\n";
    my $blob = join '', map { my $l = $_; $l =~ s{\\(?:x([0-9a-fA-F]{2})|(n)|(\\))}{defined $1 ? chr hex $1 : defined $2 ? "\n" : "\\"}ge; $l } $nb =~ /^      (.*)$/mg;
    my $from = index($t, "        OS1:\n");
    die "optlp: no orsel OS1\n" if $from < 0 || index($t, "        OS1:\n", $from + 1) >= 0;
    my $end = index($t, "        ret\n", $from);
    $end = index($t, "          ret\n", $from) if $end < 0 || index($t, "          ret\n", $from) < $end;
    my $os1 = substr($t, $from, $end - $from);
    my %add = (vw => [qw(cc_ldfp_p cc_ldfx_p)], vr => [qw(cc_stfp_p cc_stfx_p)], lw => [qw(cc_stfx_p)]);
    for my $k (qw(vw vr lw)) {
        $os1 =~ /((?:          la\n            or_names\n            t1\n)(?:          addi\n            (\d+)\n            t1\n            t1\n)+)(          la\n            or_p$k\n            t2\n)/
            or die "optlp: orsel OS1: no or_p$k\n";
        my ($seq, $set) = ($1, $3);
        my $off = 0; $off += $_ for $seq =~ /^            (\d+)$/mg;
        my @n;
        my $i = $off;
        while (1) { my $z = index($blob, "\0", $i); my $n = substr($blob, $i, $z - $i); last if $n eq ''; push @n, $n; $i = $z + 1 }
        die "optlp: arm's or_p$k is empty\n" unless @n;
        for my $a (@{ $add{$k} }) { die "optlp: $a is in arm's or_p$k already\n" if grep { $_ eq $a } @n; push @n, $a }
        # (packed: up to 240 bytes a node, each name whole)
        my @l = (''); for (@n, '') { push @l, '' if length($l[-1]) + length($_) + 1 > 240; $l[-1] .= $_ . "\0" }
        my $o = names_add(join '', map { "    ascii\n      " . s/\0/\\x00/gr . "\n" } @l);
        $os1 =~ s/\Q$seq$set\E/asm(10, "la or_names t1\nli32 $o t3\nadd t3 t1 t1") . $set/e or die;
    }
    substr($t, $from, $end - $from) = $os1;
}

# the forms' tables (12 bytes a name, SEL's kind * 12): kinds 12 and 13, a second ascii of each
# (aarch64's cc_ldfm_* never see a pair: its entries are the fx names)
my $s12 = sub { join '', map { $_ . ('\x00' x (12 - length)) } @_ };
for ([opt_fps => 'fp'], [opt_fms => 'fx'], [opt_fxs => 'fx']) {
    my ($l, $p) = @$_;
    $t =~ s/^(  $l:\n    ascii\n      .*\n)/$1    ascii\n      @{[$s12->("cc_ld${p}_p", "cc_st${p}_p")]}\n/m or die "optlp: no $l\n";
}

# stage B: cc_load_p after li off V, cc_addfp (kind 12); cc_store_p after li off L, cc_addfp_l held as the stores are, at
# the L-setter kind 13 (FIND in opt_sts gives -1 for it: 5 + 8)
edit(\$t, 'opt', asm(10, "
    beqz B21 a0
    mv s4 a0
    la opt_lds a1
    call FIND
    bltz BM a0
"), asm(10, "
    beqz B21 a0
    la targ_abi t0
    ld 0 t0 t0
    li 1 t1
    bne rel:LP1 t1 t0
    mv s4 a0
    $ldp
    call cstreq
    beqz LP1 a0
    li 12 a0
    j LP2
") . asm(8, "
    LP1:
    mv s4 a0
    la opt_lds a1
    call FIND
    bltz BM a0
    LP2:
"), asm(8, "
    B21:
    mv s4 a0
    la opt_sts a1
"), asm(8, "
    B21:
    la targ_abi t0
    ld 0 t0 t0
    li 1 t1
    bne rel:LP4 t1 t0
    mv s4 a0
    $stp
    call cstreq
    bnez BA a0
") . asm(8, "
    LP4:
    mv s4 a0
    la opt_sts a1
"), asm(10, "
    la opt_sts a1
    call FIND
    addi 8 a0 a0
"), asm(10, "
    la opt_sts a1
    call FIND
    bgez LP3 a0
    li 5 a0
") . asm(8, "
    LP3:
    addi 8 a0 a0
"), asm(10, "
    li32 3548 t1
    srl a0 t1 t1
    andi 1 t1 t1
    beqz S2 t1
    li32 4095 t4
"), asm(10, "
    li32 15836 t1
    srl a0 t1 t1
    andi 1 t1 t1
    beqz S2 t1
    li32 4095 t4
    li 12 t1
    blt rel:S2 t1 a0
    li32 4091 t4
"));
$t =~ s/^(      opt:\n        comment\n)/$1          with -O on arm stage B makes a pair's local one cc_ldfp_p or cc_stfp_p (optlp.pl)\n/m or die "optlp: opt's comment\n";
save();

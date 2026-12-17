# optspf.pl: -O, syncsp's li and cc_spfp as one instruction (lane S4,
# item 3), after optu.pl; run with T=macros/<target>.ff.txt for each target
# (then make refresh), then on ttpc.ff (in src/compiler: it reads
# macros/<target>.ff.txt).
#
#   syncsp sets sp = FP - depth: li of -depth into L, then cc_spfp (sp = FP
#   + L): x86_64 mov $N,%r10 and lea (%rbp,%r10),%rsp, riscv64 li and add,
#   aarch64 mov and add, arm movw, movt and add; 5 to 11% of what -O's
#   programs run (before a call, after a label). Where optsync.pl emits them
#   (prim0, sp not known to be that already) with -O the li is held
#   (opt_spfu, its primitive in optf_buf) where N fits the target's one
#   instruction, and the cc_spfp after it is cc_spfpi N: x86_64 lea
#   N(%rbp),%rsp (any N of 32 bits), riscv64 addi sp,s0,N (-2048..2047),
#   aarch64 sub sp,x29,#-N (-4095..0), arm sub sp,r11,#-N (-N 0..255, or a
#   multiple of 4 up to 1020: cc_spfpi4 -N/4, rotated). Any other primitive
#   after the li (none comes: syncsp emits the two together) gets the li
#   first, as it was. L is not N after them (check-Ol's optlcheck.pl takes
#   them as optimm's: nothing may read L after them before it sets L).
#
# The decisions depend only on the li's value, what sp is known to be and
# the target, the same in both passes. Not inside compile time (prim0 runs
# no -O there). Without -O every byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# ---- the macros
my %m = (x86_64 => [["leaq.m value rbp rsp"]], riscv64 => [["addi value s0 sp"]], aarch64 => [["subi value x29 sp"]],
    arm => [["subi 0 value r11 sp"], ["subi 30 value r11 sp"]]);
my %say = (x86_64 => 'lea N(%rbp),%rsp', riscv64 => 'addi sp,s0,N, N -2048..2047', aarch64 => 'sub sp,x29,#value, value -N 0..4095',
    arm => 'sub sp,r11,#value, value -N 0..255; cc_spfpi4 value: value -N/4 rotated (#value*4), -N a multiple of 4 up to 1020');
if ($tf =~ m{(?:^|/)(x86_64|riscv64|aarch64|arm)\.ff\.txt$}) {
    my $k = $1;
    my $mm = fn('cc_spfpi', "value\n$m{$k}[0][0]");
    $mm .= fn('cc_spfpi4', "value\n$m{$k}[1][0]") if $m{$k}[1];
    my $line = "    cc_spfpi value (optspf.pl): sp = FP + N in one instruction, syncsp's li of N into L and cc_spfp ($say{$k}); L is not N after it.\n";
    $t =~ s/^(opt:\n  comment\n(?:    .*\n)+)/$1$line/m or die "optspf: no opt: group in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$mm/m or die "optspf: no opt: group in $tf\n";
    save();
    exit;
}
for my $k (sort keys %m) {
    open my $h, '<', "macros/$k.ff.txt" or die "optspf: macros/$k.ff.txt: $!\n";
    local $/; my $s = <$h>;
    $s =~ /^  cc_spfpi:\n/m or die "optspf: macros/$k.ff.txt has no cc_spfpi (T=macros/<target>.ff.txt first)\n";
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
my $o1 = xtab_add("    ascii\n      cc_spfpi\\x00\n");
my $o4 = xtab_add("    ascii\n      cc_spfpi4\\x00\n");

# ---- the variables
once(\$t, "  optc_s:\n    reserve\n      8\n", "  optc_s:\n    reserve\n      8\n  opt_spfu:\n    reserve\n      8\n  optf_buf:\n    reserve\n      48\n", 'optc_s');

# ---- prim0's S2 (syncsp's li to be emitted): held where N fits the target's cc_spfpi
edit(\$t, 'prim0', "          la\n            cc_names\n            a0\n          add\n            t1\n            a0\n            a0\n          j\n            S9\n        S1:\n",
    "          la\n            cc_names\n            a0\n          add\n            t1\n            a0\n            a0\n" . asm(10, "
    la targ_abi t0
    ld 0 t0 t0
    li 3 t2
    bne rel:SF4 t2 t0
    slli 32 a2 t2
    srai 32 t2 t2
    beq rel:SFH t2 a2
    j S9
    SF4:
    li 4 t2
    bne rel:SF2 t2 t0
    li -2048 t2
    blt rel:S9 t2 a2
    li 2047 t2
    blt rel:S9 a2 t2
    j SFH
    SF2:
    li 2 t2
    bne rel:SF1 t2 t0
    sub a2 zero t2
    srai 12 t2 t2
    bnez S9 t2
    j SFH
    SF1:
    blt rel:S9 a2 zero
    li -255 t2
    bge rel:SFH t2 a2
    li -1020 t2
    blt rel:S9 t2 a2
    andi 3 a2 t2
    bnez S9 t2
    SFH:
    la optf_buf t0
    sd 0 a0 t0
    sd 8 a1 t0
    sd 16 a2 t0
    sd 24 a3 t0
    sd 32 a4 t0
    sd 40 a5 t0
    li 1 t2
    la opt_spfu t0
    sd 0 t2 t0
    ret
") . "          j\n            S9\n        S1:\n");

# ---- S4 (cc_spfp after syncsp's li): cc_spfpi where the li is held
edit(\$t, 'prim0', "          la\n            opt_spk\n            t0\n          sd\n            0\n            t1\n            t0\n          j\n            S9\n        S5:\n",
    "          la\n            opt_spk\n            t0\n          sd\n            0\n            t1\n            t0\n" . asm(10, "
    la opt_spfu t0
    ld 0 t0 t1
    beqz S9 t1
    sd 0 zero t0
    la opt_spnew t0
    ld 0 t0 a2
    li 1 a1
    li 0 a5
" . $xadds->('    ', $o1, 'a0') . "
    la targ_abi t0
    ld 0 t0 t0
    li 2 t2
    blt rel:S9 t0 t2
    sub a2 zero a2
    li 1 t2
    bne rel:S9 t2 t0
    li 255 t2
    bge rel:S9 a2 t2
    srai 2 a2 a2
" . $xadds->('    ', $o4, 'a0') . "
") . "          j\n            S9\n        S5:\n");

# ---- S3 (any other primitive): the li held first, as it was
edit(\$t, 'prim0', "        S3:\n", asm(8, "
    S3:
    la opt_spfu t0
    ld 0 t0 t1
    beqz S3K t1
    sd 0 zero t0
    addi -64 sp sp
    sd 0 ra sp
    sd 8 a0 sp
    sd 16 a1 sp
    sd 24 a2 sp
    sd 32 a3 sp
    sd 40 a4 sp
    sd 48 a5 sp
    la optf_buf t0
    ld 0 t0 a0
    ld 8 t0 a1
    ld 16 t0 a2
    ld 24 t0 a3
    ld 32 t0 a4
    ld 40 t0 a5
    call prim0
    ld 0 sp ra
    ld 8 sp a0
    ld 16 sp a1
    ld 24 sp a2
    ld 32 sp a3
    ld 40 sp a4
    ld 48 sp a5
    addi 64 sp sp
    S3K:
"));
$t =~ s/^(      prim0:\n        comment\n)/$1          with -O syncsp's li and cc_spfp are cc_spfpi N where N fits (optspf.pl)\n/m or die;

# ---- each pass and generic's compile: none held
my $n = ($t =~ s/^( +)(la\n\1  optc_s\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n\1la\n\1  optd_s\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n)/$1 . $2 . "$1la\n$1  opt_spfu\n$1  t0\n$1sd\n$1  0\n$1  zero\n$1  t0\n"/mge);
$n == 2 or die "optspf: the resets: $n\n";
save();

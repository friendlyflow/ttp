# optfa.pl: -O, a local's address in one instruction (lane S4), after
# optck.pl; run with T=macros/<target>.ff.txt for each target, then on
# ttpc.ff (in src/compiler: it reads macros/<target>.ff.txt).
#
#   A local's address (&x, an array's start) is an li of its offset off
#   into V, then cc_addfp (V = FP + V): riscv64 li and add, aarch64 mov and
#   add, x86_64 mov and add, arm movw, movt and add (3 to 4% of arm's
#   sha256sum). Stage E (optbj.pl) now holds a cc_li_neg into V where off
#   fits the target's one instruction (state 10, optck_v +8: the li's
#   a0..a5); a cc_addfp after it is cc_fpa value: x86_64 lea off(%rbp),%rax
#   (any off of 32 bits), riscv64 addi a0,s0,off (-2048..2047), aarch64
#   sub x0,x29,#-off (-4095..0), arm sub r0,r11,#-off (-off 0..255, or a
#   multiple of 4 up to 1020: cc_fpa4 -off/4, rotated). Anything else, or a
#   flush, gets the li first, as it was (optckf). L is as it was.
#   par_vars gets an align 8 before it: the tables before it, made from the
#   macros, are no longer a multiple of 8 long, and arm's -j shares it by
#   ldrexd and strexd (a bus error where it is not 8-aligned).
#
# The decisions depend only on the primitives' names, the li's value and
# the target, the same in both passes. Not inside compile time. Without -O
# every byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# ---- the macros
my %m = (x86_64 => ["leaq.m value rbp rax"], riscv64 => ["addi value s0 a0"], aarch64 => ["subi value x29 x0"],
    arm => ["subi 0 value r11 r0", "subi 30 value r11 r0"]);
my %say = (x86_64 => 'lea off(%rbp),%rax, value off', riscv64 => 'addi a0,s0,off, value off -2048..2047',
    aarch64 => 'sub x0,x29,#value, value -off 0..4095',
    arm => 'sub r0,r11,#value, value -off 0..255; cc_fpa4 value: value -off/4 rotated (#value*4), -off a multiple of 4 up to 1020');
if ($tf =~ m{(?:^|/)(x86_64|riscv64|aarch64|arm)\.ff\.txt$}) {
    my $k = $1;
    my $mm = fn('cc_fpa', "value\n$m{$k}[0]");
    $mm .= fn('cc_fpa4', "value\n$m{$k}[1]") if $m{$k}[1];
    my $line = "    cc_fpa value (optfa.pl): V = FP + off in one instruction, an li of off into V and cc_addfp ($say{$k}).\n";
    $t =~ s/^(opt:\n  comment\n(?:    .*\n)+)/$1$line/m or die "optfa: no opt: group in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$mm/m or die "optfa: no opt: group in $tf\n";
    # (x86_64: its twin in the group short, as optsh.pl makes them: its table is made from the macros at its turn)
    if ($k eq 'x86_64') {
        $t =~ s/^(short:\n(?:  .*\n)+)/$1 . fn('cc_fpa_s1', "value\nleaq.m8 value rbp rax")/me or die "optfa: no short: group in $tf\n";
    }
    save();
    exit;
}
for my $k (sort keys %m) {
    open my $h, '<', "macros/$k.ff.txt" or die "optfa: macros/$k.ff.txt: $!\n";
    local $/; my $s = <$h>;
    $s =~ /^  cc_fpa:\n/m or die "optfa: macros/$k.ff.txt has no cc_fpa (T=macros/<target>.ff.txt first)\n";
}

# (optreg.pl's or_names: appended at its end, at its offset)
sub names_add {
    my ($asc) = @_;
    $t =~ /^  or_names:\n((?:    ascii\n      .*\n)+)/m or die "optfa: no or_names\n";
    my ($end, $body) = ($+[1], $1);
    my $off = 0;
    for my $l ($body =~ /^      (.*)$/mg) { (my $b = $l) =~ s/\\(?:\\|n|x[0-9a-fA-F]{2})/X/g; $off += length $b }
    substr($t, $end, 0) = $asc;
    $off;
}
my $base = names_add("    ascii\n      cc_fpa\\x00cc_fpa4\\x00\n");
my $la = sub { my ($o, $r) = @_; "la or_names $r\nli32 " . ($base + $o) . " t3\nadd t3 $r $r" };

{
    my ($fa, $ta) = find(\$t, 'opte');
    die "optfa: opte has EKA labels\n" if substr($t, $fa, $ta - $fa) =~ /^ +EK[AB]:$/m;
    die "optfa: optck.pl first\n" unless substr($t, $fa, $ta - $fa) =~ /^ +EK9:$/m;
}
# ---- opte: state 10 (the li held), cc_addfp after it
edit(\$t, 'opte', asm(8, "
    li 9 t3
    beq rel:EK9 t3 t2
"), asm(8, "
    li 9 t3
    beq rel:EK9 t3 t2
    li 10 t3
    beq rel:EKA t3 t2
"), asm(8, "
    EK0:
    beqz EK1 s9
"), asm(8, "
    EK0:
    beqz EK1 s9
    mv s4 a0
    la opt_lineg a2
    call cstreq
    beqz EKB a0
    mv s9 a0
    la opt_v a2
    call cstreq
    beqz EKB a0
    mv s6 a0
    call optfa
    beqz EKB a0
    la optck_v t0
    sd 8 s4 t0
    sd 16 s5 t0
    sd 24 s6 t0
    sd 32 s7 t0
    sd 40 s8 t0
    sd 48 s9 t0
    la opte_v t0
    li 10 t1
    sd 0 t1 t0
    li 1 t1
    la opt_held t0
    sd 0 t1 t0
    li 1 t0
    leave8
    EKB:
"), asm(8, "
    EKF:
    call optckf
    j EK2
"), asm(8, "
    EKA:
    bnez EKF s5
    mv s4 a0
    la opt_addfp a2
    call cstreq
    beqz EKF a0
    la opte_v t0
    sd 0 zero t0
    la optck_v t0
    ld 24 t0 a0
    call optfa
    mv a1 a2
    li 1 a1
    li 0 a3
    li 0 a4
    li 0 a5
    call opteem
    li 1 t0
    leave8
    EKF:
    call optckf
    j EK2
"));

# ---- optckf: state 10 emits its li as state 8 does
edit(\$t, 'optckf', asm(8, "
    li 8 t2
    bne rel:KF1 t2 t1
"), asm(8, "
    li 9 t2
    beq rel:KF1 t2 t1
"));
$t =~ s/^(          what stage E's states 8 and 9 hold) \(optck_v: an li into V, or V \+ d as cc_addxd d\)/$1 and 10 hold (optck_v: an li into V, or V + d as cc_addxd d)/m or die "optfa: optckf's comment\n";

# ---- the function
my $f = fn('optfa', "
    la targ_abi t0
    ld 0 t0 t0
    li 3 t2
    bne rel:FA4 t2 t0
    slli 32 a0 t2
    srai 32 t2 t2
    bne rel:FA0 t2 a0
    j FA1
    FA4:
    li 4 t2
    bne rel:FA2 t2 t0
    li -2048 t2
    blt rel:FA0 t2 a0
    li 2047 t2
    blt rel:FA0 a0 t2
    FA1:
    mv a0 a1
    @{[ $la->(0, 'a0') ]}
    ret
    FA2:
    li 2 t2
    bne rel:FA3 t2 t0
    sub a0 zero a1
    srai 12 a1 t2
    bnez FA0 t2
    @{[ $la->(0, 'a0') ]}
    ret
    FA3:
    li 1 t2
    bne rel:FA0 t2 t0
    sub a0 zero a1
    bltz FA0 a1
    li 255 t2
    blt rel:FA5 a1 t2
    @{[ $la->(0, 'a0') ]}
    ret
    FA5:
    li 1020 t2
    blt rel:FA0 a1 t2
    andi 3 a1 t2
    bnez FA0 t2
    srai 2 a1 a1
    @{[ $la->(7, 'a0') ]}
    ret
    FA0:
    li 0 a0
    ret
", 6);
$f =~ s/^(      optfa:\n)/$1        comment\n          a0 a local's offset: a0 the name of the target's cc_fpa (or cc_fpa4) where it fits, a1 its value; a0 0 where none fits (optfa.pl)\n/m;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
# ---- par_vars (what -j's threads share, some by atomics: arm's ldrexd and strexd want 8 bytes' alignment) after the
# tables made from the macros (opt_spnm ..., opt_fxs): their length is no longer a multiple of 8
once(\$t, "\n  par_vars:\n", "\n  align\n    8\n  par_vars:\n", 'par_vars');
$t =~ s/^(          states 8 and 9: .*\(optck\.pl\)\n)/$1          state 10: a cc_li_neg into V held where the offset fits cc_fpa, a cc_addfp after it cc_fpa (optfa.pl)\n/m or die "optfa: opte's comment\n";
save();

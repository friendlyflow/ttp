# optush.pl: -O, an unsigned 32-bit shift and its zero extension as one
# (lane S4), after optuz.pl; run with T=macros/<target>.ff.txt for each
# target, then on ttpc.ff (in src/compiler: it reads macros/<target>.ff.txt).
#
#   x << 25 of an unsigned int x in a register was cc_ldr_u32 r, cc_shli
#   25, cc_ext_u32: riscv64 slli, srli (the load), slli, slli, srli;
#   aarch64 mov w0, wr, lsl x0, x0, #25, mov w0, w0. x >> 7 was cc_ldr_u32
#   r, cc_shri 7 (optu.pl leaves the extension out): riscv64 slli, srli,
#   srli. Stage E (optbj.pl) now holds a cc_ldr_u32 r (or cc_ldrz_u32 r,
#   optuz.pl) on riscv64, aarch64 and x86_64 (state 11, optush_v +0: 1 for
#   cc_ldrz_u32, +8 r), a cc_shli k (k 1..31) after it (state 12, +16 k),
#   or a cc_shli k alone (state 13); then
#     a cc_ext_u32 after a cc_shli k is cc_rshliu r k (V = (r << k) mod
#     2^32: riscv64 slli a0, r, 32+k, srli a0, a0, 32; aarch64 lsl w0, wr,
#     #k; x86_64 movl, shll) or cc_shliu k (V = (V << k) mod 2^32: riscv64
#     slli 32+k, srli 32; aarch64 lsl w0, w0, #k; x86_64 shll $k, %eax);
#     a cc_shri k after cc_ldr_u32 r is cc_rushri r k (V = (r mod 2^32) >>
#     k: riscv64 slli a0, r, 32, srli a0, a0, 32+k; aarch64 lsr w0, wr,
#     #k), after cc_ldrz_u32 r cc_rzshri r k (riscv64 srli a0, r, k); not
#     on x86_64 (movl and shrq already).
#   On aarch64 and x86_64 a cc_add, cc_sub or cc_mul is held too (state
#   14, +24 its index): a cc_ext_u32 after it makes it its 32-bit twin,
#   cc_wadd, cc_wsub, cc_wmul (V = (L op V)
#   mod 2^32: aarch64 add w0, w9, w0; x86_64 addl %r10d, %eax), in place of
#   the 64-bit op and mov w0, w0 or movl %eax, %eax (sha256's sums).
#   Anything else, or a flush, emits what is held as it was (optushf); the
#   primitive then starts again as in state 0 (it may be held itself). They
#   read a register local and V and write V only: L, X and sp are as they
#   were (what check-Ol checks has passed before stage E).
#
# The decisions depend only on the primitives' names and arguments and the
# target, the same in both passes. Not inside compile time. Without -O every
# byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# ---- the macros
my %m = (
    riscv64 => {
        cc_shliu => "value\n    slli\n      addi\n        32\n        value\n        a0\n      a0\n      a0\n    srli\n      32\n      a0\n      a0\n",
        cc_rshliu => "r\n    value\n    slli\n      addi\n        32\n        value\n        a0\n      r\n      a0\n    srli\n      32\n      a0\n      a0\n",
        cc_rushri => "r\n    value\n    slli\n      32\n      r\n      a0\n    srli\n      addi\n        32\n        value\n        a0\n      a0\n      a0\n",
        cc_rzshri => "r\n    value\n    srli\n      value\n      r\n      a0\n",
    },
    aarch64 => {
        cc_shliu => "value\n    ubfmw\n      andi\n        31\n        sub\n          value\n          zero\n          a0\n        a0\n      xori\n        31\n        value\n        a0\n      w0\n      w0\n",
        cc_rshliu => "r\n    value\n    ubfmw\n      andi\n        31\n        sub\n          value\n          zero\n          a0\n        a0\n      xori\n        31\n        value\n        a0\n      r\n      w0\n",
        cc_rushri => "r\n    value\n    ubfmw\n      value\n      31\n      r\n      w0\n",
        cc_wadd => "addw\n      w0\n      w9\n      w0\n",
        cc_wsub => "subw\n      w0\n      w9\n      w0\n",
        cc_wmul => "maddw\n      w0\n      wzr\n      w9\n      w0\n",
    },
    x86_64 => {
        cc_shliu => "value\n    shll.i\n      value\n      eax\n",
        cc_rshliu => "r\n    value\n    movl\n      r\n      eax\n    shll.i\n      value\n      eax\n",
        cc_wadd => "addl\n      r10d\n      eax\n",
        cc_wsub => "negl\n      eax\n    addl\n      r10d\n      eax\n",
        cc_wmul => "imull\n      r10d\n      eax\n",
    },
);
my %say = (
    riscv64 => ['cc_shliu value (optush.pl): V = (V << value) mod 2^32, value 1..31: slli 32+value, srli 32, a cc_shli and its cc_ext_u32 in one.',
        'cc_rshliu r value (optush.pl): V = (r << value) mod 2^32 of register r: slli a0, r, 32+value, srli 32.',
        'cc_rushri r value (optush.pl): V = (r mod 2^32) >> value: slli a0, r, 32, srli 32+value.',
        'cc_rzshri r value (optush.pl): V = r >> value where r is zero-extended from 32 bits: srli a0, r, value.'],
    aarch64 => ['cc_shliu value (optush.pl): V = (V << value) mod 2^32, value 1..31: lsl w0, w0, #value, a cc_shli and its cc_ext_u32 in one.',
        'cc_rshliu r value (optush.pl): V = (r << value) mod 2^32 of register r: lsl w0, wr, #value.',
        'cc_rushri r value (optush.pl): V = (r mod 2^32) >> value: lsr w0, wr, #value.',
        'cc_wadd, cc_wsub, cc_wmul (optush.pl): cc_add, cc_sub, cc_mul and a cc_ext_u32 after it, V = (L op V) mod 2^32: add, sub, mul of the w registers.'],
    x86_64 => ['cc_shliu value (optush.pl): V = (V << value) mod 2^32, value 1..31: shll $value, %eax, a cc_shli and its cc_ext_u32 in one.',
        'cc_rshliu r value (optush.pl): V = (r << value) mod 2^32 of register r: movl, shll.',
        'cc_wadd, cc_wsub, cc_wmul (optush.pl): cc_add, cc_sub, cc_mul and a cc_ext_u32 after it, V = (L op V) mod 2^32: addl, negl and addl, imull.'],
);
if ($tf =~ m{(?:^|/)(x86_64|riscv64|aarch64|arm)\.ff\.txt$}) {
    my $k = $1;
    exit unless $m{$k};
    die "optush: $tf has cc_shliu already\n" if $t =~ /^  cc_shliu:$/m;
    my $mm = join '', map { "  $_:\n    $m{$k}{$_}" } sort keys %{ $m{$k} };
    my $line = join '', map { "    $_\n" } @{ $say{$k} };
    $t =~ s/^(opt:\n  comment\n(?:    .*\n)+)/$1$line/m or die "optush: no opt: group in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$mm/m or die "optush: no opt: group in $tf\n";
    save();
    exit;
}
for my $k (sort keys %m) {
    open my $h, '<', "macros/$k.ff.txt" or die "optush: macros/$k.ff.txt: $!\n";
    local $/; my $s = <$h>;
    $s =~ /^  cc_shliu:\n/m or die "optush: macros/$k.ff.txt has no cc_shliu (T=macros/<target>.ff.txt first)\n";
}

# (optreg.pl's or_names: appended at its end, at its offset)
sub names_add {
    my ($asc) = @_;
    $t =~ /^  or_names:\n((?:    ascii\n      .*\n)+)/m or die "optush: no or_names\n";
    my ($end, $body) = ($+[1], $1);
    my $off = 0;
    for my $l ($body =~ /^      (.*)$/mg) { (my $b = $l) =~ s/\\(?:\\|n|x[0-9a-fA-F]{2})/X/g; $off += length $b }
    substr($t, $end, 0) = $asc;
    $off;
}
my @nm = qw(cc_ldr_u32 cc_ldrz_u32 cc_shli cc_shri cc_ext_u32 cc_shliu cc_rshliu cc_rushri cc_rzshri);
my (%o, $p); $p = 0; for (@nm) { $o{$_} = $p; $p += length($_) + 1 }
my $base = names_add("    ascii\n      " . join('', map { "$_\\x00" } @nm) . "\n");
my $la = sub { my ($k, $r) = @_; "la or_names $r\nli32 " . ($base + $o{$k}) . " t3\nadd t3 $r $r" };
# (the ops and their 32-bit twins, each in 10 bytes: orin's stride; the ops' list ends in an empty one)
my @op = qw(cc_add cc_sub cc_mul);
my $slot = sub { join '', map { $_ . ('\\x00' x (10 - length $_)) } @_ };
my $opl = names_add("    ascii\n      " . $slot->(@op, '') . "\n");
my $twl = names_add("    ascii\n      " . $slot->(map { s/^cc_/cc_w/r } @op) . "\n");
my $lab = sub { my ($o, $r) = @_; "la or_names $r\nli32 $o t3\nadd t3 $r $r" };

# ---- the variable
once(\$t, "  optck_v:\n    reserve\n      64\n", "  optck_v:\n    reserve\n      64\n  optush_v:\n    reserve\n      32\n", 'optck_v');

{
    my ($fa, $ta) = find(\$t, 'opte');
    die "optush: opte has EZ labels\n" if substr($t, $fa, $ta - $fa) =~ /^ +E(KZ|Z)\w*:$/m;
    die "optush: optfa.pl first\n" unless substr($t, $fa, $ta - $fa) =~ /^ +EKA:$/m;
    ($fa, $ta) = find(\$t, 'optckf');
    die "optush: optckf has KZ labels\n" if substr($t, $fa, $ta - $fa) =~ /^ +KZ\w*:$/m;
}
# ---- opte: states 11 .. 13
edit(\$t, 'opte', asm(8, "
    li 10 t3
    beq rel:EKA t3 t2
"), asm(8, "
    li 10 t3
    beq rel:EKA t3 t2
    li 11 t3
    bge rel:EKZ t3 t2
"), asm(8, "
    EK0:
    beqz EK1 s9
"), asm(8, "
    EK0:
    la targ_abi t0
    ld 0 t0 t0
    li 2 t1
    blt rel:EKZ0 t1 t0
    li 1 t1
    bne rel:EZW t1 s5
    mv s4 a0
    @{[ $la->('cc_ldr_u32', 'a2') ]}
    call cstreq
    bnez EZH1 a0
    mv s4 a0
    @{[ $la->('cc_ldrz_u32', 'a2') ]}
    call cstreq
    bnez EZH2 a0
    mv s4 a0
    @{[ $la->('cc_shli', 'a2') ]}
    call cstreq
    beqz EZW a0
    li 1 t1
    blt rel:EKZ0 t1 s6
    li 31 t1
    blt rel:EKZ0 s6 t1
    la optush_v t0
    sd 16 s6 t0
    li 13 t1
    j EZH
    EZH1:
    li 0 t2
    j EZH0
    EZH2:
    li 1 t2
    EZH0:
    la optush_v t0
    sd 0 t2 t0
    sd 8 s6 t0
    li 11 t1
    j EZH
    EZW:
    la targ_abi t0
    ld 0 t0 t0
    li 4 t1
    beq rel:EKZ0 t1 t0
    mv s4 a0
    @{[ $lab->($opl, 'a1') ]}
    li 10 a2
    li 0 a3
    call orin
    bltz EKZ0 a0
    bnez EKZ0 s5
    la optush_v t0
    sd 24 a0 t0
    li 14 t1
    EZH:
    la opte_v t0
    sd 0 t1 t0
    li 1 t1
    la opt_held t0
    sd 0 t1 t0
    li 1 t0
    leave8
    EKZ0:
    beqz EK1 s9
"), asm(8, "
    EKF:
    call optckf
    j EK2
"), asm(8, "
    EKZ:
    li 14 t3
    beq rel:EZW5 t3 t2
    li 11 t3
    bne rel:EZ2 t3 t2
    li 1 t1
    bne rel:EZF t1 s5
    li 1 t1
    blt rel:EZF t1 s6
    li 31 t1
    blt rel:EZF s6 t1
    mv s4 a0
    @{[ $la->('cc_shli', 'a2') ]}
    call cstreq
    bnez EZ1L a0
    la targ_abi t0
    ld 0 t0 t0
    li 3 t1
    beq rel:EZF t1 t0
    mv s4 a0
    @{[ $la->('cc_shri', 'a2') ]}
    call cstreq
    beqz EZF a0
    la opte_v t0
    sd 0 zero t0
    la optush_v t0
    ld 0 t0 t1
    ld 8 t0 a2
    @{[ $la->('cc_rushri', 'a0') ]}
    beqz EZ1S t1
    @{[ $la->('cc_rzshri', 'a0') ]}
    EZ1S:
    li 2 a1
    mv s6 a3
    li 0 a4
    li 0 a5
    call opteem
    li 1 t0
    leave8
    EZ1L:
    la optush_v t0
    sd 16 s6 t0
    la opte_v t0
    li 12 t1
    sd 0 t1 t0
    li 1 t0
    leave8
    EZ2:
    bnez EZF s5
    mv s4 a0
    @{[ $la->('cc_ext_u32', 'a2') ]}
    call cstreq
    beqz EZF a0
    la opte_v t0
    ld 0 t0 t2
    sd 0 zero t0
    la optush_v t0
    ld 16 t0 t1
    li 13 t3
    beq rel:EZ3 t3 t2
    ld 8 t0 a2
    mv t1 a3
    @{[ $la->('cc_rshliu', 'a0') ]}
    li 2 a1
    j EZ4
    EZ3:
    mv t1 a2
    li 0 a3
    @{[ $la->('cc_shliu', 'a0') ]}
    li 1 a1
    EZ4:
    li 0 a4
    li 0 a5
    call opteem
    li 1 t0
    leave8
    EZW5:
    bnez EZF s5
    mv s4 a0
    @{[ $la->('cc_ext_u32', 'a2') ]}
    call cstreq
    beqz EZF a0
    la opte_v t0
    sd 0 zero t0
    la optush_v t0
    ld 24 t0 t1
    slli 3 t1 t2
    slli 1 t1 t4
    add t4 t2 t2
    @{[ $lab->($twl, 'a0') ]}
    add t2 a0 a0
    li 0 a1
    li 0 a2
    li 0 a3
    li 0 a4
    li 0 a5
    call opteem
    li 1 t0
    leave8
    EZF:
    call optckf
    j EK0
    EKF:
    call optckf
    j EK2
"));

# ---- optckf: states 11 .. 13 are optushf's
edit(\$t, 'optckf', asm(8, "
    li 8 t2
    blt rel:KF9 t2 t1
"), asm(8, "
    li 8 t2
    blt rel:KF9 t2 t1
    li 11 t2
    blt rel:KZ0 t2 t1
    j optushf
    KZ0:
"));
$t =~ s/^(          what stage E's states 8 and 9 hold and 10 hold) \(/$1, 11 to 14 by optushf (/m or die "optush: optckf's comment\n";

# ---- the function
my $f = fn('optushf', "
    la opte_v t0
    ld 0 t0 t1
    sd 0 zero t0
    addi -16 sp sp
    sd 0 ra sp
    sd 8 t1 sp
    li 14 t2
    beq rel:ZF4 t2 t1
    li 13 t2
    beq rel:ZF3 t2 t1
    la optush_v t0
    ld 0 t0 t2
    ld 8 t0 a2
    @{[ $la->('cc_ldr_u32', 'a0') ]}
    beqz ZF1 t2
    @{[ $la->('cc_ldrz_u32', 'a0') ]}
    ZF1:
    li 1 a1
    li 0 a3
    li 0 a4
    li 0 a5
    call opteem
    ld 8 sp t1
    li 12 t2
    bne rel:ZF9 t2 t1
    ZF3:
    la optush_v t0
    ld 16 t0 a2
    @{[ $la->('cc_shli', 'a0') ]}
    li 1 a1
    li 0 a3
    li 0 a4
    li 0 a5
    call opteem
    j ZF9
    ZF4:
    la optush_v t0
    ld 24 t0 t1
    slli 3 t1 t2
    slli 1 t1 t4
    add t4 t2 t2
    @{[ $lab->($opl, 'a0') ]}
    add t2 a0 a0
    li 0 a1
    li 0 a2
    li 0 a3
    li 0 a4
    li 0 a5
    call opteem
    ZF9:
    ld 0 sp ra
    addi 16 sp sp
    ret
", 6);
$f =~ s/^(      optushf:\n)/$1        comment\n          what stage E's states 11 to 14 hold, emitted as it was: cc_ldr_u32 r or cc_ldrz_u32 r, and or alone cc_shli k; or cc_add, cc_sub, cc_mul; none held after it (optush.pl)\n/m or die;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
$t =~ s/^(          state 10: .*\(optfa\.pl\)\n)/$1          states 11 to 13: a register's cc_ldr_u32 or cc_ldrz_u32 held, a cc_shli k after it, or a cc_shli k alone; a cc_shri after the first, a cc_ext_u32 after the others, make them one: cc_rushri, cc_rzshri, cc_rshliu, cc_shliu (optush.pl)\n          state 14: on aarch64 and x86_64 a cc_add, cc_sub or cc_mul held, a cc_ext_u32 after it makes its 32-bit twin cc_wadd, cc_wsub, cc_wmul (optush.pl)\n/m or die "optush: opte's comment\n";
save();

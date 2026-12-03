# optimm.pl: -O, immediate operands (lane S3), after optcmp.pl; run on
# ttpc.ff (in src/compiler: it reads macros/<target>.ff.txt), then with
# T=macros/<target>.ff.txt (each target, then make refresh).
#
#   x + 5 was stage A's cc_setreg cc_l (L = x), cc_li_pos 5 cc_v, cc_add: on
#   x86_64 mov, mov, add. With -O stage C (optc) holds cc_setreg cc_l, then
#   li's cc_li_pos or cc_li_neg k into V (k in -2048..2047), and makes them
#   with the operator after them one primitive of the constant:
#     cc_add, cc_sub: cc_addpi k or cc_subpi k (k 0..2047, the sign picks
#       which; x + -2048 and x - -2048 stay as they were);
#     cc_and, cc_or, cc_xor: cc_andpi k or cc_andni k (li_pos or li_neg),
#       and the same of or and xor;
#     cc_shl, cc_sar, cc_shr: cc_shli k ... (k 1..63, 1..31 on arm);
#     cc_mul: li k into L (cc_li_* k cc_l), then cc_mul;
#     a compare: held (optc_s 16 + 10 * neg + cond); a condition's cc_jz or
#       cc_jnz (optcmp.pl) after it is cc_j<cond>pi k target (cc_j<cond>ni
#       of li_neg): to target if V <cond> k (x86_64 cmp $k; jl), cc_not
#       after it inverts it, cc_bool leaves it; anything else gets them as
#       they were.
#   L is not set by them (it was x): what follows sets L before it reads it
#   (stage A's pop, cc_setreg cc_l, li into L), as after any operator.
#   Each target's macros: x86_64 one instruction of imm32 (cmp, add, sub,
#   and, or, xor, shl, sar, shr); riscv64 addi, andi, ori, xori, slli,
#   srai, srli, a compare li into t0 and the branch; aarch64 add, sub,
#   cmp, cmn of uimm12, ubfm and sbfm, and, orr, eor of the constant in
#   x9; arm movw (movt) into r12 and the operation, lsl, asr, lsr of an
#   amount.
#
# The decisions depend only on the primitives' names, li's values (known
# in both passes: li picks cc_li_pos or cc_li_neg by them) and the target
# (targ_abi, for the shifts): pass 1 and pass 2 make the same. Not inside
# compile time. Without -O every byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my @cond = qw(eq ne lt ltu gt gtu le leu ge geu);

# ---- the macros of each target
if ($tf =~ m{(?:^|/)(riscv64|x86_64|aarch64|arm)\.ff\.txt$}) {
    my $k = $1;
    my %x86 = (eq => 'je', ne => 'jne', lt => 'jl', ltu => 'jb', gt => 'jg', gtu => 'ja', le => 'jle', leu => 'jbe', ge => 'jge', geu => 'jae');
    # riscv64: V <cond> t0 false: the branch over the jal (rs2 rs1: rs1 <op> rs2)
    my %rv = (eq => 'bne t0 a0', ne => 'beq t0 a0', lt => 'bge t0 a0', ltu => 'bgeu t0 a0', gt => 'bge a0 t0',
        gtu => 'bgeu a0 t0', le => 'blt a0 t0', leu => 'bltu a0 t0', ge => 'blt t0 a0', geu => 'bltu t0 a0');
    my %a64 = (eq => 'ne', ne => 'eq', lt => 'ge', ltu => 'hs', gt => 'le', gtu => 'ls', le => 'gt', leu => 'hi', ge => 'lt', geu => 'lo');
    my %arm = (eq => 'beq', ne => 'bne', lt => 'blt', ltu => 'blo', gt => 'bgt', gtu => 'bhi', le => 'ble', leu => 'bls', ge => 'bge', geu => 'bhs');
    # the constant into L (aarch64 x9, arm r12; riscv64 t0) by its sign
    my %lip = (riscv64 => 'addi value zero t0', aarch64 => 'movz 0 value x9', arm => 'movw lo16:value r12');
    my %lin = (riscv64 => 'addi value zero t0', aarch64 => 'movn 0 NOTV x9', arm => "movw lo16:value r12\nmovt hi16:value r12");
    my %m;
    if ($k eq 'x86_64') {
        %m = (addpi => 'addq.i value rax', subpi => 'subq.i value rax',
            (map { ("${_}pi" => "${_}q.i value rax", "${_}ni" => "${_}q.i value rax") } qw(and or xor)),
            shli => 'shlq.i value rax', sari => 'sarq.i value rax', shri => 'shrq.i value rax');
    } elsif ($k eq 'riscv64') {
        %m = (addpi => 'addi value a0 a0', subpi => 'addi NEGV a0 a0',
            (map { ("${_}pi" => "${_}i value a0 a0", "${_}ni" => "${_}i value a0 a0") } qw(and or xor)),
            shli => 'slli value a0 a0', sari => 'srai value a0 a0', shri => 'srli value a0 a0');
    } elsif ($k eq 'aarch64') {
        my %op = (and => 'and', or => 'orr', xor => 'eor');
        %m = (addpi => 'addi value x0 x0', subpi => 'subi value x0 x0',
            (map { ("${_}pi" => "$lip{aarch64}\n$op{$_} x0 x9 x0", "${_}ni" => "$lin{aarch64}\n$op{$_} x0 x9 x0") } qw(and or xor)),
            shli => 'ubfm IMMR XORV x0 x0', sari => 'sbfm value 63 x0 x0', shri => 'ubfm value 63 x0 x0');
    } else {
        my %op = (and => 'and', or => 'orr', xor => 'eor');
        %m = (addpi => "$lip{arm}\nadd r12 r0 r0", subpi => "$lip{arm}\nsub r12 r0 r0",
            (map { ("${_}pi" => "$lip{arm}\n$op{$_} r12 r0 r0", "${_}ni" => "$lin{arm}\n$op{$_} r12 r0 r0") } qw(and or xor)),
            shli => 'lsli value r0 r0', sari => 'asri value r0 r0', shri => 'lsri value r0 r0');
    }
    for my $c (@cond) {
        for my $s ('p', 'n') {
            my $li = $s eq 'p' ? $lip{$k} : $lin{$k};
            $m{"j${c}${s}i"} = "TARGET\n" . ($k eq 'x86_64' ? "cmpq.i value rax\n$x86{$c} target"
                : $k eq 'riscv64' ? do { my ($op, @r) = split ' ', $rv{$c}; "$li\n$op 8 @r\njal rel:target zero" }
                : $k eq 'aarch64' ? ($s eq 'p' ? "subsi value x0 xzr" : "addsi NEGV x0 xzr") . "\nb.$a64{$c} 8\nb rel:target"
                : "$li\ncmp r12 r0\n$arm{$c} arel:target");
        }
    }
    my @order = (qw(addpi subpi andpi andni orpi orni xorpi xorni shli sari shri), map { ("j${_}pi", "j${_}ni") } @cond);
    my $out = '';
    for my $n (@order) {
        my $body = $m{$n};
        my $p = $body =~ s/^TARGET\n// ? "value\ntarget\n" : "value\n";
        my $f = fn("cc_$n", $p . $body);
        # the operands that are expressions
        $f =~ s/^(\s+)arel:target$/$1arel\n$1  target/m;
        $f =~ s/^(\s+)lo16:value$/$1lo16\n$1  value/mg;
        $f =~ s/^(\s+)hi16:value$/$1hi16\n$1  value/mg;
        $f =~ s/^(\s+)NEGV$/$1sub\n$1  value\n$1  zero\n$1  a0/mg;
        $f =~ s/^(\s+)NOTV$/$1xori\n$1  -1\n$1  value\n$1  a0/mg;
        $f =~ s/^(\s+)XORV$/$1xori\n$1  63\n$1  value\n$1  a0/mg;
        $f =~ s/^(\s+)IMMR$/$1andi\n$1  63\n$1  sub\n$1    value\n$1    zero\n$1    a0\n$1  a0/mg;
        $out .= $f;
    }
    my $line = "    cc_addpi k, cc_subpi k (k 0..2047), cc_andpi k cc_andni k cc_orpi ... (k of li_pos, li_neg), cc_shli k cc_sari k cc_shri k, cc_jltpi k target cc_jltni ... (optimm.pl): V op k, to target if V <cond> k; L is not set.\n";
    $t =~ s/^(opt:\n  comment\n(?:    .*\n)+)/$1$line/m or die "optimm: no opt: group in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$out/m or die "optimm: no opt: group in $tf\n";
    save();
    exit;
}

# ---- the variable and the names
once(\$t, "  optc_s:\n    reserve\n      8\n", "  optc_s:\n    reserve\n      8\n  optc_k:\n    reserve\n      8\n", 'optc_s');
my $s8 = sub { join '', map { $_ . ('\x00' x ($_[0] - length)) } @_[1 .. $#_] };
# (one label, optc_itab, its tables at offsets: layer 2 is full)
my @itab = ([optc_iop => $s8->(8, map { "cc_$_" } qw(add sub and or xor mul shl sar shr))],
    [optc_ilg => $s8->(16, map { ("cc_${_}pi", "cc_${_}ni") } qw(and or xor))],
    [optc_ish => $s8->(8, map { "cc_${_}i" } qw(shl sar shr))],
    [optc_addpi => $s8->(16, 'cc_addpi')], [optc_subpi => $s8->(16, 'cc_subpi')],
    [optc_bip => $s8->(16, map { "cc_j${_}pi" } @cond)], [optc_bin => $s8->(16, map { "cc_j${_}ni" } @cond)]);
my (%ioff, $o);
$o = 0;
for (@itab) { $ioff{$_->[0]} = $o; (my $b = $_->[1]) =~ s/\\x00/\0/g; $o += length $b }
once(\$t, "  optc_nm:\n", "  optc_itab:\n" . join('', map { "    ascii\n      $_->[1]\n" } @itab) . "  optc_nm:\n", 'optc_nm');
my $ila = sub { my $c = shift; $c =~ s/^(\s*)la (optc_(?:iop|ilg|ish|addpi|subpi|bip|bin)) (\S+)$/$1la optc_itab $3\n$1addi $ioff{$2} $3 $3/mg; $c };

# ---- optsync's list again, with the new macros
{
    my (%all, %kill, %body);
    for my $k (qw(riscv64 x86_64 aarch64 arm)) {
        open my $h, '<', "macros/$k.ff.txt" or die "optimm: macros/$k.ff.txt: $!\n";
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
    die "optimm: cc_addpi not in the macros (T=macros/<target>.ff.txt first)\n" unless grep { $_ eq 'cc_addpi' } @keep;
    sub h { my $h = 0; $h = ($h * 31 + ord) & 0xffffffff for split //, $_[0]; $h & 511 }
    my (@slot, $blob, $off) = ((0) x 512);
    $blob = "\\x00"; $off = 1;
    for my $n (@keep) {
        my $i = h($n);
        $i = ($i + 1) & 511 while $slot[$i];
        $slot[$i] = $off;
        $blob .= "$n\\x00"; $off += length($n) + 1;
    }
    die "optimm: the names are past 32 KiB\n" if $off > 32767;
    my $tab = '';
    for my $d (0 .. 127) {
        my $v = join "", map { sprintf "%04x", $slot[4 * $d + 3 - $_] } 0 .. 3;
        $tab .= "    dword\n      0x$v\n";
    }
    my @nm;
    while (length $blob > 200) { $blob =~ s/^(.{180,200}?\\x00)//s or $blob =~ s/^(.{200})//s; push @nm, $1 }
    push @nm, $blob if length $blob;
    my $nm = join '', map { "    ascii\n      $_\n" } @nm;
    $t =~ s/^  opt_spnm:\n.*?^  opt_spht:\n(?:    dword\n      0x[0-9a-f]+\n){128}/  opt_spnm:\n$nm  align\n    8\n  opt_spht:\n$tab/ms or die "optimm: optsync's table\n";
}

# ---- optc: the states 13 (cc_setreg cc_l), 14 15 (and li_pos, li_neg k), 16..35 (a compare of k)
edit(\$t, 'optc', "        la\n          optc_s\n          t0\n        ld\n          0\n          t0\n          s10\n", "        la\n          optc_s\n          t0\n        ld\n          0\n          t0\n          s10\n" . asm(8, $ila->("
    OTOP:
    li 13 t0
    bge rel:OI0 t0 s10
    li 1 t0
    bne rel:OI9 t0 s5
    beqz OI9 s9
    mv s4 a0
    la opt_setreg a2
    call cstreq
    beqz OI9 a0
    mv s9 a0
    la opt_l a2
    call cstreq
    beqz OI9 a0
    call optcf
    li 13 s10
    j OCH
    OI0:
    li 13 t0
    bne rel:OI1 t0 s10
    li 2 t0
    bne rel:OIF t0 s5
    beqz OIF s9
    mv s9 a0
    la opt_v a2
    call cstreq
    beqz OIF a0
    mv s4 a0
    la opt_lipos a2
    call cstreq
    li 14 s11
    bnez OI2 a0
    mv s4 a0
    la opt_lineg a2
    call cstreq
    li 15 s11
    beqz OIF a0
    OI2:
    la optc_k t0
    sd 0 s6 t0
    mv s11 s10
    j OCH
    OI1:
    li 16 t0
    bge rel:OIC t0 s10
    bnez OIF s5
    li 0 s11
    OI3:
    li 9 t0
    bge rel:OI4 t0 s11
    slli 3 s11 t1
    la optc_iop a2
    add t1 a2 a2
    mv s4 a0
    call cstreq
    bnez OIO a0
    addi 1 s11 s11
    j OI3
    OI4:
    li 0 s11
    OI5:
    li 10 t0
    bge rel:OIF t0 s11
    slli 3 s11 t1
    la optc_cmp a2
    add t1 a2 a2
    mv s4 a0
    call cstreq
    bnez OI6 a0
    addi 1 s11 s11
    j OI5
    OI6:
    addi -14 s10 t1
    li 10 t2
    mul t2 t1 t1
    add t1 s11 t1
    addi 16 t1 s10
    j OCH
    OIO:
    la optc_k t0
    ld 0 t0 s6
    addi -14 s10 t3
    li 2 t0
    blt rel:OIA t0 s11
    li 5 t0
    blt rel:OIL t0 s11
    beq rel:OIM t0 s11
    bnez OIF t3
    beqz OIF s6
    li 63 t1
    la targ_abi t0
    ld 0 t0 t0
    li 1 t2
    bne rel:OI7 t2 t0
    li 31 t1
    OI7:
    blt rel:OIF s6 t1
    addi -6 s11 t1
    slli 3 t1 t1
    la optc_ish s4
    add t1 s4 s4
    j OIE
    OIA:
    beqz OIA1 t3
    li -2048 t0
    beq rel:OIF t0 s6
    sub s6 zero s6
    li 1 t0
    sub s11 t0 s11
    OIA1:
    la optc_addpi s4
    beqz OIE s11
    la optc_subpi s4
    j OIE
    OIL:
    addi -2 s11 t1
    slli 1 t1 t1
    add t3 t1 t1
    slli 4 t1 t1
    la optc_ilg s4
    add t1 s4 s4
    OIE:
    li 1 s5
    li 0 s9
    j OCE0
    OIM:
    la optc_in t0
    li 1 t1
    sd 0 t1 t0
    la opt_lipos a0
    beqz OIM1 t3
    la opt_lineg a0
    OIM1:
    li 2 a1
    mv s6 a2
    li 0 a3
    li 0 a4
    la opt_l a5
    call prim0
    la optc_in t0
    sd 0 zero t0
    j OCE0
    OIC:
    la optc_jzd t0
    addi 1 t0 t0
    beq rel:OIZ t0 s4
    la optc_jnzd t0
    addi 1 t0 t0
    beq rel:OIN t0 s4
    bnez OIF s5
    mv s4 a0
    la optc_nm a2
    call cstreq
    bnez OINOT a0
    mv s4 a0
    la optc_bl a2
    call cstreq
    bnez OCH a0
    j OIF
    OINOT:
    addi -16 s10 t1
    li 10 t2
    remu t2 t1 t4
    sub t4 t1 t1
    la optc_inv t0
    add t4 t0 t0
    lbu 0 t0 t4
    add t4 t1 t1
    addi 16 t1 s10
    j OCH
    OIZ:
    addi -16 s10 t1
    li 10 t2
    remu t2 t1 t4
    divu t2 t1 t3
    la optc_inv t0
    add t4 t0 t0
    lbu 0 t0 t4
    j OIB
    OIN:
    addi -16 s10 t1
    li 10 t2
    remu t2 t1 t4
    divu t2 t1 t3
    OIB:
    slli 4 t4 t4
    la optc_bip s4
    beqz OIB1 t3
    la optc_bin s4
    OIB1:
    add t4 s4 s4
    mv s6 s7
    la optc_k t0
    ld 0 t0 s6
    li 2 s5
    li 0 s9
    j OCE0
    OIF:
    call optcf
    li 0 s10
    j OTOP
    OI9:
")));
$t =~ s/^(      optc:\n        comment\n)/$1          13 cc_setreg cc_l held, 14 15 and li_pos, li_neg k (optc_k) into V, 16..35 a compare of V and k: one primitive of the constant (optimm.pl)\n/m or die;

# ---- optcf: the states of a constant
edit(\$t, 'optcf', "        OF1:\n          sd\n            0\n            zero\n            t0\n", "        OF1:\n          sd\n            0\n            zero\n            t0\n" . asm(10, "
    li 13 t2
    bge rel:OFI t2 t1
"), "          ret\n", "          ret\n" . asm(8, "
    OFI:
    enter2
    mv t1 s4
    la optc_in t0
    li 1 t1
    sd 0 t1 t0
    la opt_setreg a0
    li 1 a1
    la opt_l a5
    call prim0
    li 14 t0
    blt rel:OFI9 t0 s4
    la opt_lipos s5
    li 15 t0
    beq rel:OFI1 t0 s4
    li 26 t0
    blt rel:OFI2 t0 s4
    OFI1:
    la opt_lineg s5
    OFI2:
    mv s5 a0
    li 2 a1
    la optc_k t0
    ld 0 t0 a2
    li 0 a3
    la opt_v a5
    call prim0
    li 16 t0
    blt rel:OFI9 t0 s4
    addi -16 s4 t1
    li 10 t2
    remu t2 t1 t1
    slli 3 t1 t1
    la optc_cmp a0
    add t1 a0 a0
    li 0 a1
    li 0 a5
    call prim0
    OFI9:
    la optc_in t0
    sd 0 zero t0
    leave2
"));
save();

# optrf.pl: -O, a local in a register used in place (lane S4, item 6),
# after optidxn.pl; run with T=macros/<target>.ff.txt for each target
# (then make refresh), then on ttpc.ff (in src/compiler: it reads
# macros/<target>.ff.txt).
#
#   A local in a register (optreg.pl's) was moved into V, then used there:
#   *p a move and the load, p + 1 a move and the add, p < e two moves and
#   the compare. Stage D (optd.pl) now holds, on x86_64, riscv64 and
#   aarch64, while it holds no push, what stage C emits of locals in
#   registers (optr_h): a cc_ldr_i64 r or cc_ldr_u64 r (1; its name in
#   optr_n, r in optr_r), a cc_ldrl_i64 r1 or cc_ldrl_u64 r1 (2; optr_ln,
#   optr_l), or the two, the cc_ldrl first (3). After them
#     a cc_load_X is cc_ldrm_X r: V = the load at r (x86_64 movzbq (rbx),
#       rax; riscv64 lbu a0, 0(s1); aarch64 ldrb w0, [x19]);
#     a cc_addpi k (optimm.pl's) is cc_raddpi r k, a cc_addxd d (optidx.pl's)
#       cc_raddxd r d: V = r + k (x86_64 lea k(rbx), rax; riscv64 addi a0,
#       s1, k; aarch64 add x0, x19, #k);
#     a cc_j<cond> is cc_j<cond>r r target (L <cond> r: x86_64 cmp rbx,
#       r10) or, after the two, cc_j<cond>rr r1 target r2 (r1 <cond> r2);
#       their macros are cc_j<cond>'s, V and L replaced;
#     anything else gets what is held as it was first, and goes on through
#     stage D; a flush (optdf) emits it.
#   L, V and X are as they were before the fused primitive, not as cc_ldr
#   and cc_ldrl left them: the load, the add set V; after a branch V and L
#   are not used (check-Ol's optlcheck.pl takes cc_raddpi as the cc_addpi
#   it was, and L as unknown after cc_j<cond>rr and at its target).
#   optldl.pl's stage C states 70 and 71 (x < y of two locals in registers:
#   L = r, cc_ldrl_X) run on riscv64 and aarch64 too, with their cc_ldrl_X.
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
    my (%ldm, %ldl, $add, $line);
    if ($k eq 'x86_64') {
        %ldm = (i8 => 'movsbq.m 0 r rax', i16 => 'movswq.m 0 r rax', i32 => 'movslq.m 0 r rax', i64 => 'movq.m 0 r rax',
            u8 => 'movzbq.m 0 r rax', u16 => 'movzwq.m 0 r rax', u32 => 'movl.m 0 r eax', u64 => 'movq.m 0 r rax');
        $add = 'leaq.m value r rax';
    } elsif ($k eq 'riscv64') {
        %ldm = map { $_->[0] => "$_->[1] 0 r a0" } [i8 => 'lb'], [i16 => 'lh'], [i32 => 'lw'], [i64 => 'ld'], [u8 => 'lbu'], [u16 => 'lhu'], [u32 => 'lwu'], [u64 => 'ld'];
        %ldl = (i8 => "slli 56 r t0\nsrai 56 t0 t0", i16 => "slli 48 r t0\nsrai 48 t0 t0", i32 => 'addiw 0 r t0', i64 => 'addi 0 r t0',
            u8 => 'andi 255 r t0', u16 => "slli 48 r t0\nsrli 48 t0 t0", u32 => "slli 32 r t0\nsrli 32 t0 t0", u64 => 'addi 0 r t0');
        $add = 'addi value r a0';
    } else {
        %ldm = map { $_->[0] => "$_->[1] 0 r x0" } [i8 => 'ldrsb'], [i16 => 'ldrsh'], [i32 => 'ldrsw'], [i64 => 'ldr'], [u8 => 'ldrb'], [u16 => 'ldrh'], [u32 => 'ldrw'], [u64 => 'ldr'];
        %ldl = (i8 => 'sxtb r x9', i16 => 'sxth r x9', i32 => 'sxtw r x9', i64 => 'orr r xzr x9',
            u8 => 'uxtb r w9', u16 => 'uxth r w9', u32 => 'movw r w9', u64 => 'orr r xzr x9');
        $add = 'addi value r x0';
    }
    my $m = '';
    # (cc_j<cond>r r target, cc_j<cond>rr r1 target r2: cc_j<cond> with V the register r (r2), L r1)
    my ($V, $L) = @{ { x86_64 => [qw(rax r10)], riscv64 => [qw(a0 t0)], aarch64 => [qw(x0 x9)] }->{$k} };
    for my $c (qw(eq ne lt ltu gt gtu le leu ge geu)) {
        $t =~ /^  cc_j$c:\n    target\n((?:    .*\n|      .*\n)+?)(?=  \S)/m or die "optrf: $k cc_j$c\n";
        my $b = $1;
        my $nv = () = $b =~ /^ +\Q$V\E$/mg; my $nl = () = $b =~ /^ +\Q$L\E$/mg;
        die "optrf: $k cc_j$c: V $nv times, L $nl times\n" unless $nv == 1 && $nl == 1;
        (my $b1 = $b) =~ s/^( +)\Q$V\E$/$1r/m;
        (my $b2 = $b1) =~ s/^( +)r$/$1r2/m;
        $b2 =~ s/^( +)\Q$L\E$/$1r1/m;
        $m .= "  cc_j${c}r:\n    r\n    target\n$b1" . "  cc_j${c}rr:\n    r1\n    target\n    r2\n$b2";
    }
    $m .= fn("cc_ldrl_$_", "r\n$ldl{$_}") for grep { %ldl } @tx;
    $m .= fn("cc_ldrm_$_", "r\n$ldm{$_}") for @tx;
    $m .= fn('cc_raddpi', "r\nvalue\n$add");
    (my $addd = $add) =~ s/value/d/;
    $m .= fn('cc_raddxd', "r\nd\n$addd");
    $line = "    cc_ldrm_X r, cc_raddpi r value, cc_raddxd r d (optrf.pl): V = the load at register r (as cc_load_X), V = r + value (of cc_addpi), r + d (of cc_addxd).\n"
        . "    cc_j<cond>r r target, cc_j<cond>rr r1 target r2 (optrf.pl): to target if L <cond> r, if r1 <cond> r2 (as cc_j<cond>; L, V not set)"
        . (%ldl ? "; cc_ldrl_X r: L = register r as cc_ldr_X reads it" : '') . ".\n";
    $t =~ s/^(opt:\n  comment\n(?:    .*\n)+)/$1$line/m or die "optrf: no opt: group in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$m/m or die "optrf: no opt: group in $tf\n";
    save();
    exit;
}
for my $k (qw(x86_64 riscv64 aarch64)) {
    open my $h, '<', "macros/$k.ff.txt" or die "optrf: macros/$k.ff.txt: $!\n";
    local $/; my $s = <$h>;
    $s =~ /^  cc_raddpi:\n/m or die "optrf: macros/$k.ff.txt has no cc_raddpi (T=macros/<target>.ff.txt first)\n";
    $s =~ /^  cc_ldrl_u64:\n/m or die "optrf: macros/$k.ff.txt has no cc_ldrl_u64\n";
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
$ro{ldrm} = xtab_add("    ascii\n      " . $s12->(map { "cc_ldrm_$_" } @tx) . "\n");
$ro{raddpi} = xtab_add("    ascii\n      cc_raddpi\\x00\n");
$ro{addpi} = xtab_add("    ascii\n      cc_addpi\\x00\n");
$ro{addxd} = xtab_add("    ascii\n      cc_addxd\\x00\n");
$ro{raddxd} = xtab_add("    ascii\n      cc_raddxd\\x00\n");
my @cj = qw(eq ne lt ltu gt gtu le leu ge geu);
$ro{ldr} = xtab_add("    ascii\n      " . $s12->(qw(cc_ldr_i64 cc_ldr_u64)) . "\n");
$ro{ldrl} = xtab_add("    ascii\n      " . $s12->(qw(cc_ldrl_i64 cc_ldrl_u64)) . "\n");
$ro{j} = xtab_add("    ascii\n      " . $s12->(map { "cc_j$_" } @cj) . "\n");
$ro{jr} = xtab_add("    ascii\n      " . $s12->(map { "cc_j${_}r" } @cj) . "\n");
$ro{jrr} = xtab_add("    ascii\n      " . $s12->(map { "cc_j${_}rr" } @cj) . "\n");
my $rla = sub { my $c = shift; $c =~ s{^(\s*)la optr:(\w+) (\S+)$}{$xadds->($1, $ro{$2} // die("optrf: $2\n"), $3)}mge; $c };

# ---- the variables
once(\$t, "  optc_s:\n    reserve\n      8\n", "  optc_s:\n    reserve\n      8\n" . join('', map { "  $_:\n    reserve\n      8\n" } qw(optr_h optr_n optr_r optr_ln optr_l)), 'optc_s');

# ---- optsync's list again, with the new macros (as optidx.pl makes it)
{
    my (%all, %kill, %body);
    for my $k (qw(riscv64 x86_64 aarch64 arm)) {
        open my $h, '<', "macros/$k.ff.txt" or die "optrf: macros/$k.ff.txt: $!\n";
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
    die "optrf: cc_raddpi, cc_raddxd not kept by optsync\n" unless 2 == grep { $_ eq 'cc_raddpi' || $_ eq 'cc_raddxd' } @keep;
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
    die "optrf: the names are past 32 KiB\n" if $off > 32767;
    my $tab = '';
    for my $d (0 .. 127) {
        my $v = join "", map { sprintf "%04x", $slot[4 * $d + 3 - $_] } 0 .. 3;
        $tab .= "    dword\n      0x$v\n";
    }
    my @nm;
    while (length $blob > 200) { $blob =~ s/^(.{180,200}?\\x00)//s or $blob =~ s/^(.{200})//s; push @nm, $1 }
    push @nm, $blob if length $blob;
    my $nm = join '', map { "    ascii\n      $_\n" } @nm;
    $t =~ s/^  opt_spnm:\n.*?^  opt_spht:\n(?:    dword\n      0x[0-9a-f]+\n){128}/  opt_spnm:\n$nm  align\n    8\n  opt_spht:\n$tab/ms or die "optrf: optsync's table\n";
}

# ---- optc: states 70, 71 on riscv64 and aarch64 too
edit(\$t, 'optc', asm(10, "
    bnez OXT s10
    la targ_abi t0
    ld 0 t0 t0
    li 3 t1
    bne rel:OXT t1 t0
"), asm(10, "
    bnez OXT s10
    la targ_abi t0
    ld 0 t0 t0
    addi -2 t0 t0
    li 2 t1
    bltu rel:OXT t0 t1
"));
$t =~ s/^(      optc:\n        comment\n)/$1          70 and 71 on riscv64 and aarch64 too (optrf.pl)\n/m or die;

# ---- optd: a local's cc_ldr held first (optrh)
edit(\$t, 'optd', asm(8, "
    la optd_s t0
    ld 0 t0 t0
    bnez DH t0
    DT:
"), asm(8, "
    call optrh
    bnez DQ a0
    la optd_s t0
    ld 0 t0 t0
    bnez DH t0
    j DT
    DQ:
    leave8
    DT:
"));
$t =~ s/^(      optd:\n        comment\n(?:          .*\n)*)/$1          optr_h what it holds of locals in registers (optrh): a load, cc_addpi, cc_addxd, cc_j<cond> after them fused (optrf.pl)\n/m or die "optrf: optd's comment\n";

# ---- optdf: the cc_ldr held emitted
edit(\$t, 'optdf', asm(8, "
    la optd_s t0
    ld 0 t0 t1
    bnez DFA t1
    ret
"), asm(8, "
    addi -16 sp sp
    sd 0 ra sp
    call optrf0
    ld 0 sp ra
    addi 16 sp sp
    la optd_s t0
    ld 0 t0 t1
    bnez DFA t1
    ret
"));

# ---- each pass and generic's compile: none held
my $n = ($t =~ s/^( +)(la\n\1  opt_spfu\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n)/$1 . $2 . "$1la\n$1  optr_h\n$1  t0\n$1sd\n$1  0\n$1  zero\n$1  t0\n"/mge);
$n == 2 or die "optrf: the resets: $n\n";

# ---- the functions
my $f = '';
$f .= fn('optrh', $rla->("
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    mv a4 s8
    mv a5 s9
    la targ_abi t0
    ld 0 t0 t0
    addi -2 t0 t0
    li 2 t1
    bltu rel:RH0 t0 t1
    la optr_h t0
    ld 0 t0 s10
    li 1 t0
    bne rel:RHE t0 s5
    mv s4 a0
    la optr:ldr a1
    li 12 a2
    li 2 a3
    call orin
    mv a0 s11
    bltz RHE s11
    li 1 t0
    bne rel:RHC t0 s10
    call optrf0
    li 0 s10
    j RHC0
    RHC:
    li 2 t0
    bne rel:RHC0 t0 s10
    la optr_r t0
    sd 0 s6 t0
    la optr_n t0
    sd 0 s4 t0
    li 3 t1
    la optr_h t0
    sd 0 t1 t0
    li 1 a0
    leave8
    RHC0:
    li 3 t0
    bne rel:RHC1 t0 s10
    call optrf0
    li 0 s10
    RHC1:
    la optd_s t0
    ld 0 t0 t1
    bnez RH0 t1
    la optr_n t0
    sd 0 s4 t0
    la optr_r t0
    sd 0 s6 t0
    li 1 t1
    la optr_h t0
    sd 0 t1 t0
    la opt_held t0
    sd 0 t1 t0
    li 1 a0
    leave8
    RHE:
    li 1 t0
    bne rel:RHL0 t0 s5
    mv s4 a0
    la optr:ldrl a1
    li 12 a2
    li 2 a3
    call orin
    bltz RHL0 a0
    call optrf0
    la optd_s t0
    ld 0 t0 t1
    bnez RH0 t1
    la optr_ln t0
    sd 0 s4 t0
    la optr_l t0
    sd 0 s6 t0
    li 2 t1
    la optr_h t0
    sd 0 t1 t0
    la opt_held t0
    sd 0 t1 t0
    li 1 a0
    leave8
    RHL0:
    beqz RH0 s10
    li 2 t0
    beq rel:RH4 t0 s10
    li 1 t0
    bne rel:RH3 t0 s5
    mv s4 a0
    la optr:j a1
    li 12 a2
    li 10 a3
    call orin
    bltz RH2 a0
    slli 2 a0 t1
    slli 3 a0 t2
    add t1 t2 s11
    li 3 t0
    beq rel:RHJ2 t0 s10
    la optr_h t0
    sd 0 zero t0
    la optr:jr a0
    add s11 a0 a0
    li 2 a1
    la optr_r t0
    ld 0 t0 a2
    mv s6 a3
    li 0 a5
    call optrem
    li 1 a0
    leave8
    RHJ2:
    la optr_h t0
    sd 0 zero t0
    la optr:jrr a0
    add s11 a0 a0
    li 3 a1
    la optr_l t0
    ld 0 t0 a2
    mv s6 a3
    la optr_r t0
    ld 0 t0 a4
    li 0 a5
    call optrej
    li 1 a0
    leave8
    RH2:
    mv s4 a0
    la optr:addpi a2
    call cstreq
    la optr:raddpi s11
    bnez RH5 a0
    mv s4 a0
    la optr:addxd a2
    call cstreq
    la optr:raddxd s11
    beqz RH4 a0
    RH5:
    call optrfl
    la optr_h t0
    sd 0 zero t0
    mv s11 a0
    li 2 a1
    la optr_r t0
    ld 0 t0 a2
    mv s6 a3
    li 0 a5
    call optrem
    li 1 a0
    leave8
    RH3:
    bnez RH4 s5
    mv s4 a0
    la opt_lds a1
    li 12 a2
    li 8 a3
    call orin
    bltz RH4 a0
    mv a0 s11
    call optrfl
    la optr_h t0
    sd 0 zero t0
    slli 2 s11 t1
    slli 3 s11 t2
    add t1 t2 t1
    la optr:ldrm a0
    add t1 a0 a0
    li 1 a1
    la optr_r t0
    ld 0 t0 a2
    li 0 a5
    call optrem
    li 1 a0
    leave8
    RH4:
    call optrf0
    RH0:
    li 0 a0
    leave8
"), 6);
$f .= fn('optrem', "
    addi -16 sp sp
    sd 0 ra sp
    call optdem
    ld 0 sp ra
    addi 16 sp sp
    ret
", 6);
$f .= fn('optrf0', "
    la optr_h t0
    ld 0 t0 t1
    bnez RF1 t1
    ret
    RF1:
    addi -16 sp sp
    sd 0 ra sp
    call optrfl
    la optr_h t0
    ld 0 t0 t1
    beqz RF9 t1
    sd 0 zero t0
    la optr_n t0
    ld 0 t0 a0
    li 1 a1
    la optr_r t0
    ld 0 t0 a2
    li 0 a5
    call optdem
    RF9:
    ld 0 sp ra
    addi 16 sp sp
    ret
", 6);
$f .= fn('optrfl', "
    la optr_h t0
    ld 0 t0 t1
    li 1 t2
    blt rel:RL1 t1 t2
    ret
    RL1:
    addi -16 sp sp
    sd 0 ra sp
    li 3 t2
    beq rel:RL2 t2 t1
    sd 0 zero t0
    j RL3
    RL2:
    li 1 t2
    sd 0 t2 t0
    RL3:
    la optr_ln t0
    ld 0 t0 a0
    li 1 a1
    la optr_l t0
    ld 0 t0 a2
    li 0 a5
    call optdem
    ld 0 sp ra
    addi 16 sp sp
    ret
", 6);
$f .= fn('optrej', "
    addi -16 sp sp
    sd 0 ra sp
    call optdem
    ld 0 sp ra
    addi 16 sp sp
    ret
", 6);
my %rc = (optrh => ['a0 1 where stage D took prim0\'s a0..a5 for locals in registers (optr_h 1 a cc_ldr_i64 or cc_ldr_u64 r held, 2 a cc_ldrl_i64 or cc_ldrl_u64 r1, 3 both): held,',
        'or with what is held one primitive, cc_ldrm_X r, cc_raddpi r k, cc_j<cond>r r target, cc_j<cond>rr r1 target r2; else a0 0, what is held emitted (optrf.pl)'],
    optrem => 'a0..a5 emitted past stage D (optdem), the fused primitive of a local in a register (optrf.pl)',
    optrej => 'a0..a5 emitted past stage D (optdem), a cc_j<cond>rr: L not r1 after it (optrf.pl)',
    optrf0 => 'what stage D holds of locals in registers (optr_h) emitted as it was (optrf.pl)',
    optrfl => 'the cc_ldrl stage D holds (optr_h 2 or 3) emitted as it was, optr_h 0 or 1 after it (optrf.pl)');
$f =~ s/^(      (\w+):\n)/$1 . ($rc{$2} ? "        comment\n" . join('', map { "          $_\n" } ref $rc{$2} ? @{ $rc{$2} } : $rc{$2}) : '')/mge;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

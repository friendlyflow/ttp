# optgl.pl: -O, a global's load in place (lane S4, item 2b), after
# optrf.pl and before optsh.pl; run with T=macros/<target>.ff.txt for each
# target (then make refresh), then on ttpc.ff (in src/compiler).
#
#   A global's value was its address (cc_global: x86_64 lea sym(rip), rax;
#   riscv64 auipc a0, hi; addi a0, a0, lo), then the load at it (mov
#   (rax), rax; ld a0, 0(a0)). Stage D (optd.pl) now holds a cc_global
#   target where it holds nothing else (optg_h 1, the target in optg_t:
#   optr_l + 8 and + 16, layer 1 being full); a load after it is one
#   primitive, cc_ldg_X target: x86_64 mov
#   sym(rip), rax (the 64-bit loads: movq.p), riscv64 auipc a0, hi; l<X>
#   a0, lo(a0) (each load: pcrel_lo is the auipc's, 4 bytes before it).
#   Anything else gets the cc_global as it was first and goes on through
#   stage D; a flush (optdf) emits it. aarch64's ldr takes a scaled lo12
#   (a global need not be aligned) and arm has no pc-relative load of a
#   symbol's value as one: they keep cc_global and the load.
#
# The decisions depend only on the primitives' names, the same in both
# passes. Not inside compile time. Without -O every byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my @tx = qw(i8 i16 i32 i64 u8 u16 u32 u64);

# ---- the macros
if ($tf =~ m{(?:^|/)(x86_64|riscv64|aarch64|arm)\.ff\.txt$}) {
    my $k = $1;
    exit unless $k eq 'x86_64' || $k eq 'riscv64';
    my %op = $k eq 'x86_64' ? (i64 => 'movq.p', u64 => 'movq.p')
        : (i8 => 'lb', i16 => 'lh', i32 => 'lw', i64 => 'ld', u8 => 'lbu', u16 => 'lhu', u32 => 'lwu', u64 => 'ld');
    my $m = '';
    for my $x (grep { $op{$_} } @tx) {
        $m .= $k eq 'x86_64' ? "  cc_ldg_$x:\n    target\n    movq.p\n      target\n      rax\n"
            : "  cc_ldg_$x:\n    target\n    auipc\n      pcrel_hi\n        target\n      a0\n    $op{$x}\n      pcrel_lo\n        target\n      a0\n      a0\n";
    }
    my $line = "    cc_ldg_X target (optgl.pl): V = the load at target, a global's (as cc_global target, cc_load_X)"
        . ($k eq 'x86_64' ? '; the 64-bit loads' : '') . ".\n";
    $t =~ s/^(opt:\n  comment\n(?:    .*\n)+)/$1$line/m or die "optgl: no opt: group in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$m/m or die "optgl: no opt: group in $tf\n";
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
my $xadds = sub { my ($i, $o, $r) = @_; my $c = "${i}la optx_tab $r\n"; while ($o > 2000) { $c .= "${i}addi 2000 $r $r\n"; $o -= 2000 } "$c${i}addi $o $r $r" };
my $s12 = sub { join '', map { $_ . ('\x00' x (12 - length)) } @_ };
my %ro;
$ro{global} = xtab_add("    ascii\n      cc_global\\x00\n");
$ro{load} = xtab_add("    ascii\n      " . $s12->(map { "cc_load_$_" } @tx) . "\n");
$ro{ldg} = xtab_add("    ascii\n      " . $s12->(map { "cc_ldg_$_" } @tx) . "\n");
my $gla = sub { my $c = shift; $c =~ s{^(\s*)la optg:(\w+) (\S+)$}{$xadds->($1, $ro{$2} // die("optgl: $2\n"), $3)}mge; $c };

# ---- the variables
# (layer 1 is full: optrf.pl's optr_l grows by 16, optg_h at optr_l + 8, optg_t at optr_l + 16)
once(\$t, "  optr_l:\n    reserve\n      8\n", "  optr_l:\n    reserve\n      24\n", 'optr_l');

# ---- optd: a cc_global held first (optgh)
edit(\$t, 'optd', asm(8, "
    call optrh
"), asm(8, "
    call optgh
    bnez DQ a0
    mv s4 a0
    mv s5 a1
    mv s6 a2
    mv s7 a3
    mv s8 a4
    mv s9 a5
    call optrh
"));
$t =~ s/^(      optd:\n        comment\n(?:          .*\n)*)/$1          optg_h a cc_global held (optgh): a load after it fused (optgl.pl)\n/m or die "optgl: optd's comment\n";

# ---- optdf: the cc_global held emitted
edit(\$t, 'optdf', asm(8, "
    call optrf0
"), asm(8, "
    call optgf0
    call optrf0
"));

# ---- each pass and generic's compile: none held
my $n = ($t =~ s/^( +)(la\n\1  opt_spfu\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n\1la\n\1  optr_h\n\1  t0\n\1sd\n\1  0\n\1  zero\n\1  t0\n)/$1 . $2 . "$1la\n$1  optr_l\n$1  t0\n$1sd\n$1  8\n$1  zero\n$1  t0\n"/mge);
$n == 2 or die "optgl: the resets: $n\n";

# ---- the functions
my $f = '';
$f .= fn('optgh', $gla->("
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    mv a4 s8
    mv a5 s9
    la targ_abi t0
    ld 0 t0 t0
    addi -3 t0 t0
    li 1 t1
    bltu rel:GH0 t0 t1
    la optr_l t0
    ld 8 t0 t0
    beqz GH5 t0
    mv s4 a0
    la optg:load a1
    li 12 a2
    li 8 a3
    call orin
    mv a0 s10
    bltz GH4 s10
    la targ_abi t0
    ld 0 t0 t0
    li 3 t1
    bne rel:GH2 t1 t0
    li 3 t1
    beq rel:GH2 t1 s10
    li 7 t1
    bne rel:GH4 t1 s10
    GH2:
    la optr_l t0
    sd 8 zero t0
    slli 2 s10 t1
    slli 3 s10 t2
    add t1 t2 s10
    la optg:ldg a0
    add s10 a0 a0
    li 1 a1
    la optr_l t0
    ld 16 t0 a2
    li 0 a5
    call optrem
    li 1 a0
    leave8
    GH4:
    call optgf0
    j GH0
    GH5:
    bnez GH0 s9
    li 1 t0
    bne rel:GH0 t0 s5
    la optd_s t0
    ld 0 t0 t0
    bnez GH0 t0
    la optr_h t0
    ld 0 t0 t0
    bnez GH0 t0
    mv s4 a0
    la optg:global a2
    call cstreq
    beqz GH0 a0
    la optr_l t0
    sd 16 s6 t0
    li 1 t1
    sd 8 t1 t0
    la opt_held t0
    sd 0 t1 t0
    li 1 a0
    leave8
    GH0:
    li 0 a0
    leave8
"), 6);
$f .= fn('optgf0', $gla->("
    la optr_l t0
    ld 8 t0 t1
    bnez GF1 t1
    ret
    GF1:
    addi -16 sp sp
    sd 0 ra sp
    sd 8 zero t0
    la optg:global a0
    li 1 a1
    la optr_l t0
    ld 16 t0 a2
    li 0 a5
    call optdem
    ld 0 sp ra
    addi 16 sp sp
    ret
"), 6);
my %rc = (optgh => ['a0 1 where stage D took prim0\'s a0..a5 for a global (optg_h 1 a cc_global held, its target in optg_t): held, or with it a load, cc_ldg_X target;',
        'else a0 0, what is held emitted (optd takes a0..a5 again from its s4..s9) (optgl.pl)'],
    optgf0 => 'the cc_global stage D holds (optg_h) emitted as it was, past stage D (optdem: no mark of check-Ol\'s, a cc_global has none) (optgl.pl)');
$f =~ s/^(      (\w+):\n)/$1 . ($rc{$2} ? "        comment\n" . join('', map { "          $_\n" } ref $rc{$2} ? @{ $rc{$2} } : $rc{$2}) : '')/mge;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

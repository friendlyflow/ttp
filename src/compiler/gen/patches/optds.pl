# optds.pl: -O, sp set once for a run of declarations (lane S4, deferred
# syncs), after optbs.pl; run on ttpc.ff (in src/compiler: it reads
# macros/<target>.ff.txt).
#
#   Each declaration moves sp (syncsp after it: cc_spfpi N, optspf.pl), so
#   a function's start set sp once for its saves and again for each of its
#   locals, most of them in registers (x86_64 lea -0x18(%rbp),%rsp; mov
#   $0,%rax; mov %rax,%rbx; lea -0x20(%rbp),%rsp: 5% of what roundtrip
#   runs). Stage E (optbj.pl) now holds a cc_spfpi (and arm's cc_spfpi4):
#   a primitive that neither touches the stack nor stores to memory (a
#   register local's, a constant's, a global's or a parameter's into V,
#   a load: optdsok, the names below) goes out before it; another
#   cc_spfpi takes its place (sp is set once, to the last); cc_leave drops
#   it (leave sets sp from fp first); anything else, and a flush, emits it
#   first. Stores below sp are none: what goes out first stores into
#   registers only, and a load reads what was stored while sp was below it.
#   optsync.pl knew sp from the cc_spfpi on, as the code now has it where
#   sp is next read (a push, a call, a jump, a label: all emit it first).
#
#   opte_v +0 state 3: a cc_spfpi held, its primitive at +184.
#
# The decisions depend only on the primitives' names, the same in both
# passes. Not inside compile time. Without -O every byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# ---- the names that go out before a held cc_spfpi: of the groups c and opt
# of each target, by prefix (cc_param alone), each of them only loads, moves
# and register arithmetic on every target (the instructions below)
my @pre = (qw(cc_li_ cc_ldr_ cc_ldrd_ cc_ldrm_ cc_ldrl_ cc_str_ cc_ldg_ cc_load_ cc_ldfp_ cc_rrest cc_setreg cc_global cc_raddpi cc_raddxd cc_raddrr cc_addpi), "cc_param\0");
my %allow = (riscv64 => qr/^(add|addi|addiw|andi|auipc|lb|lbu|ld|lh|lhu|lw|lwu|lui|slli|srai|srli|dword)$/,
    x86_64 => qr/^(addq\.i|leaq\.[mpx]|movl|movl\.m|movq|movq\.[imp]|movabsq|mov[sz][bw][lq]|mov[sz][bw][lq]\.m|movslq|movslq\.m)$/,
    aarch64 => qr/^(add|addi|adrp|ldr\w*|ldur\w*|movk|movn|movw|movz|orr|sxt[bhw]|uxt[bh])$/,
    arm => qr/^(add|ldr\w*|mov|movt|movw|sxt[bh]|uxt[bh])$/);
my (%ok, %bad);
for my $k (qw(riscv64 x86_64 aarch64 arm)) {
    open my $h, '<', "macros/$k.ff.txt" or die "optds: macros/$k.ff.txt: $!\n";
    my @l = <$h>;
    my ($g, $m);
    for my $i (0 .. $#l) {
        local $_ = $l[$i];
        if (/^(\S+):$/) { $g = $1; $m = undef; next }
        if (/^  (\S+):$/) { my $n = $1; $m = ($g eq 'c' || $g eq 'opt') && grep({ $_ =~ /\0$/ ? $n eq substr($_, 0, -1) : index($n, $_) == 0 } @pre) ? $n : undef; $ok{$m}++ if defined $m; next }
        next unless defined $m;
        # an instruction: at 4 spaces with operands after it (a parameter has none); riscv64's jal only over cc_li_big's constant (into zero)
        next unless /^    (\S+)$/;
        my $op = $1;
        next unless ($l[$i + 1] // '') =~ /^      /;
        next if $k eq 'riscv64' && $op eq 'jal' && $m eq 'cc_li_big' && ($l[$i + 2] // '') =~ /^      zero$/;
        $bad{$m} = "$k $op" unless $op =~ $allow{$k};
    }
}
die "optds: " . join(', ', map { "$_ ($bad{$_})" } sort keys %bad) . ": not only loads, moves and register arithmetic\n" if %bad;
my @ok = sort keys %ok;
die "optds: " . scalar(@ok) . " names\n" unless @ok > 60;

# ---- stage E: state 3
edit(\$t, 'opte', asm(8, "
    la opte_v t0
    ld 0 t0 t1
    beqz E1 t1
"), asm(8, "
    la opte_v t0
    ld 0 t0 t1
    beqz E1 t1
    li 3 t2
    bne rel:E3 t2 t1
    mv s4 a0
    call optdssp
    beqz ES1 a0
    la opte_v t0
    sd 184 s4 t0
    sd 192 s5 t0
    sd 200 s6 t0
    sd 208 s7 t0
    sd 216 s8 t0
    sd 224 s9 t0
    li 1 t0
    leave8
    ES1:
    mv s4 a0
    call optdslv
    beqz ES2 a0
    la opte_v t0
    sd 0 zero t0
    li 0 t0
    leave8
    ES2:
    mv s4 a0
    call optdsok
    beqz E2 a0
    li 0 t0
    leave8
    E3:
"), asm(8, "
    E1:
    la opte_v t0
    ld 8 t0 t1
    beqz E9 t1
"), asm(8, "
    E1:
    mv s4 a0
    call optdssp
    beqz ES3 a0
    la opte_v t0
    sd 184 s4 t0
    sd 192 s5 t0
    sd 200 s6 t0
    sd 208 s7 t0
    sd 216 s8 t0
    sd 224 s9 t0
    li 3 t1
    sd 0 t1 t0
    li 1 t1
    la opt_held t0
    sd 0 t1 t0
    li 1 t0
    leave8
    ES3:
    la opte_v t0
    ld 8 t0 t1
    beqz E9 t1
"));
# ---- optefx: the cc_spfpi held emitted
edit(\$t, 'optefx', asm(8, "
    sd 0 zero t0
    li 2 t1
    bne rel:FN t1 s4
"), asm(8, "
    sd 0 zero t0
    li 3 t1
    bne rel:FS t1 s4
    ld 184 t0 a0
    ld 192 t0 a1
    ld 200 t0 a2
    ld 208 t0 a3
    ld 216 t0 a4
    ld 224 t0 a5
    call opteem
    leave2
    FS:
    li 2 t1
    bne rel:FN t1 s4
"));

# ---- the tests
my $f = '';
# optdssp: a0 a name: a0 1 when it is cc_spfpi or cc_spfpi4
$f .= fn('optdssp', "
" . join('', map { my $c = ord(substr('cc_spfpi', $_, 1)); "    lbu $_ a0 t0\n    li $c t1\n    bne rel:P0 t1 t0\n" } 0 .. 7) . "
    lbu 8 a0 t0
    beqz P1 t0
    li 52 t1
    bne rel:P0 t1 t0
    lbu 9 a0 t0
    bnez P0 t0
    P1:
    li 1 a0
    ret
    P0:
    li 0 a0
    ret
", 6);
# optdslv: a0 a name: a0 1 when it is cc_leave
$f .= fn('optdslv', "
" . join('', map { my $c = ord(substr("cc_leave\0", $_, 1)); "    lbu $_ a0 t0\n    li $c t1\n    bne rel:V0 t1 t0\n" } 0 .. 8) . "
    li 1 a0
    ret
    V0:
    li 0 a0
    ret
", 6);
# optdsok: a0 a name: a0 1 when it may go out before a held cc_spfpi (by prefix)
{
    my $s = '';
    my $i = 0;
    for my $p (@pre) {
        my $next = "Q" . ++$i;
        $s .= join('', map { my $c = ord(substr($p, $_, 1)); $c ? "    lbu $_ a0 t0\n    li $c t1\n    bne rel:$next t1 t0\n" : "    lbu $_ a0 t0\n    bnez $next t0\n" } 0 .. length($p) - 1);
        $s .= "    j Q0\n    $next:\n";
    }
    $s .= "    li 0 a0\n    ret\n    Q0:\n    li 1 a0\n    ret\n";
    $f .= fn('optdsok', $s, 6);
}
my %cmt = (optdssp => 'a0 a name: a0 1 when it is cc_spfpi or cc_spfpi4 (optds.pl), else 0',
    optdslv => 'a0 a name: a0 1 when it is cc_leave (optds.pl), else 0',
    optdsok => 'a0 a name: a0 1 when it neither touches the stack nor stores to memory (loads, moves, register arithmetic: optds.pl\'s prefixes), so it may go out before a cc_spfpi stage E holds, else 0');
$f =~ s/^(      (\w+):\n)/$1 . ($cmt{$2} ? "        comment\n          $cmt{$2}\n" : '')/mge;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

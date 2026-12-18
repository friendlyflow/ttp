# optsh.pl: -O, x86_64's short forms (lane S4, item 4), after
# optrf.pl; run with T=macros/x86_64.ff.txt (then make refresh), then on
# ttpc.ff (in src/compiler: it reads macros/x86_64.ff.txt).
#
#   ttpc's own x86_64 forms have one fixed size: memory is SIB and disp32
#   (movzbq (%rbx) 9 bytes, lea -16(%rbp) 8), an alu's immediate imm32. The
#   group short memory of the section (isa/x86_64.pl) has mov's, lea's,
#   movzx's and movsx's forms with a displacement of 0 or 8 bits: m0 m8 (no
#   SIB; m0's base not rbp r13, neither's rsp r12), s0 s8 (SIB, base rsp or
#   r12), x0 x8 (base index scale; x0's base not rbp r13); the alu has .i8.
#   Here each macro of the groups c and opt with such a memory operand (.m
#   .mr .mi .x .xr .xi) or an alu immediate (.i) gets twins, in
#   macros/x86_64.ff.txt's group short: cc_ldfp_i64_s1 off is cc_ldfp_i64
#   off with movq.m8 off rbp rax, cc_addpi_s1 value cc_addpi value with
#   addq.i8. A literal displacement, base or immediate gives the twin its
#   short form; one that is a parameter gives twins for the values it may
#   take (-128..127, a base without SIB, with one): at most two such
#   operands, three twins with the most bytes saved (none for a macro that
#   counts its own bytes, pc - 15). The twins of a macro, the most saved
#   first, are in sh_nm (optx_tab) with what each needs of its first three
#   arguments (a mask: 1 zero, 2 -128..127, 4 not rsp r12, 8 not rsp rbp
#   r12 r13, 16 rsp or r12); prim0, just before it emits (Z9, after
#   optsync.pl and check-Ol's checks: they see the name it was), emits the
#   first twin whose needs hold (optsh: sh_ht, a hash of the names as
#   optsync.pl's).
#
# On x86_64 with -O, outside compile time, a primitive without a name as
# argument. The decisions depend only on the primitives' names and
# arguments, the same in both passes. Without -O every byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my %short = map { ($_ => 1) } qw(movb movw movl movq leal leaq movzbw movzbl movzbq movzwl movzwq movsbw movsbl movsbq movswl movswq movslq);
my %sib = (rsp => 1, esp => 1, r12 => 1, r12d => 1);
my %nom0 = (%sib, rbp => 1, ebp => 1, r13 => 1, r13d => 1);
my ($Z, $B, $N, $N0, $S) = (1, 2, 4, 8, 16);

# The macros of macros/x86_64.ff.txt's groups c and opt: [name, [params], [[op, operands...] ...], its lines]
sub macros {
    my ($file) = @_;
    open my $h, '<', $file or die "optsh: $file: $!\n";
    my ($g, @m);
    while (<$h>) {
        chomp;
        if (/^(\S.*):$/) { $g = $1; next }
        if (/^  (\S+):$/) { push @m, [$1, [], [], [], $g]; next }
        next unless @m && defined $g && $m[-1][4] eq $g;
        push @{ $m[-1][3] }, $_;
        if (/^    (\S.*)$/) { push @{ $m[-1][2] }, [$1] }
        elsif (/^      (\S.*)$/ && @{ $m[-1][2] }) { push @{ $m[-1][2][-1] }, $1 }
    }
    for my $m (@m) {
        my $ins = $m->[2];
        # (its parameters: the lines before the first with operands)
        my $k = 0;
        $k++ while $k < @$ins && @{ $ins->[$k] } == 1 && $ins->[$k][0] ne 'comment';
        $k = 0 if $k == @$ins;
        $m->[1] = [map { $_->[0] } @$ins[0 .. $k - 1]];
        $m->[2] = [@$ins[$k .. $#$ins]];
    }
    grep { $_->[4] eq 'c' || $_->[4] eq 'opt' } @m;
}

# A memory operand's choices: [form suffix, {param => mask}, bytes saved], the long form last
sub choices {
    my ($kind, $d, $b, $pi) = @_;
    my $lit = sub { $_[0] =~ /^-?\d+$/ };
    my @c;
    if ($kind eq 'x') {
        if ($lit->($d)) {
            push @c, ['x0', {}, 4] if $d == 0 && !$nom0{$b} && !exists $pi->{$b};
            push @c, ['x8', {}, 3] if $d >= -128 && $d <= 127 && !@c;
        } elsif (exists $pi->{$d}) {
            push @c, ['x8', { $d => $B }, 3];
        }
        return (@c, ['', {}, 0]);
    }
    my $dz = $lit->($d) && $d == 0;
    my $d8 = $lit->($d) && $d >= -128 && $d <= 127;
    if (exists $pi->{$b}) {
        my $dn = $lit->($d) ? ($d8 ? {} : undef) : exists $pi->{$d} ? { $d => $B } : undef;
        return ['', {}, 0] unless $dn;
        push @c, ['m0', { $b => $N0 }, 5] if $dz;
        push @c, ['m8', { %$dn, $b => $N }, 4], ['s' . ($dz ? 0 : 8), { %$dn, $b => $S }, $dz ? 4 : 3];
        return (@c, ['', {}, 0]);
    }
    return ['', {}, 0] unless $b =~ /^[a-z]/ && !exists $pi->{$b};
    if ($lit->($d)) {
        return ['m0', {}, 5] if $dz && !$nom0{$b};
        return [$sib{$b} ? ($dz ? 's0' : 's8') : 'm8', {}, $sib{$b} && !$dz ? 3 : 4] if $d8;
        return ['', {}, 0];
    }
    return (['' . ($sib{$b} ? 's8' : 'm8'), { $d => $B }, $sib{$b} ? 3 : 4], ['', {}, 0]) if exists $pi->{$d};
    ['', {}, 0];
}

# The twins of a macro: [[form suffix of each memory instruction], [mask of args 0 1 2], saved] (none: no twin)
sub twins {
    my ($m) = @_;
    my ($name, $ps, $ins) = @$m;
    my %pi = map { ($ps->[$_] => $_) } 0 .. $#$ps;
    # (a macro that counts its own bytes, pc - k, keeps its forms: cc_zero's jne.8)
    return () if grep { /^ +pc$/ } @{ $m->[3] };
    my @mem;
    for my $i (0 .. $#$ins) {
        my ($op, @a) = @{ $ins->[$i] };
        my ($base, $f) = split /\./, $op, 2;
        next unless defined $f;
        # (an alu immediate: .i imm rd, the .i8 form where imm is -128..127)
        if ($f eq 'i' && $base =~ /^(add|or|adc|sbb|and|sub|xor|cmp)[wlq]$/) {
            my $v = $a[0];
            if ($v =~ /^-?\d+$/) { push @mem, [$i, 'i', '', [['i8', {}, 3]]] if $v >= -128 && $v <= 127 }
            elsif (exists $pi{$v}) { push @mem, [$i, 'i', '', [['i8', { $v => $B }, 3], ['', {}, 0]]] }
            next;
        }
        next unless $short{$base} && $f =~ /^(m|mr|mi|x|xr|xi)$/;
        my $kind = substr($f, 0, 1);
        my $sfx = substr($f, 1);
        # (operands: .m disp base rd, .mr rs disp base, .mi imm disp base; .x .xr .xi the same with index scale after base)
        my $at = $sfx eq '' ? 0 : 1;
        my ($d, $b) = @a[$at, $at + 1];
        my @c = choices($kind, $d, $b, \%pi);
        push @mem, [$i, $kind, $sfx, \@c];
    }
    return () unless @mem;
    my @v = grep { @{ $_->[3] } > 2 || (@{ $_->[3] } == 2 && %{ $_->[3][0][1] }) } @mem;
    return () if @v > 2;
    # each combination of the parameter-bound operands' choices; the fixed ones their first choice
    my @combo = ([]);
    for my $o (@v) { @combo = map { my $c = $_; map { [@$c, $_] } @{ $o->[3] } } @combo }
    my @tw;
    for my $c (@combo) {
        my %pick = map { ($v[$_][0] => $c->[$_]) } 0 .. $#v;
        my @forms;
        my @mask = (0, 0, 0);
        my ($saved, $bad) = (0, 0);
        for my $o (@mem) {
            my $ch = $pick{$o->[0]} // $o->[3][0];
            my ($k, $need, $sv) = @$ch;
            push @forms, [$o->[0], $k eq '' ? undef : $o->[1] eq 'i' ? $k : "$k$o->[2]"];
            $saved += $sv;
            for my $p (keys %$need) { my $j = $pi{$p}; $bad = 1 if $j > 2; $mask[$j] |= $need->{$p} unless $bad }
        }
        next if $bad || !$saved;
        push @tw, [\@forms, \@mask, $saved];
    }
    @tw = sort { $b->[2] <=> $a->[2] } @tw;
    splice @tw, 3 if @tw > 3;
    # (a twin that needs nothing ends the list: none after it is taken)
    my @t;
    for (@tw) { push @t, $_; last unless grep { $_ } @{ $_->[1] } }
    @t;
}

# ---- the macros: the twins, in the group short
if ($tf =~ m{(?:^|/)(x86_64|riscv64|aarch64|arm)\.ff\.txt$}) {
    exit unless $1 eq 'x86_64';
    my $out = '';
    for my $m (macros($tf)) {
        my @tw = twins($m);
        my $n = 0;
        for my $tw (@tw) {
            $n++;
            my %f = map { ($_->[0] => $_->[1]) } grep { defined $_->[1] } @{ $tw->[0] };
            my @l = @{ $m->[3] };
            # (the instructions' lines: the k-th line at 4 spaces past the parameters)
            my ($k, $np) = (-1, scalar @{ $m->[1] });
            for my $l (@l) {
                next unless $l =~ /^    (\S+)$/;
                $k++;
                my $i = $k - $np;
                next unless $i >= 0 && defined $f{$i};
                my ($base, $f) = split /\./, $1, 2;
                $l = "    $base.$f{$i}";
            }
            $out .= "  $m->[0]_s$n:\n" . join('', map { "$_\n" } @l);
        }
    }
    $out or die "optsh: no twins\n";
    $t =~ s/\n*\z/\n/;
    $t .= "short:\n  comment\n    the twins of macros of c and opt (optsh.pl): cc_ldfp_i64_s1 off is cc_ldfp_i64 off with movq.m8, a short memory form (isa/x86_64.pl's group short memory),\n    cc_addpi_s1 value cc_addpi value with addq.i8; -O on x86_64 emits one in place of its macro where its arguments allow it.\n$out";
    save();
    exit;
}

# ---- ttpc.ff: the table, from macros/x86_64.ff.txt (made as above, its twins)
my @rec;
for my $m (macros('macros/x86_64.ff.txt')) {
    next if $m->[0] =~ /_s\d$/;
    my @tw = twins($m);
    next unless @tw;
    my $n = 0;
    push @rec, [$m->[0], [map { $n++; [$_->[1], "$m->[0]_s$n"] } @tw]];
}
die "optsh: no twins in macros/x86_64.ff.txt\n" unless @rec;
die "optsh: cc_ldfp_i64 has no twin\n" unless grep { $_->[0] eq 'cc_ldfp_i64' } @rec;
sub h { my $h = 0; $h = ($h * 31 + ord) & 0xffffffff for split //, $_[0]; $h & 511 }
my (@slot, @blob) = ((0) x 512);
push @blob, 0;
for my $r (@rec) {
    my $i = h($r->[0]);
    $i = ($i + 1) & 511 while $slot[$i];
    $slot[$i] = scalar @blob;
    push @blob, (map { ord } split //, $r->[0]), 0, scalar @{ $r->[1] };
    for my $tw (@{ $r->[1] }) { push @blob, @{ $tw->[0] }, (map { ord } split //, $tw->[1]), 0 }
}
die "optsh: sh_nm is past 16 KiB\n" if @blob > 16383;
# (7-bit bytes, as ascii: a slot two of them, low 7 bits first)
my $esc = sub { join '', map { chr($_) =~ /^[0-9A-Za-z_.]$/ ? chr($_) : sprintf '\x%02x', $_ } @_ };
my @ht = map { ($_ & 127, $_ >> 7) } @slot;
my $lines = sub { my @b = @_; my $s = ''; while (@b) { $s .= "    ascii\n      " . $esc->(splice @b, 0, 240) . "\n" } $s };
sub xtab_add {
    my ($asc) = @_;
    $t =~ /^  optx_tab:\n((?:    ascii\n      .*\n)+)/m or die "no optx_tab (optidx.pl first)\n";
    my ($end, $body) = ($+[1], $1);
    my $off = 0;
    for my $l ($body =~ /^      (.*)$/mg) { next if $l eq '\e'; (my $b = $l) =~ s/\\(?:\\|n|x[0-9a-fA-F]{2})/X/g; $off += length $b }
    substr($t, $end, 0) = $asc;
    $off;
}
my $oht = xtab_add($lines->(@ht));
my $onm = xtab_add($lines->(@blob));
my $xadds = sub { my ($i, $o, $r) = @_; my $c = "${i}la optx_tab $r\n"; while ($o > 2000) { $c .= "${i}addi 2000 $r $r\n"; $o -= 2000 } "$c${i}addi $o $r $r" };
my $la = sub { my $c = shift; $c =~ s{^(\s*)la (sh_ht|sh_nm) (\S+)$}{$xadds->($1, $2 eq 'sh_ht' ? $oht : $onm, $3)}mge; $c };

# ---- prim0: the name emitted, its twin's where one is taken
edit(\$t, 'prim0', "        Z9:\n", "        Z9:\n" . asm(8, "
    addi -64 sp sp
    sd 0 ra sp
    sd 16 a1 sp
    sd 24 a2 sp
    sd 32 a3 sp
    sd 40 a4 sp
    sd 48 a5 sp
    call optsh
    ld 0 sp ra
    ld 16 sp a1
    ld 24 sp a2
    ld 32 sp a3
    ld 40 sp a4
    ld 48 sp a5
    addi 64 sp sp
"));
$t =~ s/^(      prim0:\n        comment\n)/$1          with -O on x86_64 it emits a macro's twin of short forms where its arguments allow it (optsh, optsh.pl)\n/m or die "optsh: prim0's comment\n";

my $f = fn('optsh', $la->("
    enter8
    mv a0 s4
    mv a2 s6
    mv a3 s7
    mv a4 s8
    mv a5 s9
    la opt_on t0
    ld 0 t0 t0
    beqz SH9 t0
    la targ_abi t0
    ld 0 t0 t0
    li 3 t1
    bne rel:SH9 t1 t0
    la ccs t0
    ld CC_jit t0 t0
    bnez SH9 t0
    bnez SH9 s9
    mv s6 a0
    call optshc
    mv a0 s10
    mv s7 a0
    call optshc
    mv a0 s11
    mv s8 a0
    call optshc
    mv a0 s5
    li 0 t1
    mv s4 t2
    SH1:
    lbu 0 t2 t3
    beqz SH2 t3
    slli 5 t1 t4
    sub t1 t4 t1
    add t3 t1 t1
    addi 1 t2 t2
    j SH1
    SH2:
    andi 511 t1 t1
    SH3:
    la sh_ht t2
    add t1 t2 t2
    add t1 t2 t2
    lbu 0 t2 t3
    lbu 1 t2 t4
    slli 7 t4 t4
    or t4 t3 t3
    beqz SH9 t3
    la sh_nm t2
    add t3 t2 t2
    mv s4 t4
    SC:
    lbu 0 t2 t5
    lbu 0 t4 t6
    bne rel:SN t5 t6
    beqz SF t5
    addi 1 t2 t2
    addi 1 t4 t4
    j SC
    SN:
    addi 1 t1 t1
    andi 511 t1 t1
    j SH3
    SF:
    lbu 1 t2 t3
    addi 2 t2 t2
    SL:
    beqz SH9 t3
    lbu 0 t2 t4
    and t4 s10 t5
    bne rel:SX t5 t4
    lbu 1 t2 t4
    and t4 s11 t5
    bne rel:SX t5 t4
    lbu 2 t2 t4
    and t4 s5 t5
    bne rel:SX t5 t4
    addi 3 t2 a0
    leave8
    SX:
    addi 3 t2 t2
    SY:
    lbu 0 t2 t4
    addi 1 t2 t2
    bnez SY t4
    addi -1 t3 t3
    j SL
    SH9:
    mv s4 a0
    leave8
"), 6);
$f .= fn('optshc', "
    li 0 t0
    bnez SC1 a0
    addi 1 t0 t0
    SC1:
    addi 128 a0 t1
    li 256 t2
    bltu rel:SC2 t2 t1
    j SC3
    SC2:
    addi 2 t0 t0
    SC3:
    andi -9 a0 t1
    li 4 t2
    beq rel:SC4 t2 t1
    addi 4 t0 t0
    j SC5
    SC4:
    addi 16 t0 t0
    SC5:
    andi -10 a0 t1
    beq rel:SC6 t2 t1
    addi 8 t0 t0
    SC6:
    mv t0 a0
    ret
", 6);
my %rc = (optsh => 'prim0\'s a0..a5 the primitive it emits: a0 its name, or with -O on x86_64 that of its first twin whose needs its arguments meet (sh_ht, sh_nm: optsh.pl), short forms in its macro',
    optshc => 'a0 what an argument a0 is, for a twin\'s needs: 1 zero, 2 -128..127, 4 not 4 or 12 (rsp r12), 8 not 4 5 12 13 (rsp rbp r12 r13), 16 4 or 12 (optsh.pl)');
$f =~ s/^(      (\w+):\n)/$1 . ($rc{$2} ? "        comment\n          $rc{$2}\n" : '')/mge;
once(\$t, "\n    2:\n      comment\n        the C layer, definitions", "\n${f}    2:\n      comment\n        the C layer, definitions", 'cc layer 2');
save();

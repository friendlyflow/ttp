#!/usr/bin/env perl
# gentab.pl MACROS OPT.C: opt.c's table of the primitives ffopt passes through as they are (barriers), made from a
# target's macros (macros/riscv64.ff.txt, aarch64.ff.txt, x86_64.ff.txt): each macro with no parameter (or a known
# one) that touches neither sp nor s0..s11, ra, t6 (ffopt's own scratch), a label, a call, nor another macro; the
# registers it reads before it writes them and those it writes (where it branches inside, those too as read), as
# masks. Rewrites the lines between opt.c's "gentab TARGET {" and "}" markers; and between "sizetab TARGET {" and
# "}" each macro's most bytes (for the branches ffopt makes short: their label in reach); x86_64's from isa/x86_64.pl, each
# form one size: the C layer's macros and the forms ffopt emits.
use strict; use warnings;
my ($mac, $c) = @ARGV;
my ($tg) = $mac =~ m{(\w+)\.ff\.txt$} or die "gentab: which target: $mac\n";
my %R = (a0=>10,a1=>11,a2=>12,a3=>13,a4=>14,a5=>15,a6=>16,a7=>17,t0=>5,t1=>6,t2=>7,t3=>28,t4=>29,t5=>30,t6=>31);
my %skip = map { $_ => 1 } qw(cc_li_pos cc_li_neg cc_getreg cc_setreg cc_addreg cc_subreg cc_argreg cc_tosc cc_fromsc);
my %param = map { $_ => 1 } qw(cc_rv_pf cc_rv_pd cc_rv_va8);
# what no barrier may touch: riscv64 sp, s0..s11, ra, t6 (ffopt's scratch); aarch64 sp, x29 (FP), x30, x19..x28 and x15 (ffopt's scratch)
my $nogo = qr/\b(sp|s0|s[1-9]|s1[01]|rel|jal|jalr|call|ecall|ra|j|tail|la|t6|align|cc_\w+)\b/;
my ($isst, $isbr) = (qr/^(s[bhwd]|fs[wdh])$/, qr/^b/);
if ($tg eq 'aarch64') {
  %R = map { ("x$_" => $_, "w$_" => $_) } 0 .. 30;
  $nogo = qr/\b(sp|wsp|[xw]29|fp|[xw]30|lr|[xw]15|[xw]19|[xw]2[0-8]|rel|pagerel|lo12|bl|blr|br|ret|retr|svc|align|cc_\w+)\b/;
  ($isst, $isbr) = (qr/^(st|prfm|movk|bfm|bfi|bfxil)/, qr/^(b\.|b$|cb|tb)/);   # movk and the bit-field inserts read their destination
}
my $arm = $tg eq 'arm';
if ($arm) {   # r0..r15 (sp 13, lr 14, pc 15); no barrier touching r4..r11 (callee-saved, FP), pc, a label, a branch or call, svc, ldm/stm,
              # nor a pair primitive (i64 in two registers: not taken yet); push/pop of r0..r3, r12, lr only (their masks), and what
              # touches sp is marked by sp's bit (13) in what it reads: sp at the C layer's place or deeper first
  %R = ((map { ("r$_" => $_) } 0 .. 15), sp => 13, lr => 14, pc => 15, ip => 12);
  $nogo = qr/\b(r[4-9]|r1[01]|fp|pc|r15|arel|trel|b|bl|blx|blxi|bx|b(eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le)|svc|ldm\w*|stm\w*|align|cc_\w+)\b/;
  ($isst, $isbr) = (qr/^(str|vstr|vpush|vmov\.sr|vmov\.drr|vmsr|cmp|cmn|tst|teq|vcmp)/, qr/^(b|bl|bx|blx)$/);
}
my $x86 = $tg eq 'x86_64';
if ($x86) {   # registers by their numbers (any size); no barrier touching rsp, rbp (FP), rbx, r12..r15 (callee-saved), a jump, a call, a label (.p), pc, push or pop
  my @q = qw(rax rcx rdx rbx rsp rbp rsi rdi r8 r9 r10 r11 r12 r13 r14 r15);
  my @l = qw(eax ecx edx ebx esp ebp esi edi r8d r9d r10d r11d r12d r13d r14d r15d);
  my @w = qw(ax cx dx bx sp bp si di r8w r9w r10w r11w r12w r13w r14w r15w);
  my @b = qw(al cl dl bl spl bpl sil dil r8b r9b r10b r11b r12b r13b r14b r15b);
  %R = map { ($q[$_] => $_, $l[$_] => $_, $w[$_] => $_, $b[$_] => $_) } 0 .. 15;
  $nogo = qr/\b(rsp|esp|sp|spl|rbp|ebp|bp|bpl|rbx|ebx|bx|bl|r1[2-5][dwb]?|call|ret|syscall|sysenter|int|int3|leave|enter|push\w*|pop\w*|j\w+|pc|rel32|rel8|align|cc_\w+)\b|\.p[ri]?\b/;
}
# x86_64: the registers an instruction reads and writes without naming them (rax 1, rcx 2, rdx 4, rsi 0x40, rdi 0x80)
my %ximp = (cqo => [1, 4], cdq => [1, 4], cwd => [1, 4], cdqe => [1, 1], cwde => [1, 1], cbw => [1, 1], rdtsc => [0, 5],
            lock => [0, 0], mfence => [0, 0], lfence => [0, 0], sfence => [0, 0], pause => [0, 0], nop => [0, 0]);
my $xstr = qr/^(rep\w*|(movs|stos|lods|scas|cmps)[bwlq])$/;                     # string instructions (bare): rax rcx rsi rdi
my $xwo = qr/^(movl|movq|movabsq|movz[bw][lq]|movs[bw][lq]|movslq|lea[lq])(\.(m|m0|m8|s0|s8|x|x0|x8|p|i))?$/;   # write all of the last, read none of it
my $xst = qr/\.(m|m0|m8|s0|s8|x|x0|x8|p)(r|i|i8|1|cl)$/;                         # to memory: no register written
my $twow = qr/^ldp/;                                                 # aarch64's ldp writes its last two
my $atom = qr/^(ld[a]?xr|st[l]?xr|ld[a]?xp|st[l]?xp|cas|swp|ld(add|clr|set|eor|smax|smin|umax|umin))/;   # exclusives and LSE: no barrier elsif ($tg ne 'riscv64' && !$x86) { die "gentab: no table for $tg\n" }
my $out = '';
# the macros flat: NAME: |param |op operand... (a macro at indent 2, its parameters and instructions at 4, deeper nodes their operands)
my @flat;
open my $f, '<', $mac or die "gentab: $mac\n";
while (<$f>) {
  chomp;
  if (/^  (\S.*):$/) { push @flat, [$1, []]; next }
  next unless @flat;
  if (/^    (\S.*)$/) { push @{$flat[-1][1]}, $1; next }
  if (/^      +(\S.*)$/) { $flat[-1][1][-1] .= " $1" if @{$flat[-1][1]}; next }
  push @flat, ['', []] if /^\S/ || /^  \S/;
}
close $f;
for (@flat) {
  my ($n, $b) = ($_->[0], join('', map { " |$_" } @{$_->[1]}));
  next unless $n =~ /^cc_[a-z0-9_]+$/;
  next if $skip{$n};
  next if 0 && $arm && $n =~ /_(p|pu|lp|lpu|pq|pc)$|_pu?_/;
  my @p = split /\s*\|/, $b; shift @p;
  my (@par, @ins);
  for (@p) { if (/^\w+$/) { push @par, $_ } else { push @ins, $_ } }
  next unless @ins;
  next if @par && !$param{$n};
  my $body = join(" | ", @ins);
  # arm: branches by bytes within the macro: forward ones skip what follows (a register only that part writes, not
  # written before, read too: its old value goes on that way); back only where r4..r6 are saved first and restored
  # last (push, pop 0x70: the 64-bit divisions' rounds, each register written before the loop reads it), r4..r6 then
  # none of its registers
  my $keep = $arm && $ins[0] eq 'push 0x70' && $ins[-1] eq 'pop 0x70';
  my $abr = qr/^b(eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le)? -?\d+$/;
  (my $nb = join(" | ", grep { !($arm && $_ =~ $abr) } @ins));
  next if $keep ? $body =~ /\b(r[7-9]|r1[01]|fp|pc|r15|arel|trel|bl|blx|blxi|bx|svc|ldm\w*|stm\w*|align|cc_\w+)\b/ : $nb =~ $nogo;
  next if $body =~ /^\s*(dword|word|byte|ascii)/;
  my ($r, $w, $br, $spd) = (0, 0, 0, 0);
  my ($skip, $chk, $wb, $wsnap) = (0, 0, 0, 0);
  my $rd = sub { my $x = shift; $r |= 1 << $R{$x} if exists $R{$x} && !($w & (1 << $R{$x})) };
  for my $i (@ins) {
    if ($chk) { $r |= ($w & ~$wb) & ~$wsnap; $chk = 0 }
    if ($skip > 0) { $chk = 1; $wb = $w; $skip-- }
    my @t = split " ", $i; my $op = shift @t;
    if ($x86) {
      if (!@t) { if ($op =~ $xstr) { $r |= 0xc3 & ~$w; $w |= 0xc3; next } if ($ximp{$op}) { $r |= $ximp{$op}[0] & ~$w; $w |= $ximp{$op}[1]; next } $r = -1; last }
      my @g = grep { exists $R{$_} } @t;
      my ($rr, $ww) = (0, 0);
      $rr |= 1 << $R{$_} for @g;
      if ($op =~ /^(xchg|xadd|cmpxchg)/) { $ww = $rr; $rr |= 1 if $op =~ /^cmpxchg/; $ww |= 1 if $op =~ /^cmpxchg/ }
      elsif ($op !~ $xst && exists $R{$t[-1]}) { $ww = 1 << $R{$t[-1]}; $rr &= ~$ww if $op =~ $xwo && !grep { exists $R{$_} && $R{$_} == $R{$t[-1]} } @t[0 .. $#t - 1] }
      if ($op =~ /^(i?div|mul)[bwlq](\.|$)/ || $op =~ /^imul[bwlq]\.1$/) { $rr |= 5; $ww |= 5 }
      $rr |= 2 if $op =~ /\.[mx]?cl$/;
      $r |= $rr & ~$w; $w |= $ww;
      next;
    }
    next unless @t;
    if ($arm) {
      if ($op =~ /^(push|pop)$/) {   # a mask of registers: r0..r3, r12, lr only (r4..r6 where kept)
        my $m = $t[0] =~ /^0x/ ? hex $t[0] : $t[0];
        if ($m !~ /^\d+$/ || ($m & ~($keep ? 0x507f : 0x500f))) { $r = -1; last }
        $r |= 1 << 13;
        my $nb = 0; for my $k (0 .. 15) { $nb++ if $m & (1 << $k) } $spd += $op eq 'push' ? -4 * $nb : 4 * $nb;
        if ($op eq 'push') { for my $k (0 .. 15) { $r |= 1 << $k if $m & (1 << $k) && !($w & (1 << $k)) } }
        else { $w |= $m }
        next;
      }
      $r |= 1 << 13 if grep { $_ eq 'sp' } @t;
      if ($op =~ /\.(pre|post)$/ && @t >= 3 && $t[1] eq 'sp' && $t[0] =~ /^-?\d+$/) { $spd += $t[0] }   # sp moved and back: the macro's own
      elsif ($t[-1] eq 'sp' && $op !~ $isst) { $r = -1; last }   # sp set: no barrier
      if ($op =~ /^(umull|smull|umlal|smlal|vmov\.rrd)/) {   # two written: the last two (umlal, smlal: read too)
        $rd->($_) for @t[0 .. $#t - 2];
        if ($op =~ /mlal/) { $rd->($_) for @t[-2, -1] }
        for my $x (@t[-2, -1]) { $w |= 1 << $R{$x} if exists $R{$x} }
        next;
      }
      if ($op =~ /\.(pre|post)$/ && @t >= 3) { $rd->($t[1]); $w |= 1 << $R{$t[1]} if exists $R{$t[1]} }   # writeback: the base written
      if ($op =~ /\.if$/) { $rd->($t[-1]) }   # conditional: the destination kept where the condition fails
    }
    if ($tg eq 'aarch64' && $op =~ $atom) { $r = -1; last }
    if ($tg eq 'aarch64' && $op =~ $twow && @t >= 2) { $rd->($_) for @t[0 .. $#t - 2]; for my $x (@t[-2, -1]) { $w |= 1 << $R{$x} if exists $R{$x} } next }
    if ($tg eq 'aarch64' && $op =~ /\.(pre|post)$/ && @t >= 3) { $rd->($t[1]); $w |= 1 << $R{$t[1]} if exists $R{$t[1]} }   # writeback: the base (after the offset) written
    if ($arm && $i =~ $abr) {
      if ($t[0] < 0) { if (!$keep) { $r = -1; last } next }
      if ($t[0] % 4) { $r = -1; last }
      my $k = $t[0] / 4 + 1;
      if ($k > $skip) { $skip = $k; $wsnap = $w }
      next;
    }
    if ($op =~ $isbr) { $br = 1; $rd->($_) for @t; next }
    if ($op =~ $isst) { $rd->($_) for @t; next }
    $rd->($_) for @t[0 .. $#t - 1];
    $w |= 1 << $R{$t[-1]} if exists $R{$t[-1]};
  }
  $r |= ($w & ~$wb) & ~$wsnap if $chk && $r >= 0;
  next if $r < 0 || $spd || $skip;
  $r |= $w if $br;
  if ($keep) { $r &= ~0x70; $w &= ~0x70 }
  $w &= ~(1 << 13) if $arm;
  $out .= sprintf "  { \"%s\", 0x%xLL, 0x%xLL },\n", $n, $r, $w;
}
# the sizes: each macro's most bytes, and whether that is its size whatever its operands (exact) (4 an instruction; li32, la, call, tail and dword 8, li 32, word 4; a macro
# named as an instruction its own size), none for one with align, ascii or what is not known
my (%body, %size);
for (@flat) { $body{$_->[0]} = $_->[1] if $_->[0] ne '' }
my %bare = map { $_ => 1 } qw(ecall ret fence nop ebreak isb yield);
%bare = map { $_ => 1 } qw(vmrs.nzcv nop clrex) if $arm;
my %fixed = (li32 => 8, la => 8, lla => 8, call => 8, tail => 8, dword => 8, li => 32, word => 4, half => 2, byte => 1);
%fixed = (dword => 8, word => 4, half => 2, byte => 1) if $arm;   # (arm: li, la and call are macros of the file, their sizes its)
# exact: no part whose size depends on its operands (li, a macro that is not exact)
my %exact;
my $ex; $ex = sub {
  my ($n, $d) = @_;
  return $exact{$n} if exists $exact{$n};
  return 0 if $d > 8;
  my $e = 1;
  for my $i (@{$body{$n}}) {
    my @t = split " ", $i; my $op = shift @t;
    next if !@t && !$bare{$op};
    if ($op eq 'li' && !$arm) { $e = 0; last }
    if (exists $body{$op} && !exists $fixed{$op}) { $e = 0, last if !$ex->($op, $d + 1) }
  }
  return $exact{$n} = $e;
};
my $sz; $sz = sub {
  my ($n, $d) = @_;
  return $size{$n} if exists $size{$n};
  return -1 if $d > 8;
  my $s = 0;
  for my $i (@{$body{$n}}) {
    my @t = split " ", $i; my $op = shift @t;
    next if !@t && !$bare{$op};
    if ($op =~ /^(align|ascii|asciz|zero|reserve)$/) { $s = -1; last }
    if (exists $body{$op} && !exists $fixed{$op}) { my $k = $sz->($op, $d + 1); if ($k < 0) { $s = -1; last } $s += $k; next }
    $s += exists $fixed{$op} ? $fixed{$op} : 4;
  }
  return $size{$n} = $s;
};
my $sout = '';
if ($x86) {   # x86_64: every form has one size (isa/x86_64.pl), a macro the sum of its parts: the C layer's macros and the forms ffopt emits, all exact
  (my $src = $mac) =~ s{macros/[^/]*$}{}; $src = "./$src" if $src !~ m{^/};
  unshift @INC, "${src}gen";
  my $sec = do "${src}isa/x86_64.pl"; die "gentab: isa/x86_64.pl: $@\n" if $@ || !$sec;
  my (%def, %xs);
  my $walk; $walk = sub { for my $c (@{$_[0]{children}}) { if ($c->{content} =~ /^[0-9]+:$/) { $walk->($c); next } $def{$1} //= $c if $c->{content} =~ /^(\S+):$/ && @{$c->{children}} } };
  $walk->($_) for @{$sec->{children}};
  my %data = (byte => 1, half => 2, word => 4, dword => 8);
  my $bits = sub { my ($c) = @_;   # a field of an encoding: fixed bits, or a slice name[hi:lo|...]
    return length $c->{children}[0]{content} if $c->{content} =~ /^\S+:$/ && @{$c->{children}} == 1 && !@{$c->{children}[0]{children}};
    if ($c->{content} =~ /\[(.+)\]$/) { my $b = 0; for (split /\|/, $1) { my ($h, $l) = /^(\d+)(?::(\d+))?$/; $b += $h - ($l // $h) + 1 } return $b }
    undef };
  my $xsz; $xsz = sub { my ($n, $d) = @_;
    return $xs{$n} if exists $xs{$n};
    return $data{$n} if exists $data{$n};
    return -1 if $d > 10 || !$def{$n};
    my @ch = @{$def{$n}{children}}; my ($b, $s, $enc, $i) = (0, 0, 0, 0);
    $i++ while $i < @ch && !@{$ch[$i]{children}} && !$def{$ch[$i]{content}};   # the parameters
    for my $c (@ch[$i .. $#ch]) {
      my $fb = $bits->($c);
      if (defined $fb) { $b += $fb; $enc = 1; next }
      next if $c->{content} eq 'comment';
      my $k = $xsz->($c->{content}, $d + 1); return $xs{$n} = -1 if $k < 0; $s += $k;
    }
    if ($enc) { return $xs{$n} = -1 if $b % 8; $s += $b / 8 }
    $xs{$n} = $s };
  my $emits = qr/^(cc_[a-z0-9_]+|(mov[bwlq]|movabsq|movz[bw][lq]|movs[bw]q|movslq|leaq|addq|subq|andq|orq|xorq|xorl|cmp[bwlq]|testq|imulq|idivq|divq|negq|notq|shlq|shrq|sarq|xchgq|set[a-z]+|j[a-z]+)(\.[a-z0-9]+)?|li|li32|la|mv|cqo|syscall|byte|half|word|dword)$/;
  for my $n (sort(keys %def), sort(keys %data)) { next unless $n =~ $emits; my $k = $xsz->($n, 0); $sout .= sprintf "  { \"%s\", %d, 1 },\n", $n, $k if $k >= 0 }
} else {
for my $n (sort keys %body) { my $k = $sz->($n, 0); $sout .= sprintf "  { \"%s\", %d, %d },\n", $n, $k, $ex->($n, 0) if $k >= 0 && $n =~ /^[a-z0-9_.]+$/ }
}
open my $g, '<', $c or die "gentab: $c\n"; local $/; my $t = <$g>; close $g;
$t =~ s/(gentab $tg \{[^\n]*\n).*?(  \{ 0, 0, 0 \} \/\* \} gentab \*\/)/$1$out$2/s or die "gentab: no markers in $c\n";
$t =~ s/(sizetab $tg \{[^\n]*\n).*?(  \{ 0, 0, 0 \} \/\* \} sizetab \*\/)/$1$sout$2/s or die "gentab: no sizetab markers in $c\n";
open $g, '>', $c or die; print $g $t; close $g;

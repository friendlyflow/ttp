#!/usr/bin/env perl
# gentab.pl MACROS OPT.C: opt.c's table of the primitives ffopt passes through as they are (barriers), made from a
# target's macros (macros/riscv64.ff.txt, macros/aarch64.ff.txt): each macro with no parameter (or a known
# one) that touches neither sp nor s0..s11, ra, t6 (ffopt's own scratch), a label, a call, nor another macro; the
# registers it reads before it writes them and those it writes (where it branches inside, those too as read), as
# masks. Rewrites the lines between opt.c's "gentab TARGET {" and "}" markers; and between "sizetab TARGET {" and
# "}" each macro's most bytes (for the branches ffopt makes short: their label in reach).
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
my $twow = qr/^ldp/;                                                 # aarch64's ldp writes its last two
my $atom = qr/^(ld[a]?xr|st[l]?xr|ld[a]?xp|st[l]?xp|cas|swp|ld(add|clr|set|eor|smax|smin|umax|umin))/;   # exclusives and LSE: no barrier elsif ($tg ne 'riscv64') { die "gentab: no table for $tg\n" }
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
  my @p = split /\s*\|/, $b; shift @p;
  my (@par, @ins);
  for (@p) { if (/^\w+$/) { push @par, $_ } else { push @ins, $_ } }
  next unless @ins;
  next if @par && !$param{$n};
  my $body = join(" | ", @ins);
  next if $body =~ $nogo;
  next if $body =~ /^\s*(dword|word|byte|ascii)/;
  my ($r, $w, $br) = (0, 0, 0);
  my $rd = sub { my $x = shift; $r |= 1 << $R{$x} if exists $R{$x} && !($w & (1 << $R{$x})) };
  for my $i (@ins) {
    my @t = split " ", $i; my $op = shift @t; next unless @t;
    if ($tg eq 'aarch64' && $op =~ $atom) { $r = -1; last }
    if ($tg eq 'aarch64' && $op =~ $twow && @t >= 2) { $rd->($_) for @t[0 .. $#t - 2]; for my $x (@t[-2, -1]) { $w |= 1 << $R{$x} if exists $R{$x} } next }
    if ($tg eq 'aarch64' && $op =~ /\.(pre|post)$/ && @t >= 3) { $rd->($t[1]); $w |= 1 << $R{$t[1]} if exists $R{$t[1]} }   # writeback: the base (after the offset) written
    if ($op =~ $isbr) { $br = 1; $rd->($_) for @t; next }
    if ($op =~ $isst) { $rd->($_) for @t; next }
    $rd->($_) for @t[0 .. $#t - 1];
    $w |= 1 << $R{$t[-1]} if exists $R{$t[-1]};
  }
  next if $r < 0;
  $r |= $w if $br;
  $out .= sprintf "  { \"%s\", 0x%xLL, 0x%xLL },\n", $n, $r, $w;
}
# the sizes: each macro's most bytes, and whether that is its size whatever its operands (exact) (4 an instruction; li32, la, call, tail and dword 8, li 32, word 4; a macro
# named as an instruction its own size), none for one with align, ascii or what is not known
my (%body, %size);
for (@flat) { $body{$_->[0]} = $_->[1] if $_->[0] ne '' }
my %bare = map { $_ => 1 } qw(ecall ret fence nop ebreak isb yield);
my %fixed = (li32 => 8, la => 8, lla => 8, call => 8, tail => 8, dword => 8, li => 32, word => 4, half => 2, byte => 1);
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
    if ($op eq 'li') { $e = 0; last }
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
for my $n (sort keys %body) { my $k = $sz->($n, 0); $sout .= sprintf "  { \"%s\", %d, %d },\n", $n, $k, $ex->($n, 0) if $k >= 0 && $n =~ /^[a-z0-9_.]+$/ }
open my $g, '<', $c or die "gentab: $c\n"; local $/; my $t = <$g>; close $g;
$t =~ s/(gentab $tg \{[^\n]*\n).*?(  \{ 0, 0, 0 \} \/\* \} gentab \*\/)/$1$out$2/s or die "gentab: no markers in $c\n";
$t =~ s/(sizetab $tg \{[^\n]*\n).*?(  \{ 0, 0, 0 \} \/\* \} sizetab \*\/)/$1$sout$2/s or die "gentab: no sizetab markers in $c\n";
open $g, '>', $c or die; print $g $t; close $g;

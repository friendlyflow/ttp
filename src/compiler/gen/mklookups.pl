#!/usr/bin/env perl
# mklookups.pl — fault 49's tree: N globals named past 32 bytes in layers of
# two levels (255 a layer), F functions each adding R of them (a fixed
# pseudo-random pick) to the one before's, _start exiting with the last's.
# Every name a function reads is enumconst's question of the page (enumin,
# pgenums), which walked all of it before enumidx.pl. ctime compiles it from
# 20000 1000 20 within its timeout and runs it (exit 49).
#
#   perl gen/mklookups.pl 20000 1000 20 > clookups.ff.txt
use strict; use warnings;
my ($n, $f, $r) = @ARGV;
my $seed = 12345; sub rnd { $seed = ($seed * 1103515245 + 12345) % 2147483648; $seed }
print "license\n  GPL-3.0-only\n  Copyright (C) 2026 Nico Verrijdt\n";
my @items;
for my $i (1 .. $n) { push @items, sprintf("ossl_provider_global_value_number_%06d:\n  long\n  %d\n", $i, $i % 7) }
my $sum = 0;
for my $k (1 .. $f) {
    my $t = sprintf("ossl_provider_function_number_%06d:\n  long\n  s:\n    long\n    %s\n", $k, $k > 1 ? sprintf("ossl_provider_function_number_%06d", $k - 1) : "0");
    for (1 .. $r) { my $g = rnd() % $n + 1; $sum += $g % 7; $t .= sprintf("  s\n  +=\n  ossl_provider_global_value_number_%06d\n", $g) }
    $t .= "  return\n    s\n";
    push @items, $t;
}
my @layers; my $j = 0;
while (@items) { my @l = splice @items, 0, 255; push @layers, "$j:\n" . join('', map { s/^/  /mgr } @l); $j++ }
$j = 0;
while (@layers) { my @l = splice @layers, 0, 255; print "$j:\n", map { s/^/  /mgr } @l; $j++ }
printf "_start:\n  void\n  syscall\n    SYS_exit\n    ossl_provider_function_number_%06d\n", $f;

#!/usr/bin/perl
# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# csavx.pl FILE: csema -l -t x86_64's page of progs/csavx.i (tools-check,
# F-21) marks each function as gcc compiles it: avx (AVX), avx512 (AVX-512)
# or nothing, first under its name; the global named avx is avx'.
use strict;
use warnings;
my %want = (plain => '', inavx => 'avx', attr512 => 'avx512', proto => 'avx', noavx => '', withfma => 'avx', after => '');
my ($f) = @ARGV;
open my $h, '<', $f or die "csavx: $f: $!\n";
my @l = <$h>;
chomp @l;
my (%got, $avx);
for my $i (0 .. $#l - 1) {
    $avx = 1 if $l[$i] eq "  avx':";
    next unless $l[$i] =~ /^  (\w+):$/ && exists $want{$1};
    my $n = $1;
    my $first = $l[$i + 1] =~ /^    (\S.*)$/ ? $1 : '';
    $got{$n} = $first =~ /^avx(?:512)?$/ ? $first : '';
}
my $bad = 0;
for my $n (sort keys %want) {
    if (!exists $got{$n}) { print "csavx: no function $n in $f\n"; $bad = 1; next }
    next if $got{$n} eq $want{$n};
    print "csavx: $n is marked '$got{$n}', not '$want{$n}'\n";
    $bad = 1;
}
unless ($avx) { print "csavx: no global avx' in $f\n"; $bad = 1 }
exit $bad;

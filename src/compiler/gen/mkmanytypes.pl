#!/usr/bin/env perl
# mkmanytypes.pl — fault 44's tree: N struct types recK (one int a) and a
# global gK of each, in layers of two levels (255 a layer), _start exiting
# with gN's a, 42. ctime compiles it from 70000: some 210000 labels and
# 70000 owners of find_label's index (labelidx.pl, idxown.pl).
#
#   perl gen/mkmanytypes.pl 70000 > cmanytypes.ff.txt
use strict; use warnings;
my $n = shift // 70000;
print "license\n  GPL-3.0-only\n  Copyright (C) 2026 Nico Verrijdt\n";
my @items;
for my $i (1 .. $n) { push @items, "rec$i:\n  struct\n  a:\n    int\n", "g$i:\n  rec$i\n" }
my @layers; my $j = 0;
while (@items) { my @l = splice @items, 0, 255; push @layers, "$j:\n" . join('', map { s/^/  /mgr } @l); $j++ }
$j = 0;
while (@layers) { my @l = splice @layers, 0, 255; print "$j:\n", map { s/^/  /mgr } @l; $j++ }
print "_start:\n  void\n  g$n\n    a\n  =\n  42\n  syscall\n    SYS_exit\n    g$n\n      a\n";

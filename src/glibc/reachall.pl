#!/usr/bin/env perl
# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# reachall.pl — a program that reaches all of glibc in ff: it takes the
# address of every root of glibc's page (glibc.roots, the names its objects
# define) that the tree's index has, by its ff name (the name, or name' where
# csema named it so), so ttpc compiles every function and global of the
# tree; a name of the tree that ttpc cannot compile (an unknown function, a
# leaf of C that names no value) stops it, where only the programs that
# reach it would (tsearch's trecurse: "unknown function: action", which no
# milestone reached). reachall-check (src/glibc) compiles and runs it.
#
#   perl reachall.pl glibc.roots index.ff.txt > reachall-prog.ff.txt
use strict; use warnings;
my ($roots, $index) = @ARGV;
die "usage: reachall.pl glibc.roots index.ff.txt\n" unless defined $index;
my %in;
open my $ih, '<', $index or die "$index: $!";
while (<$ih>) { $in{$1} = 1 if /^    (\S(?:.*\S)?):$/ }
close $ih;
my (@names, %seen);
open my $rh, '<', $roots or die "$roots: $!";
while (<$rh>) {
    chomp;
    next if $_ eq '' || $_ eq 'main' || $seen{$_}++;
    my $n = $in{$_} ? $_ : $in{"$_'"} ? "$_'" : next;
    push @names, $n;
}
close $rh;
print "license\n  GPL-3.0-only\n  Copyright (C) 2026 Nico Verrijdt\n",
    "  This file is part of ttp. It is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 3 of the License.\n",
    "  It comes with no warranty. See the file LICENSE for the full text.\n";
print "comment\n  made by reachall.pl: reachall0 ... take the address of each of the ", scalar @names, " roots of glibc in ff, main calls them, so that ttpc compiles all of it\n";
# (a node has at most 255 children: 48 roots a function r0, r1 ..., main
# calls each)
my $per = 48;
my @fns;
for (my $i = 0; $i < @names; $i += $per) { push @fns, [ @names[$i .. ($i + $per - 1 < $#names ? $i + $per - 1 : $#names)] ] }
die "reachall: ", scalar @fns, " functions of roots, more than a page holds\n" if @fns > 240;
print "include\n  glibc\n";
for my $k (0 .. $#fns) {
    print "reachall$k:\n  long\n  n:\n    long\n    0\n";
    print "  n\n  +=\n  cast\n    long\n  $_\n  & address\n" for @{ $fns[$k] };
    print "  return\n    n\n";
}
print "main:\n  int\n";
print "  reachall$_\n" for 0 .. $#fns;
print "  return\n    0\n";

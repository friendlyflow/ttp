#!/usr/bin/env perl
# decls.pl — every name ttpc takes itself (the words of cc_kw, the operators
# of cc_ops, the types of cc_tynames in ttpc.ff, the C++ words its patches
# take by name, cc_cxxwords, and license, str_license, which ttpc takes as
# a comment) must be declared on the
# shared page (shared.ff.txt), as a function with its parameters, even when
# it does nothing (comment: ...:), so that an editor can offer a call of it.
#
#   perl decls.pl shared.ff.txt ttpc.ff
#
# A host tool (core Perl only), not part of ttpc.
use strict;
use warnings;
use FindBin;
use lib $FindBin::Bin;
use FF qw(kids read_ff read_txt);

die "usage: decls.pl <shared.ff.txt> <ttpc.ff>\n" unless @ARGV == 2;
my ($txt, $ttpc) = @ARGV;

# the declarations: the shared page's functions, through its layers
open my $h, "<:raw", $txt or die "decls: cannot open $txt: $!\n";
my %decl = map { ($_->{content} =~ /^(.+):$/ ? ($1 => 1) : ()) } map { kids({ content => '', children => [$_] }) } read_txt(do { local $/; <$h> }, $txt);
close $h;

open $h, "<:raw", $ttpc or die "decls: cannot open $ttpc: $!\n";
my $root = read_ff(do { local $/; <$h> });
close $h;

my $bad = 0;
for my $table (qw(cc_kw cc_ops cc_tynames cc_cxxwords str_license)) {
    my ($node) = grep { $_->{content} eq "$table:" } kids($root)
        or die "decls: no $table in $ttpc\n";
    my $bytes = join "", map { $_->{children}[0]{content} } @{ $node->{children} };
    my @words = grep { length } split /\0/, $bytes;
    my @missing = grep { !$decl{$_} } @words;
    print "decls: $table: not declared on the shared page: @missing\n" if @missing;
    $bad ||= @missing;
}
exit 1 if $bad;
print "decls: every word, operator and type ttpc takes is declared on the shared page\n";

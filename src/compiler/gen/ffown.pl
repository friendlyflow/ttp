#!/usr/bin/env perl
# ffown.pl — the log of auto free (lane B-own: the user's own design, an ff
# alternative to Rust's borrow checker: not reference counting but logging
# over the tree). In code written in ff the allocator is the spaced word
# malloc with auto free (calloc, realloc, strdup, strndup, aligned_alloc with
# auto free: aliases of the C library's, beside them); this tool works out
# every use of each such pointer, its other names and its types, where it
# goes (returned, stored, passed on: a chain of owners through the callees),
# puts free / p after its last use, and writes the log as the first child
# header: of the list that declares it (and of each function a chain
# reaches, for its pointer parameters):
#
#   header:
#     of:
#       <the list's sha256, hex: the header is left out of the hash>
#     uses:
#       p:
#         from:    malloc with auto free, a function that returns one, parameter
#         uses:    every use, its place in the list: child indexes from 0, the
#                  header not counted, as a chain of nodes (6 / 0)
#         last:    the last use on each path
#         names:   its other names (q: / T / p, a cast of it, a result into it)
#         types:   the types it is seen as, each in a :, the declared one first
#         to:      where it goes: return, a field (h / name), a callee and its
#                  parameter (keep / s), the pointer a realloc made, unknown / f
#         owner:   who owns it in the end, when a chain stores it
#         free:    where this tool put its frees (each early exit's, the last)
#       q:
#         value:   one log per value when q is given a block again
#
# The free goes after the item that holds the last use (an if / else as a
# whole: the join); an exit before it (return, break, continue, goto out of
# the list) gets a free of its own; a return whose value uses the block
# computes it first into returned value:, of the function's return type. A
# block stored into a field of another auto block is freed just before that
# one; stored anywhere else, or passed to a function this tool cannot see
# (asm, undefined, through a pointer; not one of the shared page's known
# borrowers), it is not freed and a warning says so. A free the header does
# not list, of an auto block, is hand-written: a warning. A run on its own
# output gives the same tree (its frees, temporaries and headers are taken
# out first). The user's choices: memory ff-borrow-idea, the B-own design
# (2026-12-21).
#
# C from c2ff keeps plain malloc: with -c nothing is changed or written, and
# the same log gives warnings: use after free, double free, leak, and the
# leak of p = realloc / p / n when it gives 0 ("possible" where it holds on
# some path only). With -u the tree is written back without what this tool
# put in (headers, frees, returned value:): the code as its author wrote it.
#
#   perl ffown.pl [-c | -u] [-s shared.ff.txt] [-I tree]... tree [out]
#
# tree is .ff or .ff.txt (by its name), out the same (default: tree itself).
# -I reads another tree for the functions the program calls (a library, an
# include: a program's own include / name is read too, from its folder); -s the shared page, for its known borrowers (default: the one
# beside this folder). Warnings go to stderr; the exit status is 0.
use strict;
use warnings;
use FindBin;
use lib $FindBin::Bin;
use FF qw(node read_ff write_ff read_txt write_txt);
use Digest::SHA qw(sha256);
use Scalar::Util qw(refaddr);

# --- options ---------------------------------------------------------------
my ($check, $undoonly, $shared, @inc) = (0, 0, "$FindBin::Bin/../shared.ff.txt");
while (@ARGV && $ARGV[0] =~ /^-/) {
    my $o = shift;
    if ($o eq "-c") { $check = 1 }
    elsif ($o eq "-u") { $undoonly = 1 }
    elsif ($o eq "-s") { $shared = shift }
    elsif ($o eq "-I") { push @inc, shift }
    else { die "usage: ffown.pl [-c | -u] [-s shared.ff.txt] [-I tree]... tree [out]\n" }
}
my ($in, $out) = @ARGV;
die "usage: ffown.pl [-c | -u] [-s shared.ff.txt] [-I tree]... tree [out]\n" unless defined $in && !($check && $undoonly);
$out //= $in;

sub load {
    my ($f) = @_;
    open my $h, "<:raw", $f or die "ffown: cannot open $f: $!\n";
    my $b = do { local $/; <$h> };
    close $h;
    $f =~ /\.txt$/ ? node("", read_txt($b, $f)) : read_ff($b);
}

# --- words -----------------------------------------------------------------
my $AUTO = qr/^(malloc|calloc|realloc|strdup|strndup|aligned_alloc) with auto free$/;
my $PLAIN = qr/^(malloc|calloc|realloc|strdup|strndup|aligned_alloc)$/;
my %BINOP = map { $_ => 1 } qw(= += -= *= /= %= &= |= ^= <<= >>= ? || && | ^ & == != < > <= >= << >> + - * / %);
my %ASSIGN = map { $_ => 1 } qw(= += -= *= /= %= &= |= ^= <<= >>=);
my %POST = map { $_ => 1 } ("++", "--", "* pointer", "& address");
my %PRE = map { $_ => 1 } ("-", "!", "~", "++", "--");
my %TYPEW = map { $_ => 1 } (qw(void char short int long i8 i16 i32 i64 i128 u8 u16 u32 u64 u128 float double float16 bfloat16 float128 va_list type auto),
    "long double", "* pointer", "fs");
my %ATTRL = map { $_ => 1 } ("thread local", "weak", "constructor", "destructor", "base pcs", "avx", "avx512", "packed");
my %ATTRN = map { $_ => 1 } qw(align cleanup section alias with);
my %KEYW = map { $_ => 1 } ("if", "else", "else if", "while", "for", "do while", "switch", "case", "default", "return", "goto",
    "break", "continue", ":", "cast", "sizeof", "alignof", "* pointer", "& address", "array", "vector", "comment", "line", "license",
    "va_start", "va_arg", "va_end", "va_copy", "compile time", "emit", "fail", "number", "items", "weak", "real", "imag", "U", "L", "UL", "LL", "ULL", ".");
my %LOOP = map { $_ => 1 } ("while", "for", "do while");

sub leaf { !@{ $_[0]{children} } }
sub isdecl { $_[0]{content} =~ /^.+:$/ && $_[0]{content} ne ":" && !leaf($_[0]) }

# --- the trees ---------------------------------------------------------------
my $root = load($in);
my @incs = map { load($_) } @inc;
# include path, first on a program page: that tree too (from the folder of the tree)
{
    my $dir = $in =~ m{^(.*)/} ? $1 : ".";
    for my $n (@{ $root->{children} }) {
        next unless $n->{content} eq "include" && @{ $n->{children} } == 1;
        my $f = $n->{children}[0]{content};
        $f = "$dir/$f" unless $f =~ m{^/};
        push @incs, load($f) if -e $f;
    }
}

# known borrowers: the shared page's list
my %BORROW;
if (-e $shared) {
    my $s = load($shared);
    for (FF::kids($s)) { if ($_->{content} eq "known borrowers:") { $BORROW{ $_->{content} } = 1 for @{ $_->{children} } } }
}

my (%fn, %fnof, %asmfn, %typename, %fnptrtype, %field, %global, @progfns);
# the definitions of a page, through its groups and layers
sub scan {
    my ($n, $prog) = @_;
    for my $d (FF::kids($n)) {
        next unless $d->{content} =~ /^(.+):$/ && @{ $d->{children} };
        my $name = $1;
        my @k = @{ $d->{children} };
        my $i = 0;
        $i++ while $i < @k && (($ATTRL{ $k[$i]{content} } && leaf($k[$i])) || ($ATTRN{ $k[$i]{content} } && !leaf($k[$i])));
        next if $i >= @k;
        my $f = $k[$i]{content};
        if ($f eq "struct" || $f eq "union") {
            $typename{$name} = 1;
            for (@k[$i + 1 .. $#k]) { $field{$1} = 1 if $_->{content} =~ /^(.+):$/ }
            next;
        }
        if ($f eq "enum") { $typename{$name} = 1; next }
        if ($f eq "function") { $typename{$name} = 1; $fnptrtype{$name} = 1; next }
        if ($f eq "asm") { $asmfn{$name} = 1; next }
        if (!(grep { !($_->{content} =~ /^.+:$/ && @{ $_->{children} }) && $_->{content} ne "comment" && $_->{content} ne "license" } @k)
            && (grep { $_->{content} =~ /^.+:$/ } @k)) {
            # a group, or a layer 0: (its children definitions, a comment or a license between them)
            scan($d, $prog);
            next;
        }
        next unless $TYPEW{$f} || $f eq "array" || $f eq "vector" || $f =~ /(fract|accum)$/ || $f =~ /^complex /;
        $fn{$name} //= $d;
        $fnof{ refaddr $d } = $name;
        push @progfns, $name if $prog;
    }
}
# types first (a struct may be named after its use), then the functions
sub types { my ($n) = @_; for my $d (FF::kids($n)) { next unless $d->{content} =~ /^(.+):$/ && @{ $d->{children} }; my $c = $d->{children}[0]{content}; $typename{$1} = 1 if $c =~ /^(struct|union|enum|function)$/ } }
types($_) for $root, @incs;

sub istypeword {
    my ($n) = @_;
    return !leaf($n) && ($n->{content} eq "array" || $n->{content} eq "vector") unless leaf($n);
    my $c = $n->{content};
    $TYPEW{$c} || $typename{$c} || $c =~ /(fract|accum)$/ || $c =~ /^complex /;
}
# the end of the type run of kids from i (attributes skipped first)
sub typerun {
    my ($k, $i) = @_;
    $i++ while $i < @$k && (($ATTRL{ $k->[$i]{content} } && leaf($k->[$i])) || ($ATTRN{ $k->[$i]{content} } && !leaf($k->[$i])));
    my $s = $i;
    # (a leaf before * pointer is a type, of another page's too)
    $i++ while $i < @$k && (istypeword($k->[$i]) || (leaf($k->[$i]) && $i + 1 < @$k && $k->[$i + 1]{content} eq "* pointer" && leaf($k->[$i + 1])));
    ($s, $i);
}
sub ispointer { my ($k, $s, $e) = @_; grep { $_->{content} eq "* pointer" } @$k[$s .. $e - 1] }

# a function's parts: (its return type's nodes, its parameters [name, decl], the index of its first statement)
sub fparts {
    my ($f) = @_;
    my $k = $f->{children};
    my ($ts, $te) = typerun($k, 0);
    my @p;
    my $i = $te;
    while ($i < @$k) {
        my $d = $k->[$i];
        if ($d->{content} eq "..." && leaf($d)) { $i++; next }
        last unless isdecl($d);
        my ($s, $e) = typerun($d->{children}, 0);
        last unless $e == @{ $d->{children} } && $e > $s;
        push @p, [$d->{content} =~ s/:$//r, $d];
        $i++;
    }
    ([@$k[$ts .. $te - 1]], \@p, $i);
}

# --- items: runs of siblings the operators join ---------------------------
sub items {
    my ($k, $from) = @_;
    my @it;
    for my $i ($from .. $#$k) {
        my $n = $k->[$i];
        my $c = $n->{content};
        my $join = 0;
        if (@it) {
            my $p = $k->[$i - 1];
            my $pc = $p->{content};
            $join = 1 if leaf($n) && ($BINOP{$c} || $c eq ":") && !($PRE{$c} && $BINOP{$pc} && leaf($p));
            $join = 1 if leaf($n) && $POST{$c} && !($PRE{$c} && $i == $it[-1][0]) && !($c eq "* pointer" && 0);
            $join = 1 if leaf($p) && ($BINOP{$pc} || $pc eq ":" || $pc eq "?");
            $join = 1 if $pc eq "cast" && !leaf($p);
            $join = 1 if leaf($p) && $PRE{$pc} && $i - 1 == $it[-1][0];
            $join = 1 if ($c eq "else" || $c eq "else if") && $k->[ $it[-1][0] ]{content} eq "if";
        }
        if ($join) { $it[-1][1] = $i } else { push @it, [$i, $i] }
    }
    @it;
}

# where the statements of a node start, if it holds a list of them
sub body_start {
    my ($n, $fnnode) = @_;
    my $c = $n->{content};
    my $k = $n->{children};
    return (fparts($n))[2] if $fnnode && $n == $fnnode;
    if ($c eq "if" || $c eq "while" || $c eq "else if") { my @it = items($k, 0); return @it ? $it[0][1] + 1 : 0 }
    if ($c eq "for") { my @it = items($k, 0); return @it >= 3 ? $it[2][1] + 1 : scalar @$k }
    return 0 if $c eq "else" || $c eq ":" || $c eq "do while" || $c eq "default";
    if ($c eq "case") { my @it = items($k, 0); return @it ? $it[0][1] + 1 : 0 }
    if ($c eq "switch") { my @it = items($k, 0); return @it ? $it[0][1] + 1 : 0 }
    return 0 if $c =~ /^.+:$/ && $c ne ":" && !isdecl_typed($n);    # a label
    undef;
}
sub isdecl_typed { my ($n) = @_; my ($s, $e) = typerun($n->{children}, 0); $e > $s }

# --- the tree's parents --------------------------------------------------------
my %parent;
sub parents { my ($n) = @_; for (@{ $n->{children} }) { $parent{ refaddr $_ } = $n; parents($_) } }
sub par { $parent{ refaddr $_[0] } }
sub walk { my ($n, $f) = @_; $f->($n); walk($_, $f) for @{ $n->{children} } }
sub within { my ($x, $top) = @_; while ($x) { return 1 if $x == $top; $x = par($x) } 0 }
sub index_in { my ($p, $n) = @_; my $k = $p->{children}; for (0 .. $#$k) { return $_ if $k->[$_] == $n } -1 }

# --- the old run's work out first: its headers, frees and temporaries ---------
my (%oldfree, $hadheader);
sub pathnode {
    my ($l, @p) = @_;
    my $n = $l;
    for my $i (@p) {
        my @k = @{ $n->{children} };
        shift @k if @k && $k[0]{content} eq "header:";
        return undef if $i !~ /^[0-9]+$/ || $i > $#k;
        $n = $k[$i];
    }
    $n;
}
sub chainpath { my ($n) = @_; my @p; while ($n) { push @p, $n->{content}; $n = $n->{children}[0] } @p }
sub undo {
    my ($n) = @_;
    my $k = $n->{children};
    if (@$k && $k->[0]{content} eq "header:") {
        $hadheader = 1;
        my $h = shift @$k;
        my @fr;
        for my $u (grep { $_->{content} eq "uses:" } @{ $h->{children} }) {
            for my $e (@{ $u->{children} }) {
                for my $v ($e, grep { $_->{content} eq "value:" } @{ $e->{children} }) {
                    for my $f (grep { $_->{content} eq "free:" } @{ $v->{children} }) {
                        for my $p (@{ $f->{children} }) { my $x = pathnode($n, chainpath($p)); push @fr, $x if $x && $x->{content} eq "free" }
                    }
                }
            }
        }
        $oldfree{ refaddr $_ } = 1 for @fr;
    }
    undo($_) for @$k;
}
undo($root) unless $check;
sub unfree {
    my ($n) = @_;
    my $k = $n->{children};
    @$k = grep { !$oldfree{ refaddr $_ } } @$k;
    # returned value: / T / expr, then (frees gone) return / returned value: back to return / expr
    for (my $i = 0; $i < $#$k; $i++) {
        next unless $k->[$i]{content} eq "returned value:" && $k->[$i + 1]{content} eq "return"
            && @{ $k->[$i + 1]{children} } == 1 && $k->[$i + 1]{children}[0]{content} eq "returned value";
        my ($s, $e) = typerun($k->[$i]{children}, 0);
        splice @$k, $i, 2, node("return", @{ $k->[$i]{children} }[$e .. $#{ $k->[$i]{children} }]);
    }
    unfree($_) for @$k;
}
unfree($root) unless $check;
# an include run through ffown itself: read as its author wrote it (its headers would hide its functions' return types)
for my $t (@incs) { undo($t); unfree($t) }
sub output {
    if ($out =~ /\.txt$/) {
        open my $o, ">:raw", "$out.tmp" or die "ffown: cannot write $out: $!\n";
        print $o write_txt(@{ $root->{children} });
        close $o;
    } else {
        open my $o, ">:raw", "$out.tmp" or die "ffown: cannot write $out: $!\n";
        print $o write_ff($root);
        close $o;
    }
    rename "$out.tmp", $out or die "ffown: cannot write $out: $!\n";
}
if ($undoonly) { FF::rehash($root); output(); exit 0 }
scan($root, 1);
scan($_, 0) for @incs;
parents($root);
$parent{ refaddr $_ } = $_ for ();
for my $t (@incs) { parents($t) }

# --- the locals of a function ----------------------------------------------------
my @warn;
sub warnf { push @warn, join "", @_ }

# The function and its scope facts
my (%locals, %fnret);
sub fnlocals {
    my ($f) = @_;
    return $locals{ refaddr $f } if $locals{ refaddr $f };
    my %l;
    my ($rt, $ps) = fparts($f);
    $l{ $_->[0] } = $_->[1] for @$ps;
    walk($f, sub { my ($n) = @_; return if $n == $f; $l{$1} //= $n if isdecl($n) && $n->{content} =~ /^(.+):$/ && isdecl_typed($n) });
    $locals{ refaddr $f } = \%l;
}

# a node standing for a value, through a cast before it or a : around it: the leaf it is, if a name
sub sole {
    my (@n) = @_;
    @n = @n[1 .. $#n] if @n == 2 && $n[0]{content} eq "cast" && !leaf($n[0]);
    return undef unless @n == 1;
    my $x = $n[0];
    return sole(@{ $x->{children} }) if $x->{content} eq ":" && @{ $x->{children} };
    leaf($x) ? $x : undef;
}

# --- the uses of one block --------------------------------------------------------
# A log: the names, the uses (nodes), types, where it goes (to), hand-written frees.
# track(function, list, first item index, name, origin, declared type)
my %summary;      # function name => { index => { kind ... } }
my %reached;      # function name => 1 when a chain reaches it
my %retown;       # function name => 1 if it returns an auto block
sub summary;

sub track {
    my ($f, $l, $from, $name, $origin, $ty0, $stop) = @_;
    my %names = ($name => 1);
    my @types = $ty0 && @$ty0 ? ([@$ty0]) : ();
    my (@uses, @to, @hand, @moved);
    my $loc = fnlocals($f);
    my $k = $l->{children};
    my @region = @$k[$from .. ($stop // $#$k)];
    # the names first: q: / T / (a cast of) p, q / = / p, q: / T / borrower / p (a result that points into it)
    my $more = 1;
    while ($more) {
        $more = 0;
        for my $r (@region) {
            walk($r, sub {
                my ($n) = @_;
                if (isdecl($n) && $n->{content} =~ /^(.+):$/ && !$names{$1}) {
                    my $q = $1;
                    my $kk = $n->{children};
                    my ($s, $e) = typerun($kk, 0);
                    return unless $e > $s && ispointer($kk, $s, $e);
                    my @v = @$kk[$e .. $#$kk];
                    my $x = sole(@v);
                    my $hit = $x && $names{ $x->{content} };
                    if (!$hit && @v == 1 && !leaf($v[0]) && $BORROW{ $v[0]{content} }) {
                        $hit = grep { leaf($_) && $names{ $_->{content} } } @{ $v[0]{children} };
                    }
                    if (!$hit && @v > 1) {    # p / + / n, p / i / & address: a place in it
                        $hit = grep { $names{ $_->{content} } && leaf($_) } @v;
                        $hit ||= grep { !leaf($_) && $names{ $_->{content} } } @v;
                    }
                    if ($hit) { $names{$q} = 1; $more = 1; push @types, [map { $_->{content} } @$kk[$s .. $e - 1]] }
                }
            });
        }
    }
    # every node naming it, and what it does there
    for my $r (@region) {
        walk($r, sub {
            my ($n) = @_;
            my $c = $n->{content};
            return unless $names{$c};
            return if isdecl($n) && 0;
            my $p = par($n);
            return unless $p;
            my $pc = $p->{content};
            # a field of that name, not the pointer
            if ($field{$c} && $p != $l && !$KEYW{$pc} && !$BINOP{$pc} && ($loc->{$pc} || $global{$pc}) && index_in($p, $n) > 0) { return }
            return if $pc eq "sizeof" || $pc eq "alignof";
            return if $pc eq "cast";
            push @uses, $n;
            return unless leaf($n);    # p / i, p / field: a read through it
            my $kk = $p->{children};
            my $i = index_in($p, $n);
            # a cast before it, a : around it: the value is the unit
            my $unit = $n;
            my $up = $p;
            while ($up->{content} eq ":" && @{ $up->{children} } == 1 && par($up)) { $unit = $up; $up = par($up) }
            my $uk = $up->{children};
            my $ui = index_in($up, $unit);
            my $ufirst = $ui > 0 && $uk->[$ui - 1]{content} eq "cast" && !leaf($uk->[$ui - 1]) ? $ui - 1 : $ui;
            if ($ufirst != $ui) { push @types, [map { $_->{content} } @{ $uk->[$ufirst]{children} }] }
            my $after = $ui < $#$uk ? $uk->[$ui + 1] : undef;
            my $upc = $up->{content};
            # its address: whoever gets it can change it
            if ($after && $after->{content} eq "& address" && leaf($after)) { push @to, ["unknown", $n, "& address"]; return }
            # returned
            if ($upc eq "return" && sole(@$uk)) { push @to, ["return", $n]; return }
            # an item of a list: an assignment?
            my $isdecl = $up != $l && !$fnof{ refaddr $up } && isdecl($up) && isdecl_typed($up);
            my $ss = $up == $l || defined body_start($up, $f) ? (body_start($up, $f) // 0) : 0;
            if (!$isdecl) {
                for my $it (items($uk, 0)) {
                    my ($a, $b) = @$it;
                    next unless $ufirst >= $a && $ui <= $b;
                    my ($e) = grep { $ASSIGN{ $uk->[$_]{content} } && leaf($uk->[$_]) } $a .. $b;
                    if (defined $e) {
                        if ($ui > $e) {
                            # p is the value stored
                            if ($ufirst == $e + 1 && $ui == $b) {
                                my @lhs = @$uk[$a .. $e - 1];
                                my $x = sole(@lhs);
                                if ($x && leaf($x) && $loc->{ $x->{content} } && $uk->[$e]{content} eq "=") {
                                    $names{ $x->{content} } = 1 unless $names{ $x->{content} };
                                    return;
                                }
                                push @to, ["store", $n, \@lhs];
                                return;
                            }
                        } elsif ($ui < $e && $ufirst == $a && $ui == $e - 1 && $c eq $name) {
                            # p itself written: moved (p += n), or given another value
                            my $rhs = [@$uk[$e + 1 .. $b]];
                            push @moved, [$n, $uk->[$e]{content}, $rhs];
                            return;
                        }
                    } elsif ($after && ($after->{content} eq "++" || $after->{content} eq "--") && $c eq $name && leaf($after)) {
                        push @moved, [$n, $after->{content}, []];
                        return;
                    } elsif ($ui > 0 && ($uk->[$ui - 1]{content} eq "++" || $uk->[$ui - 1]{content} eq "--") && $ui - 1 == $a && $c eq $name) {
                        push @moved, [$n, $uk->[$ui - 1]{content}, []];
                        return;
                    }
                }
            } else {
                # a declaration's item: q: / T / p with q not a pointer: kept in q
                my ($s, $e) = typerun($uk, 0);
                if ($ufirst == $e && $ui == $#$uk && !ispointer($uk, $s, $e)) { push @to, ["store", $n, [node($upc =~ s/:$//r)]]; return }
                return;
            }
            # an item of a compound literal (: / T / items): kept in that value, which goes where this tool does not follow
            if ($upc eq ":" && $up != $l) {
                my ($cs, $ce) = typerun($uk, 0);
                if ($ce > $cs && $ufirst >= $ce) { push @to, ["unknown", $n, "a compound literal"]; return }
            }
            # an argument of a call
            return if $up == $l || $KEYW{$upc} || $BINOP{$upc} || $isdecl;
            return if $upc eq "syscall";
            if ($loc->{$upc} || $global{$upc}) {
                # a path (an index) or a call through a function pointer
                my $d = $loc->{$upc};
                if ($d && grep { $fnptrtype{ $_->{content} } } @{ $d->{children} }) { push @to, ["unknown", $n, $upc] }
                return;
            }
            my @args = items($uk, 0);
            my ($ai) = grep { $ufirst >= $args[$_][0] && $ui <= $args[$_][1] } 0 .. $#args;
            return unless defined $ai;
            my $whole = $args[$ai][0] == $ufirst && $args[$ai][1] == $ui;
            return unless $whole;
            if ($upc eq "free") { push @hand, $up; return }
            if ($upc =~ $AUTO && $upc =~ /^realloc/ && $ai == 0) { push @to, ["realloc", $n, $up]; return }
            if ($upc =~ $PLAIN && $upc eq "realloc" && $ai == 0) { push @to, ["realloc", $n, $up]; return }
            return if $BORROW{$upc};
            if ($fn{$upc}) {
                $reached{$upc} = 1 unless ($origin // "") eq "x";
                my $s = summary($upc);
                my $ps = $s->{$ai} or return;
                for my $kind (@{ $ps->{to} }) {
                    if ($kind->[0] eq "store" && defined $kind->[3]) { push @to, ["chain", $n, $upc, $ps->{name}, $kind, $up] }
                    elsif ($kind->[0] eq "return") { push @to, ["through", $n, $upc, $ps->{name}, $up] }
                    else { push @to, ["chain", $n, $upc, $ps->{name}, $kind, $up] }
                }
                return;
            }
            push @to, ["unknown", $n, $upc];
        });
    }
    { names => \%names, types => \@types, uses => \@uses, to => \@to, hand => \@hand, moved => \@moved, origin => $origin, name => $name };
}

# What a function does with each pointer parameter: borrow (nothing), return,
# store into a parameter's field (index 3: that parameter's index, 4: the
# path's fields), store elsewhere, pass on to unknown.
sub summary {
    my ($fname) = @_;
    return $summary{$fname} if $summary{$fname};
    $summary{$fname} = {};
    my $f = $fn{$fname};
    my ($rt, $ps, $start) = fparts($f);
    my %s;
    for my $pi (0 .. $#$ps) {
        my ($pn, $pd) = @{ $ps->[$pi] };
        my ($a, $b) = typerun($pd->{children}, 0);
        next unless ispointer($pd->{children}, $a, $b);
        my $log = track($f, $f, $start, $pn, "parameter", [map { $_->{content} } @{ $pd->{children} }[$a .. $b - 1]]);
        my @to;
        for my $t (@{ $log->{to} }) {
            if ($t->[0] eq "store") {
                my $lhs = $t->[2];
                my $x = $lhs->[0];
                my ($qi) = grep { $ps->[$_][0] eq $x->{content} } 0 .. $#$ps;
                push @to, ["store", $x->{content}, [map { $_->{content} } @{ $x->{children} }], $qi];
            } elsif ($t->[0] eq "return") { push @to, ["return"] }
            elsif ($t->[0] eq "chain") {
                my $kind = $t->[4];
                if ($kind->[0] eq "store" && defined $kind->[3]) {
                    # stored by the callee into its parameter's field: map to our argument
                    my $call = $t->[5];
                    my @args = items($call->{children}, 0);
                    my $arg = $call->{children}[ $args[ $kind->[3] ][0] ];
                    my ($qi) = grep { $ps->[$_][0] eq $arg->{content} } 0 .. $#$ps;
                    push @to, ["store", $arg->{content}, $kind->[2], $qi];
                } else { push @to, $kind }
            } elsif ($t->[0] eq "unknown") { push @to, ["unknown", $t->[2]] }
            elsif ($t->[0] eq "realloc") { push @to, ["unknown", "realloc"] }
        }
        # a free of the parameter, or of another name of it, that is also given a value of its own in the
        # function (w_addword's word = strdup, getcwd's dir = malloc): of that block, on its path (not counted)
        my @hand = grep {
            my $x = $_->{children}[0];
            my $own = 0;
            if ($x && leaf($x)) {
                my $xn = $x->{content};
                walk($f, sub {
                    my $kk = $_[0]{children};
                    for my $j (0 .. $#$kk - 2) {
                        next unless leaf($kk->[$j]) && $kk->[$j]{content} eq $xn && $kk->[$j + 1]{content} eq "=" && leaf($kk->[$j + 1]);
                        my $r = $kk->[$j + 2];
                        $own = 1 unless leaf($r) && $log->{names}{ $r->{content} };
                    }
                });
            }
            !$own;
        } @{ $log->{hand} };
        push @to, ["free"] if @hand;
        $s{$pi} = { name => $pn, to => \@to, log => $log };
    }
    $summary{$fname} = \%s;
}

# whether a function returns a block of auto free (its caller owns it)
sub returns_owned {
    my ($fname) = @_;
    return $retown{$fname} if defined $retown{$fname};
    $retown{$fname} = 0;
    my $f = $fn{$fname};
    my $r = 0;
    for my $al (allocations($f)) {
        my $log = track($f, $al->{list}, $al->{from}, $al->{name}, "x", []);
        $r = 1 if grep { $_->[0] eq "return" } @{ $log->{to} };
    }
    $retown{$fname} = $r;
}

# --- the allocations of a function: declarations and assignments --------------
sub allocword {
    my ($n) = @_;
    return undef if leaf($n) && !($fn{ $n->{content} } && 0);
    my $c = $n->{content};
    return $c if $check ? $c =~ $PLAIN : $c =~ $AUTO;
    return $c if !$check && $fn{$c} && returns_owned($c);
    undef;
}
sub allocations {
    my ($f) = @_;
    my @a;
    my ($rt, $ps, $start) = fparts($f);
    my @lists = ([$f, $start]);
    my %seen;
    walk($f, sub { my ($n) = @_; return if $n == $f; my $s = body_start($n, $f); push @lists, [$n, $s] if defined $s && !$seen{ refaddr $n }++ });
    for my $L (@lists) {
        my ($l, $s) = @$L;
        my $k = $l->{children};
        for my $i ($s .. $#$k) {
            my $d = $k->[$i];
            next unless isdecl($d) && $d->{content} =~ /^(.+):$/;
            my $p = $1;
            my $kk = $d->{children};
            my ($ts, $te) = typerun($kk, 0);
            next unless $te > $ts && ispointer($kk, $ts, $te);
            my @v = @$kk[$te .. $#$kk];
            @v = @v[1 .. $#v] if @v > 1 && $v[0]{content} eq "cast";
            my $w = @v == 1 ? allocword($v[0]) : undef;
            my @asg = assignments($f, $l, $i + 1, $p);
            next unless $w || @asg;
            # (no items is zero; a leaf 0 under char, u8 or i8 * pointer is the text "0": : / 0 is zero there)
            my $text = $kk->[$ts]{content} =~ /^(char|u8|i8)$/;
            my $zero = !@v || (@v == 1 && leaf($v[0]) && $v[0]{content} eq "0" && !$text)
                || (@v == 1 && $v[0]{content} eq ":" && @{ $v[0]{children} } == 1 && $v[0]{children}[0]{content} eq "0");
            push @a, { list => $l, from => $i + 1, at => $i, decl => $d, name => $p, word => $w, call => ($w ? $v[0] : undef),
                type => [map { $_->{content} } @$kk[$ts .. $te - 1]], asg => \@asg, zero => $zero };
        }
    }
    @a;
}
# the items p / = / (an allocation) after a declaration of p, in its scope
sub assignments {
    my ($f, $l, $from, $p) = @_;
    my @r;
    my $k = $l->{children};
    my $one = sub {
            my ($n, $j0) = @_;
            my $kk = $n->{children};
            for (my $j = $j0 // 0; $j + 2 <= $#$kk; $j++) {
                next unless $kk->[$j]{content} eq $p && leaf($kk->[$j]) && $kk->[$j + 1]{content} eq "=" && leaf($kk->[$j + 1]);
                my $v = $kk->[$j + 2];
                next if $j > 0 && ($BINOP{ $kk->[$j - 1]{content} } || $kk->[$j - 1]{content} eq "cast");
                my $w = allocword($v);
                push @r, { list => $n, at => $j, node => $kk->[$j], call => $v, word => $w } if $w;
            }
    };
    $one->($l, $from);
    for my $i ($from .. $#$k) { walk($k->[$i], sub { $one->($_[0]) }) }
    @r;
}

# --- where a node stands, the header left out ----------------------------------
sub path_in {
    my ($l, $x) = @_;
    my @p;
    while ($x && $x != $l) {
        my $pp = par($x);
        return () unless $pp;
        my $i = index_in($pp, $x);
        $i-- if $pp->{children}[0]{content} eq "header:" && $i > 0;
        unshift @p, $i;
        $x = $pp;
    }
    return () unless $x;
    @p;
}
sub chain { my @p = @_; return () unless @p; my $n = node(shift @p); my $t = $n; for (@p) { my $m = node($_); push @{ $t->{children} }, $m; $t = $m } $n }

# the item of l (from index s) that holds node x
sub holder_item {
    my ($l, $s, $x) = @_;
    my $k = $l->{children};
    for my $it (items($k, $s)) { for my $i ($it->[0] .. $it->[1]) { return $it if within($x, $k->[$i]) } }
    undef;
}

# the last uses on each path in l from s (before item upto)
sub lastin {
    my ($l, $s, $uses, $upto) = @_;
    my %u = map { refaddr($_) => 1 } @$uses;
    my $k = $l->{children};
    my @it = items($k, $s);
    @it = grep { $_->[1] < $upto } @it if defined $upto;
    for my $it (reverse @it) {
        my @nodes = @$k[$it->[0] .. $it->[1]];
        my @h;
        walk($_, sub { push @h, $_[0] if $u{ refaddr $_[0] } }) for @nodes;
        next unless @h;
        if ($nodes[0]{content} eq "if") {
            my (@r, $open, $conduse);
            $open = $nodes[-1]{content} ne "else";
            for my $b (grep { $_->{content} =~ /^(if|else if|else)$/ } @nodes) {
                my $bs = body_start($b) // 0;
                my @c;
                walk($b->{children}[$_], sub { push @c, $_[0] if $u{ refaddr $_[0] } }) for 0 .. $bs - 1;
                $conduse = 1 if @c;
                my @in = lastin($b, $bs, $uses);
                if (@in) { push @r, @in } elsif (@c) { push @r, $c[-1] } else { $open = 1 }
            }
            push @r, lastin($l, $s, $uses, $it->[0]) if $open && !$conduse;
            return @r;
        }
        if ($LOOP{ $nodes[0]{content} }) {
            my @c;
            my $bs = body_start($nodes[0]) // 0;
            walk($nodes[0]{children}[$_], sub { push @c, $_[0] if $u{ refaddr $_[0] } }) for 0 .. $bs - 1;
            return @c ? ($c[-1]) : ($nodes[0]);
        }
        return ($h[-1]);
    }
    ();
}

# --- injection --------------------------------------------------------------------
my %entries;     # refaddr list => [ entry ... ]
my %listof;      # refaddr list => list node
my %tool;        # refaddr of a free this run put
my %owned;       # "fn/name" => [ [owned name, field nodes] ... ]

sub freenode { my ($what) = @_; my $n = node("free", $what); $tool{ refaddr $n } = 1; $n }
sub insert_before { my ($x, $new) = @_; my $p = par($x); my $i = index_in($p, $x); splice @{ $p->{children} }, $i, 0, $new; $parent{ refaddr $new } = $p; parents($new) }
sub insert_after { my ($x, $new) = @_; my $p = par($x); my $i = index_in($p, $x); splice @{ $p->{children} }, $i + 1, 0, $new; $parent{ refaddr $new } = $p; parents($new) }

# a return whose value uses the block: returned value: / T / expr, then the free, then return / returned value
sub through_temp {
    my ($f, $ret, $free) = @_;
    my ($rt) = fparts($f);
    my $tmp = node("returned value:", (map { node($_->{content}, map { node($_->{content}) } @{ $_->{children} }) } @$rt), @{ $ret->{children} });
    my $r = node("return", node("returned value"));
    my $p = par($ret);
    my $i = index_in($p, $ret);
    splice @{ $p->{children} }, $i, 1, $tmp, $free, $r;
    $parent{ refaddr $_ } = $p for $tmp, $free, $r;
    parents($_) for $tmp, $free, $r;
    $r;
}

# exits before the last use: return, a break or continue out of the list, a goto out of the region
sub exits {
    my ($l, $s, $e, $f) = @_;
    my $k = $l->{children};
    my @x;
    my @region = @$k[$s .. $e];
    for my $r (@region) {
        walk($r, sub {
            my ($n) = @_;
            my $c = $n->{content};
            if ($c eq "return") { push @x, $n; return }
            if ($c eq "break" || $c eq "continue") {
                my $u = par($n);
                while ($u && $u != $l) {
                    return if $LOOP{ $u->{content} } || ($c eq "break" && $u->{content} eq "switch");
                    $u = par($u);
                }
                push @x, $n;
                return;
            }
            if ($c eq "goto" && @{ $n->{children} } == 1 && leaf($n->{children}[0])) {
                my $lab = $n->{children}[0]{content} . ":";
                my $in = 0;
                walk($_, sub { $in = 1 if $_[0]{content} eq $lab && !isdecl_typed($_[0]) }) for @region;
                push @x, $n unless $in;
            }
        });
    }
    @x;
}

# the frees of one value of a block: the exits' and the last one
sub place {
    my ($f, $l, $from, $log, $what, $notret) = @_;
    my @made;
    my $k = $l->{children};
    my @uses = @{ $log->{uses} };
    my @it = items($k, $from);
    my $lastit;
    for my $it (reverse @it) {
        my $hit = 0;
        for my $i ($it->[0] .. $it->[1]) { for my $u (@uses) { $hit = 1, last if within($u, $k->[$i]) } last if $hit }
        if ($hit) { $lastit = $it; last }
    }
    my $endnode = $lastit ? $k->[ $lastit->[1] ] : $k->[ $from - 1 ];
    my $endfirst = $lastit ? $k->[ $lastit->[0] ] : undef;
    # exits up to the last item
    my $e = $lastit ? $lastit->[1] : $from - 1;
    my %names = %{ $log->{names} };
    for my $x (exits($l, $from, $e, $f)) {
        next if $notret && $notret == $x;
        my $usesit = 0;
        walk($x, sub { $usesit = 1 if $names{ $_[0]{content} } });
        my $fr = freenode($what->());
        if ($x->{content} eq "return" && $usesit) { through_temp($f, $x, $fr) } else { insert_before($x, $fr) }
        push @made, $fr;
    }
    my $fr = freenode($what->());
    if ($endfirst && $endfirst->{content} eq "return" && $lastit->[0] == $lastit->[1]) {
        # (it is an exit itself, handled above)
        pop @made if @made && 0;
        return @made;
    }
    insert_after($endnode, $fr);
    push @made, $fr;
    @made;
}

# --- check mode: a walk over each list's items, the block's state ---------------
# state: live, freed, gone (escaped, returned, consumed), null; "maybe" when paths differ
my %ccount;
sub cwarn { my ($fname, $p, $what) = @_; $ccount{$what}++; warnf("$in: $fname: $p: $what") }

sub check_block {
    my ($fname, $f, $a) = @_;
    my $log = track($f, $a->{list}, $a->{from}, $a->{name}, $a->{word}, $a->{type});
    my %names = %{ $log->{names} };
    my %isuse = map { refaddr($_) => 1 } @{ $log->{uses} };
    my %ishand = map { refaddr($_) => 1 } @{ $log->{hand} };
    my %gone = map { refaddr($_->[1]) => 1 } grep { $_->[0] ne "chain" || $_->[4][0] ne "free" } @{ $log->{to} };
    my %chainfree = map { refaddr($_->[1]) => 1 } grep { $_->[0] eq "chain" && $_->[4][0] eq "free" } @{ $log->{to} };
    my %reall = map { refaddr($_->[2]) => 1 } grep { $_->[0] eq "realloc" } @{ $log->{to} };
    my %asgcall = map { refaddr($_->{call}) => 1 } @{ $a->{asg} };
    # p / = / a value not from an allocation and not of the block (p = NULL after free): p no longer holds it
    my %setother;
    for my $m (@{ $log->{moved} }) {
        next unless $m->[1] eq "=";
        my @r = @{ $m->[2] };
        next if @r == 1 && $asgcall{ refaddr $r[0] };
        my $of = 0;
        walk($_, sub { $of = 1 if $names{ $_[0]{content} } }) for @r;
        $setother{ refaddr $m->[0] } = 1 unless $of;
    }
    my $p = $a->{name};
    # the facts of a node, in the order they happen (its children first, then itself)
    my $sw;
    $sw = sub {
        my ($n, $st) = @_;
        my $c = $n->{content};
        return $st if $st->{s} eq "gone" || $st->{s} eq "end";
        if ($ishand{ refaddr $n }) {
            # (free's own argument is not a use)
            if ($st->{s} eq "freed") { cwarn($fname, $p, $st->{m} ? "possible double free" : "double free") }
            elsif ($st->{m}) { cwarn($fname, $p, "possible double free") if $st->{mf} }
            $st->{s} = "freed"; $st->{m} = 0; $st->{mf} = 0; $st->{ml} = 0;
            return $st;
        }
        if ($reall{ refaddr $n }) {
            my $pp = par($n);
            my $i = index_in($pp, $n);
            if ($i >= 2 && $pp->{children}[$i - 1]{content} eq "=" && $names{ $pp->{children}[$i - 2]{content} }) {
                cwarn($fname, $p, "possible leak: realloc's 0 loses the block") if $pp->{children}[$i - 2]{content} eq $p && keys %names == 1;
            }
        }
        $sw->($_, $st) for @{ $n->{children} };
        if ($asgcall{ refaddr $n }) {
            # p / = / malloc ...: p holds a new block from here (the one it held, not freed or given away, is lost)
            if ($st->{s} eq "live" && !$reall{ refaddr $n }) { cwarn($fname, $p, $st->{m} ? "possible leak (given another block)" : "leak (given another block)") }
            elsif ($st->{ml} && !$reall{ refaddr $n }) { cwarn($fname, $p, "possible leak (given another block)") }
            %$st = (s => "live", m => 0, mf => 0, ml => 0);
            return $st;
        }
        if ($setother{ refaddr $n }) {
            # (still holding it, it is lost to this walk: no warning)
            %$st = (s => $st->{s} eq "live" || $st->{ml} ? "gone" : "null", m => 0, mf => 0, ml => 0);
            return $st;
        }
        if ($isuse{ refaddr $n }) {
            if ($st->{s} eq "freed" || $st->{mf}) { cwarn($fname, $p, ($st->{s} eq "freed" && !$st->{m}) ? "use after free" : "possible use after free") }
            if ($gone{ refaddr $n }) { $st->{s} = "gone"; $st->{m} = $st->{mf} = $st->{ml} = 0 }
            if ($chainfree{ refaddr $n }) { $st->{s} = "freed"; $st->{m} = $st->{mf} = $st->{ml} = 0 }
        }
        $st;
    };
    my $copy = sub { my ($s) = @_; return { %$s } };
    my $join = sub {
        my (@s) = grep { $_->{s} ne "end" } @_;
        return { s => "end", m => 0, mf => 0, ml => 0 } unless @s;
        my %k = map { $_->{s} => 1 } @s;
        my $r = { %{ $s[0] } };
        $r->{m} = (keys %k > 1) || grep { $_->{m} } @s;
        $r->{mf} = $r->{m} && grep { $_->{s} eq "freed" || $_->{mf} } @s;
        $r->{ml} = $r->{m} && grep { $_->{s} eq "live" || $_->{ml} } @s;
        $r->{s} = $k{live} ? "live" : $k{freed} ? "freed" : $k{null} ? "null" : "gone";
        $r;
    };
    my $exitcheck = sub {
        my ($st, $what) = @_;
        if ($st->{s} eq "live") { cwarn($fname, $p, $st->{m} ? "possible leak ($what)" : "leak ($what)") }
        elsif ($st->{ml}) { cwarn($fname, $p, "possible leak ($what)") }
    };
    my $lw;
    $lw = sub {
        my ($l, $s, $st, $inloop, $insw) = @_;
        my $k = $l->{children};
        for my $it (items($k, $s)) {
            my @nodes = @$k[$it->[0] .. $it->[1]];
            last if $st->{s} eq "gone" || $st->{s} eq "end";
            my $n0 = $nodes[0];
            # a block (: alone), a label and the statements under it: in their order
            if (@nodes == 1 && !leaf($n0) && ($n0->{content} eq ":" || ($n0->{content} =~ /^.+:$/ && !isdecl_typed($n0)))) {
                $st = $lw->($n0, 0, $st, $inloop, $insw);
                next;
            }
            # switch: each case from the state before it (and the state as it is when no default), joined after it; a break leaves the switch
            if ($n0->{content} eq "switch") {
                my $bs = body_start($n0) // 0;
                $sw->($n0->{children}[$_], $st) for 0 .. $bs - 1;
                my (@outs, $hasdef);
                for my $c (@{ $n0->{children} }[$bs .. $#{ $n0->{children} }]) {
                    next unless $c->{content} eq "case" || $c->{content} eq "default";
                    $hasdef = 1 if $c->{content} eq "default";
                    my $cs = body_start($c) // 0;
                    my $in = $copy->($st);
                    $sw->($c->{children}[$_], $in) for 0 .. $cs - 1;
                    push @outs, $lw->($c, $cs, $in, 0, 1);
                }
                push @outs, $st unless $hasdef;
                $st = $join->(@outs);
                next;
            }
            if ($nodes[0]{content} eq "if") {
                my @outs;
                my $hasel = 0;
                my $prevset = 0;
                for my $b (grep { $_->{content} =~ /^(if|else if|else)$/ } @nodes) {
                    my $bs = body_start($b) // 0;
                    my $bst = $copy->($st);
                    $sw->($b->{children}[$_], $bst) for 0 .. $bs - 1;
                    # if / p / == / 0 (or C's (void *) 0, or ! / p): p is 0 in the branch; if / p / != / 0 (or p alone): in its else
                    my @cv = grep { $_->{content} ne "line" } @{ $b->{children} }[0 .. $bs - 1];
                    # (C's __builtin_expect ((long) (p == 0), 0) is cast / long / : / p == 0; (p == 0) is : / p == 0)
                    for (1 .. 4) {
                        if (@cv == 2 && $cv[0]{content} eq "cast" && $cv[1]{content} eq ":") { @cv = @{ $cv[1]{children} } }
                        elsif (@cv == 1 && $cv[0]{content} eq ":") { @cv = @{ $cv[0]{children} } }
                    }
                    my @cn = map { $_->{content} } @cv;
                    my $isnull = sub { my ($x) = @_; return leaf($x) && $x->{content} eq "0" if $x->{content} ne ":";
                        my @l = map { ($_->{content}, map { $_->{content} } @{ $_->{children} }) } @{ $x->{children} }; join(" ", @l) =~ /^(cast void \* pointer )?0$/ };
                    my $nullbr = (@cv == 3 && leaf($cv[0]) && $names{ $cn[0] } && $cn[1] eq "==" && $isnull->($cv[2]))
                        || (@cv == 3 && leaf($cv[2]) && $names{ $cn[2] } && $cn[1] eq "==" && $isnull->($cv[0]))
                        || (@cv == 2 && $cn[0] eq "!" && leaf($cv[1]) && $names{ $cn[1] });
                    my $setbr = (@cv == 3 && leaf($cv[0]) && $names{ $cn[0] } && $cn[1] eq "!=" && $isnull->($cv[2]))
                        || (@cv == 1 && leaf($cv[0]) && $names{ $cn[0] });
                    $nullbr = 1 if $b->{content} eq "else" && $prevset;
                    $prevset = $b->{content} eq "if" && $setbr;
                    $hasel = 1 if $b->{content} eq "else";
                    my $in = $copy->($bst);
                    # (null there, whatever the paths before gave it)
                    if ($nullbr && ($in->{s} eq "live" || $in->{m})) { $in->{s} = "null"; $in->{m} = $in->{ml} = $in->{mf} = 0 }
                    push @outs, $lw->($b, $bs, $in, $inloop, $insw);
                    $st = $bst;
                }
                push @outs, $st unless $hasel;
                $st = $join->(@outs);
                $st->{s} = "live" if $st->{s} eq "null" && grep { $_->{s} eq "live" } @outs;
                next;
            }
            if ($LOOP{ $nodes[0]{content} }) {
                my $bs = body_start($nodes[0]) // 0;
                my $in = $copy->($st);
                if ($nodes[0]{content} eq "do while") { $in = $lw->($nodes[0], 0, $in, 1) }
                else { $sw->($nodes[0]{children}[$_], $in) for 0 .. $bs - 1; $in = $lw->($nodes[0], $bs, $in, 1) }
                $in->{s} = $in->{s0} // "live" if $in->{s} eq "end" && 0;
                $st = $join->($st, $in);
                next;
            }
            my $c0 = $nodes[0]{content};
            if ($c0 eq "break" && $insw) { last }
            if ($c0 eq "break" || $c0 eq "continue" || $c0 eq "goto") {
                # out of the block's list: its exit; out of a loop inside it, or a goto: that path is left
                $exitcheck->($st, "at a $c0") if !$inloop && $c0 ne "goto";
                $st->{s} = "end";
                last;
            }
            for my $n (@nodes) {
                # exits
                my @ret;
                walk($n, sub { push @ret, $_[0] if $_[0]{content} eq "return" });
                $sw->($n, $st);
                if (@ret && $nodes[0]{content} eq "return") { $exitcheck->($st, "at a return") if $st->{s} ne "gone"; $st->{s} = "end" }
            }
        }
        $st;
    };
    my $end = $lw->($a->{list}, $a->{from}, { s => $a->{word} ? "live" : "null", m => 0, mf => 0, ml => 0 });
    $exitcheck->($end, "at the end of its block") if $end->{s} ne "gone" && $end->{s} ne "end";
}

# --- the run -----------------------------------------------------------------------
if ($check) {
    my $na = 0;
    for my $fname (@progfns) {
        my $f = $fn{$fname};
        for my $a (allocations($f)) { $na++; check_block($fname, $f, $a) }
    }
    print STDERR "ffown: $_\n" for @warn;
    my $tot = 0;
    $tot += $_ for values %ccount;
    printf STDERR "ffown: %s: %d functions, %d blocks of malloc, %d warnings%s\n", $in, scalar @progfns, $na, $tot, join "", map { "; $_ $ccount{$_}" } sort keys %ccount;
    exit 0;
}

my @all;
for my $fname (@progfns) {
    my $f = $fn{$fname};
    for my $a (allocations($f)) { push @all, [$fname, $f, $a] }
}
for my $x (@all) {
    my ($fname, $f, $a) = @$x;
    my $l = $a->{list};
    my $p = $a->{name};
    my $what = sub { node($p) };
    my @values;
    if ($a->{word}) { push @values, { from => $a->{from}, word => $a->{word}, call => $a->{call} } }
    for my $g (@{ $a->{asg} }) { push @values, { asg => $g, word => $g->{word}, call => $g->{call} } }
    if (@{ $a->{asg} } && !$a->{word} && !$a->{zero}) {
        warnf("$fname: $p: given a block of auto free, but it starts as another value: not freed");
        next;
    }
    my $log = track($f, $l, $a->{from}, $p, $a->{word} // $values[0]{word}, $a->{type});
    my %selfre = map { refaddr($_->{asg}{call}) => 1 } grep { $_->{asg} && $_->{asg}{call}{content} =~ /^realloc/ } @values;
    $log->{to} = [grep { !($_->[0] eq "realloc" && $selfre{ refaddr $_->[2] }) } @{ $log->{to} }];
    my @esc = grep { $_->[0] ne "realloc" && $_->[0] ne "through" } @{ $log->{to} };
    my $e = { name => $p, log => $log, list => $l, from => $a->{from}, values => \@values, frees => [], fname => $fname };
    push @{ $entries{ refaddr $l } }, $e;
    $listof{ refaddr $l } = $l;
    warnf("$fname: $p: a free not made by ffown (hand-written): ffown makes none") for @{ $log->{hand} };
    for my $m (@{ $log->{moved} }) {
        my ($n, $op, $rhs) = @$m;
        next if $op eq "=" && @$rhs == 1 && allocword($rhs->[0]);
        warnf("$fname: $p: the pointer itself changes ($p $op): its free needs the block's start: not freed");
        $e->{moved} = 1;
    }
    for my $t (@{ $log->{to} }) {
        if ($t->[0] eq "unknown") { warnf("$fname: $p: goes to $t->[2], which ffown cannot see: not freed") }
        elsif ($t->[0] eq "store") {
            my $x = $t->[2][0];
            if (my ($o) = grep { $_->[2]{name} eq $x->{content} && $_->[0] eq $fname } @all) { push @{ $owned{"$fname/$x->{content}"} }, [$p, $t->[2], $e]; $e->{owner} = $t->[2] }
            else { warnf("$fname: $p: kept in ", join(" ", map { $_->{content} } @{ $t->[2] }), ", which ffown does not own: not freed") }
        } elsif ($t->[0] eq "chain") {
            my $kind = $t->[4];
            if ($kind->[0] eq "store" && defined $kind->[3]) {
                my $call = $t->[5];
                my @args = items($call->{children}, 0);
                my $arg = $call->{children}[ $args[ $kind->[3] ][0] ];
                my $path = [node($arg->{content}, map { node($_) } @{ $kind->[2] })];
                if (grep { $_->[2]{name} eq $arg->{content} && $_->[0] eq $fname } @all) { push @{ $owned{"$fname/$arg->{content}"} }, [$p, $path, $e]; $e->{owner} = $path }
                else { warnf("$fname: $p: $t->[2] keeps it in its $kind->[1]: not freed") }
            } elsif ($kind->[0] eq "free") { warnf("$fname: $p: $t->[2] frees it by hand: not freed again") }
            else { warnf("$fname: $p: $t->[2] keeps it", ($kind->[1] ? " ($kind->[1])" : ""), ": not freed") }
        }
    }
    next if @esc || $e->{moved} || @{ $log->{hand} } || grep { $_->[0] eq "realloc" } @{ $log->{to} };
    # one value: its frees; values again: a free before each new value, then the last
    for my $v (@values) {
        next unless $v->{asg};
        my $g = $v->{asg};
        my $item = $g->{node};
        my $rc = $g->{call};
        my $re = $rc->{content} =~ /^realloc/ && grep { $_->{content} eq $p } @{ $rc->{children} };
        next if $re;
        my $fr = freenode($what->());
        insert_before($item, $fr);
        $v->{free} = $fr;
    }
    $e->{frees} = [place($f, $l, $a->{from}, $log, $what)];
}

# owners free what they own first; an owner that is itself owned gets its frees (before its owner's) first
my %ownerof;
for my $key (keys %owned) { $ownerof{ refaddr $_->[2] } = $key for @{ $owned{$key} } }
my %done;
my $order;
$order = sub {
    my ($key) = @_;
    return if $done{$key}++;
    my ($fname, $on) = split m{/}, $key, 2;
    my ($oe) = grep { $_->{name} eq $on && $_->{fname} eq $fname } map { @$_ } values %entries;
    $order->($ownerof{ refaddr $oe }) if $oe && $ownerof{ refaddr $oe };
    push @{ $done{order} }, $key;
};
$order->($_) for sort keys %owned;
for my $key (@{ $done{order} // [] }) {
    my ($fname, $on) = split m{/}, $key, 2;
    my ($oe) = grep { $_->{name} eq $on && $_->{fname} eq $fname } map { @$_ } values %entries;
    next unless $oe;
    for my $fr (@{ $oe->{frees} }) {
        for my $o (@{ $owned{$key} }) {
            my $pth = $o->[1][0];
            my $f2 = freenode(node($pth->{content}, map { node($_->{content}) } @{ $pth->{children} }));
            insert_before($fr, $f2);
            push @{ $o->[2]{frees} }, $f2;
        }
    }
}

# the callees a chain reaches: their pointer parameters
for my $fname (grep { $reached{$_} } @progfns) {
    my $f = $fn{$fname};
    my ($rt, $ps, $start) = fparts($f);
    my $s = summary($fname);
    my @pe;
    for my $pi (sort { $a <=> $b } keys %$s) {
        my $log = track($f, $f, $start, $s->{$pi}{name}, "parameter", $s->{$pi}{log}{types}[0]);
        push @pe, { name => $s->{$pi}{name}, log => $log, list => $f, from => $start, values => [], frees => [], param => 1 };
    }
    next unless @pe;
    unshift @{ $entries{ refaddr $f } }, @pe;
    $listof{ refaddr $f } = $f;
}

# --- the headers --------------------------------------------------------------------
sub typesnode { my ($t) = @_; my %s; node("types:", map { node(":", map { node($_) } @$_) } grep { !$s{ join "\0", @$_ }++ } @$t) }
sub entry {
    my ($l, $e) = @_;
    my $log = $e->{log};
    my @k;
    my $orig = $log->{origin};
    my @fa;
    if ($e->{values} && @{ $e->{values} } && $e->{values}[0]{call} && $orig =~ /^realloc/) {
        my ($src) = grep { leaf($_) } @{ $e->{values}[0]{call}{children} };
        @fa = (node($src->{content})) if $src;
    }
    my $from = node("from:", node($orig, @fa));
    my @ul = map { chain(path_in($l, $_)) } @{ $log->{uses} };
    my @la = $e->{param} ? map { chain(path_in($l, $_)) } lastin($l, $e->{from}, $log->{uses}) : map { chain(path_in($l, $_)) } lastin($l, $e->{from}, $log->{uses});
    my @nm = grep { $_ ne $e->{name} } sort keys %{ $log->{names} };
    my @to;
    for my $t (@{ $log->{to} }) {
        my ($kind, $at) = @$t;
        if ($kind eq "return") { push @to, node("return") }
        elsif ($kind eq "store") { my $x = $t->[2][0]; push @to, node($x->{content}, map { node($_->{content}) } @{ $x->{children} }) }
        elsif ($kind eq "chain" || $kind eq "through") { push @to, node($t->[2], node($t->[3])) }
        elsif ($kind eq "realloc") {
            my $call = $t->[2];
            my $d = par($call);
            push @to, node($d && $d->{content} =~ /^(.+):$/ ? $1 : $d && index_in($d, $call) >= 2 ? $d->{children}[ index_in($d, $call) - 2 ]{content} : $call->{content});
        } elsif ($kind eq "unknown") { push @to, node("unknown", node($t->[2])) }
    }
    my @fr = map { chain(path_in($l, $_)) } @{ $e->{frees} };
    # given a block again: one log per value; the free before a value ends the one before it, the last
    # value's are the exits' and the last (and, from 0, the free before the first, which a loop reaches)
    my $multi = $e->{values} && grep { $_->{asg} } @{ $e->{values} };
    if ($multi) {
        my @v = @{ $e->{values} };
        for my $i (0 .. $#v) {
            my @vk = (node("from:", node($v[$i]{word})));
            push @vk, node("at:", chain(path_in($l, $v[$i]{asg}{node}))) if $v[$i]{asg};
            my @f = $i < $#v ? grep { defined } $v[$i + 1]{free} : (@{ $e->{frees} }, grep { defined } $v[0]{asg} ? $v[0]{free} : ());
            push @vk, node("free:", map { chain(path_in($l, $_)) } @f) if @f;
            $v[$i]{node} = node("value:", @vk);
        }
    }
    push @k, $from unless $multi;
    push @k, node("uses:", @ul) if @ul;
    push @k, node("last:", @la) if @la;
    push @k, node("names:", map { node($_) } @nm) if @nm;
    push @k, typesnode($log->{types}) if @{ $log->{types} };
    push @k, node("to:", @to) if @to;
    push @k, node("owner:", node($e->{owner}[0]{content}, map { node($_->{content}) } @{ $e->{owner}[0]{children} })) if $e->{owner};
    if ($multi) { push @k, map { $_->{node} } @{ $e->{values} } }
    else { push @k, node("free:", @fr) if @fr }
    node("$e->{name}:", @k);
}
# the headers, then their of: (the list's hash, which leaves headers out)
# (every list's log made before any header goes in: a list's items, and the if / else's in it, as its author has them)
my @hdrs;
for my $key (keys %entries) {
    my $l = $listof{$key};
    my @ents = map { entry($l, $_) } @{ $entries{$key} };
    push @hdrs, [$l, node("header:", node("of:", node("0" x 64)), node("uses:", @ents))];
}
unshift @{ $_->[0]{children} }, $_->[1] for @hdrs;
FF::rehash($root);
for (@hdrs) { my ($l, $h) = @$_; $h->{children}[0]{children}[0]{content} = unpack "H*", $l->{hash} }

output();
print STDERR "ffown: $in: $_\n" for @warn;

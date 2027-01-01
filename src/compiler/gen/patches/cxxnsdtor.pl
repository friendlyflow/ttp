# cxxnsdtor.pl: a base's constructor or destructor of a class in a namespace, called by name (lane A-cxx,
# batch 4, a fault found 2027-01-01 with RTTI's runtime unit, whose __cxxabiv1:: classes' destructors call
# their bases'), after cxxvdtor.pl. A derived class's constructor and destructor call its base's as N::K / .
# and ~N::K / . (cxbbare, cxmbare): cxbmore read the name's :: as a qualified method's (class N, method K:
# ttpc: cannot compile: N::K; class ~N: unknown name: ~N::K), and cxmfind ~N::K as a call naming its class
# (cxv_step, no vtable). While cxbbare calls a base's (cxv_dir) cxbmore now walks the bases at once, as for
# K / .; and a name with ~ first is a destructor's, never qualified (that is N::K::~N::K): cxmfind takes it
# as the plain ~K's.
# Tests: src/cxx tests/m1/nsdtor (ff-check on 4 targets).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
sub at {
    my ($fn, $src, $new) = @_;
    my ($from, $to) = find(\$t, $fn);
    my $e = substr($t, $from, $to - $from);
    my @hit;
    for my $n (4, 6, 8, 10, 12, 14, 16) {
        my $a = asm($n, $src);
        my $c = () = $e =~ /^\Q$a\E/mg;
        die "cxxnsdtor: $fn: $src found $c times\n" if $c > 1;
        push @hit, [$n, $a] if $c == 1;
    }
    die "cxxnsdtor: $fn: $src not found once\n" unless @hit == 1;
    my ($n, $a) = @{$hit[0]};
    my $b = asm($n, $new);
    $e =~ s/^\Q$a\E/$b/m;
    substr($t, $from, $to - $from) = $e;
}
# cxbmore: a base's constructor or destructor called by cxbbare (cxv_dir), or a name with ~ first, goes to the
# bases' walk (BM3) at once
at('cxbmore', "ld NODE_content s6 t0\nlbu NODE_content_len s6 t1\nBM1:",
    "ld NODE_content s6 t0\nlbu NODE_content_len s6 t1\nla cxv_dir t2\nld 0 t2 t2\nbnez BM3 t2\nlbu 0 t0 t2\nli 126 t3\nbeq rel:BM3 t3 t2\nBM1:");
# cxmfind: no cxv_step for it (a destructor's call goes through the vtable as ~K's does)
at('cc/cxmfind', "ld NODE_content a1 t1\nlbu NODE_content_len a1 t2\nCXQ1:",
    "ld NODE_content a1 t1\nlbu NODE_content_len a1 t2\nlbu 0 t1 t3\nli 126 t4\nbeq rel:CXQ9 t4 t3\nCXQ1:");
save();

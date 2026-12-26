# cxxdflt.pl: C++'s default arguments as the user chose them (lane A-cxx, Q12's
# (c) and q12b's (1), 2026-12-17), after cxxcast.pl. csema keeps a
# parameter's default in the definition, the word default and the value
# after the parameter's type run, and writes every call's arguments out:
#
#   scale:                      x:
#     int                         int
#     v:                          scale
#       int                         2
#     by:                           10
#       int                         0
#       default
#       10
#     ...
#
# The value is documentation only: what runs is at the call. A declaration
# whose type run is followed by a leaf default is a parameter (isparam,
# through cxdparam), so nparams, fnbody's prologue, a constructor's count
# (cxmlitn) and the ABI's plans count it as one; its value is never read. A
# declaration with a value and no default word (a first local with a value,
# n: / long / 0) keeps its meaning: the end of the parameters. No C tree
# has default after a declaration's type run (C has no variable named
# default), so C's output is byte for byte the same.
# Tests: progs/cdflt (ctest), src/cxx tests/m1/defaults (ff-check).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}

my $p = cfn('cxdparam', "isparam's declaration whose type run (its type a0) ends before its children's end, at the slot a1: a parameter if a leaf default follows its type run (its default's value after it, C++, Q12): a0; else -1", "
    enter2
    mv a0 s4
    ld 0 a1 s5
    lbu NODE_children_len s5 t0
    bnez DP8 t0
    mv s5 a0
    call kwof
    li KW_default t0
    bne rel:DP8 t0 a0
    mv s4 a0
    leave2
DP8:
    li -1 a0
    leave2
", 6);
once(\$t, "\n    2:\n", "\n$p    2:\n", 'cc layer 2');
edit(\$t, 'isparam', "        beq\n          rel\n            L9\n          s5\n          a1\n        L8:\n" => "        beq\n          rel\n            L9\n          s5\n          a1\n" . asm(8, "
    call cxdparam
    j L9
") . "        L8:\n");
save();

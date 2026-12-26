# rtlazy.pl: F-35, the runtime functions ttpc calls by itself for a 128-bit
# integer (u128 / calls libgcc's __udivti3, a conversion __floattidf ...) or
# a float16 or bfloat16 (__extendhfsf2 ...) were never read from a library
# read lazily, though its index lists them: "no definition of the runtime
# function __udivti3". lazyrun looks up only soft-fp's names of cc_sfnames
# (its loop ends at the table's entry long double); the 128-bit integer
# runtime (__floattisf .. __umodti3) and float16's and bfloat16's
# (__extendhfsf2 .. __fixunshfti) come after it. Looking them all up would
# read glibc's libgcc.ff into every program that includes glibc, its
# constructors with it, so (the user's choice, 2026-12-24) lazyref, beside
# ehlazy, calls rtlazy: where the program reaches the word i128 or u128,
# the 128-bit integer runtime's names are looked up as names it reaches;
# where it reaches float16 or bfloat16, float16's and bfloat16's (their
# conversions with i128 among them). A program that reaches none of those
# words reads what it read before. Test: progs/clazyrt (the folder
# progs/clazyrtlib, read lazily, defines __udivti3 and __floattidf).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}

# cc_sfnames' 16-byte entries, as the table holds them, to find the two runs
$t =~ /\n  cc_sfnames:\n((?:    ascii\n      .*\n)+)/ or die "rtlazy: no cc_sfnames\n";
my $bytes = join '', map { s/^      //r =~ s/\\x([0-9a-f]{2})/chr hex $1/ger } grep { /^      / } split /\n/, $1;
die "rtlazy: cc_sfnames is not of 16-byte entries\n" if length($bytes) % 16;
my @e = map { substr($bytes, 16 * $_, 16) =~ s/\0.*//sr } 0 .. length($bytes) / 16 - 1;
my %at; $at{$e[$_]} //= $_ for 0 .. $#e;
my ($ti, $tiend, $hf) = map { $at{$_} // die "rtlazy: no $_ in cc_sfnames\n" } '__floattisf', '__umodti3', '__extendhfsf2';
my ($tin, $hfn) = ($tiend - $ti + 1, @e - $hf);
die "rtlazy: the runs are not as expected ($ti $tin $hf $hfn)\n" unless $hf == $tiend + 1 && $hfn > 0
    && !grep { !/^__/ } @e[$ti .. $#e];

my $f = cfn('rtlazy', "lazyref's name a0 a1 (kept): i128 or u128 reached, the 128-bit integer runtime ttpc calls (cc_sfnames' $tin from __floattisf) is reached too; float16 or bfloat16, float16's and bfloat16's ($hfn from __extendhfsf2) (gen/patches/rtlazy.pl)", "
    enter5
    mv a0 s4
    mv a1 s5
    li 4 t0
    bne rel:R2 t0 s5
    mv s4 a0
    li 4 a1
    la RTI a2
    li 4 a3
    call streq
    bnez R1 a0
    mv s4 a0
    li 4 a1
    la RTU a2
    li 4 a3
    call streq
    beqz R9 a0
R1:
    la cc_sfnames s6
    addi " . 16 * $ti . " s6 s6
    li $tin s7
    j R5
R2:
    mv s4 a0
    mv s5 a1
    la RTF a2
    li 7 a3
    call streq
    bnez R3 a0
    mv s4 a0
    mv s5 a1
    la RTB a2
    li 8 a3
    call streq
    beqz R9 a0
R3:
    la cc_sfnames s6
    addi " . 16 * $hf . " s6 s6
    li $hfn s7
R5:
    beqz R9 s7
    mv s6 a0
    li 0 a1
R6:
    add a1 s6 t0
    lbu 0 t0 t0
    beqz R7 t0
    addi 1 a1 a1
    j R6
R7:
    call lazyref
    addi 16 s6 s6
    addi -1 s7 s7
    j R5
R9:
    mv s4 a0
    mv s5 a1
    leave5
", 4);
$f .= "      RTI:\n        ascii\n          i128\n      RTU:\n        ascii\n          u128\n      RTF:\n        ascii\n          float16\n"
    . "      RTB:\n        ascii\n          bfloat16\n        align\n          4\n";
once(\$t, "\n1:\n  comment\n    the C layer", "\n$f" . "1:\n  comment\n    the C layer", 'page 0 layer');
edit(\$t, 'lazyref', asm(4, "enter1\ncall ehlazy\ncall lazyfind\n") => asm(4, "enter1\ncall ehlazy\ncall rtlazy\ncall lazyfind\n"));
save();

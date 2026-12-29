# cxxbase.pl: C++'s single inheritance as the user chose it (M2 Q18, "b,
# L1" of 2026-12-20): a class names its base after its kind, the base's
# members are its own, and ttpc finds them.
#
#   Square:
#     struct
#     base
#       Shape
#     mark:
#       char
#
# Layout (fields): the base subobject first, at 0; the fields after it
# go on at the base's data size (its fields' end before the padding at its
# end: Itanium's dsize, a base that is not POD for layout), or after its
# whole size where csema writes the word whole (base / whole / A1: a POD
# base keeps its padding). An empty base takes no bytes. fields gives the
# data size too (a3, its walk's end in bytes).
#
# Names: a field the class does not have is its base's (fields: after the
# class's own fields, the base's, at the same offset: the base is at 0), and
# so on up a chain; a method the class does not have is its base's
# (cxmfind: S::name, else the base's B::name), so this / get, q / get / .,
# and in a constructor or destructor the base's own, Shape / i (Shape::Shape
# on this) and ~Shape / . (Shape::~Shape), are calls of the base's methods
# with the object's address. A member named by its class, Shape::area, is
# the page's function of that name (cfind). The address of a derived
# object is its base's (offset 0): an upcast is written without a cast.
#
# By value: the C ABI's walks over a struct's fields (rvfl, hfa0, x64eb) take
# the base as a field of its type at its offset, and a base not trivial for
# calls makes its class so (cxmnontriv): as g++ passes them.
#
# Without a base node (C, and every class of M1) nothing is new.
# Tests: progs/cbase (ctest), src/cxx tests/m1/bases (ff-check).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . join('', map { ' ' x ($ind + 4) . "$_\n" } split /\n/, $text);
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
# $new put before (after, or in place of) the instructions $src in
# function $fn: they are there once, at one level
sub at {
    my ($fn, $src, $new, $where) = @_;
    my ($from, $to) = find(\$t, $fn);
    my $e = substr($t, $from, $to - $from);
    my @hit;
    for my $n (4, 6, 8, 10, 12, 14, 16) {
        my $a = asm($n, $src);
        my $c = () = $e =~ /^\Q$a\E/mg;
        die "cxxbase: $fn: $src found $c times\n" if $c > 1;
        push @hit, [$n, $a] if $c == 1;
    }
    die "cxxbase: $fn: $src not found once\n" unless @hit == 1;
    my ($n, $a) = @{$hit[0]};
    my $b = asm($n, $new);
    my $r = $where eq 'before' ? "$b$a" : $where eq 'after' ? "$a$b" : $b;
    $e =~ s/^\Q$a\E/$r/m;
    substr($t, $from, $to - $from) = $e;
}

# the words (cc_cxxwords: declared on the shared page, make decls)
once(\$t, "constexpr\\x00fields\\x00\\x00\n", "constexpr\\x00fields\\x00base\\x00whole\\x00\\x00\n", 'cc_cxxwords');

my $p = cfn('cxbis', "1 if the struct's child a0 is its base: the leaf base with children (base / Shape)", "
    enter1
    mv a0 s4
    li 0 a0
    lbu NODE_children_len s4 t0
    beqz BI9 t0
    lbu NODE_content_len s4 t0
    li 4 t1
    bne rel:BI9 t1 t0
    ld NODE_content s4 a0
    li 4 a1
    la cxb_s a2
    li 4 a3
    call streq
BI9:
    leave1
", 6)
. cfn('cxbtype', "the base type of the struct node a0 (its child base / Shape, base / whole / A1), 0 if none; a1 1 where whole", "
    enter5
    mv a0 s4
    lbu NODE_children_len s4 s5
    ld NODE_children s4 s6
    addi 8 s6 s6
    addi -1 s5 s5
BT1:
    li 0 a0
    li 0 a1
    beqz BT9 s5
    ld 0 s6 a0
    call cxbis
    bnez BT2 a0
    addi 8 s6 s6
    addi -1 s5 s5
    j BT1
BT2:
    ld 0 s6 t0
    ld NODE_children t0 s4
    lbu NODE_children_len t0 t1
    slli 3 t1 t1
    add t1 s4 s5
    li 0 s7
    ld 0 s4 a0
    lbu NODE_children_len a0 t0
    bnez BT3 t0
    lbu NODE_content_len a0 t0
    li 5 t1
    bne rel:BT3 t1 t0
    ld NODE_content a0 a0
    li 5 a1
    la cxb_s a2
    addi 4 a2 a2
    li 5 a3
    call streq
    beqz BT3 a0
    addi 8 s4 s4
    li 1 s7
BT3:
    mv s4 a0
    mv s5 a1
    call typerun
    bgez BT4 a0
    li 0 a0
BT4:
    mv s7 a1
BT9:
    leave5
", 6)
. cfn('cxbfind', "fields' name a1 (a2 bytes) that the struct node a0 has not: its base's (fields of the base's node, at its offset there: the base is at 0); a2 0 where it has no base, a1 is 0 (an index), or the base has none of that name", "
    enter3
    mv a1 s5
    mv a2 s6
    li 0 a2
    beqz BF9 s5
    call cxbtype
    li 0 a2
    beqz BF9 a0
    ld TY_base a0 a0
    mv s5 a1
    mv s6 a2
    call fields
BF9:
    leave3
", 6)
. cfn('cxbmore', "cxmfind's answer a0 for the name node a2 in the struct type a1: where 0, a method by its class or a base's (Shape::area, B::f on a B),\nnot a constructor or destructor (W::W int, W::~W: ttpc's temporaries call them with their address) nor a static; else the base's method of the name (up the chain)", "
    enter5
    mv a0 s4
    mv a1 s5
    mv a2 s6
    bnez BM9 s4
    ld NODE_content s6 t0
    lbu NODE_content_len s6 t1
BM1:
    li 2 t2
    bltu rel:BM3 t2 t1
    lbu 0 t0 t3
    lbu 1 t0 t4
    addi 1 t0 t0
    addi -1 t1 t1
    li 58 t5
    bne rel:BM1 t5 t3
    bne rel:BM1 t5 t4
    ld NODE_content s6 t1
    addi -1 t0 t0
    neg t1 t2
    add t2 t0 s7
    ld NODE_content s6 t1
    add t1 s7 t2
    lbu 2 t2 t3
    li 126 t4
    beq rel:BM9 t4 t3
    lbu NODE_content_len s6 t1
    neg s7 t5
    add t5 t1 t1
    addi -2 t1 s8
    bltu rel:BMQ s7 s8
    ld NODE_content s6 a2
    add a2 s7 a0
    addi 2 a0 a0
    mv s7 a1
    mv s7 a3
    call streq
    beqz BMQ a0
    beq rel:BM9 s7 s8
    ld NODE_content s6 t1
    add t1 s7 t1
    add t1 s7 t1
    lbu 2 t1 t3
    li 32 t4
    beq rel:BM9 t4 t3
BMQ:
    mv s5 a0
    j BM4C
BM4:
    ld TY_base s8 a0
    call cxbtype
    li 0 s4
    beqz BM9 a0
BM4C:
    mv a0 s8
    ld TY_base a0 t0
    lbu NODE_content_len t0 t1
    addi -1 t1 t1
    bne rel:BM4 s7 t1
    ld NODE_content s6 a0
    mv s7 a1
    ld NODE_content t0 a2
    mv s7 a3
    call streq
    beqz BM4 a0
    ld NODE_content s6 a0
    lbu NODE_content_len s6 a1
    mv s6 a2
    call cfind
    mv a0 s4
    beqz BM9 s4
    ld NODE_children s4 s7
    lbu NODE_children_len s4 s8
BM5:
    beqz BM6 s8
    ld 0 s7 a0
    addi 8 s7 s7
    addi -1 s8 s8
    lbu NODE_content_len a0 t1
    li 5 t2
    bne rel:BM5 t2 t1
    ld NODE_content a0 a0
    lbu 4 a0 t1
    li 58 t2
    bne rel:BM5 t2 t1
    li 4 a1
    la cxb_s a2
    addi 9 a2 a2
    li 4 a3
    call streq
    beqz BM5 a0
    mv s4 a0
    j BM9
BM6:
    li 0 s4
    j BM9
BM3:
    ld TY_base s5 a0
    call cxbtype
    li 0 s4
    beqz BM9 a0
    mv s6 a1
    call cxmfind
    mv a0 s4
BM9:
    mv s4 a0
    leave5
", 6);
$p .= cfn('cxbbare', "a node a0 in a method that calls its class's base's constructor or destructor (Shape / i, Shape' / 2, ~Shape / .): cxmbare's call of it on this (a1 as cxmbare's), before the name is read as its class's (a literal); 0 for any other node", "
    enter5
    mv a0 s4
    mv a1 s5
    la cxm_this t0
    ld 0 t0 a0
    beqz BBZ a0
    li 4 a1
    call vfind
    beqz BBZ a0
    ld VAR_name a0 t0
    la cxm_this t1
    ld 0 t1 t1
    bne rel:BBZ t1 t0
    ld VAR_type a0 a0
    call tbase
    mv a0 s6
    call isstruct
    beqz BBZ a0
    ld TY_base s6 a0
    call cxbtype
    beqz BBZ a0
    ld TY_base a0 t0
    ld NODE_content t0 a2
    lbu NODE_content_len t0 a3
    addi -1 a3 a3
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    lbu 0 a0 t1
    li 126 t2
    bne rel:BB2 t2 t1
    addi 1 a0 a0
    addi -1 a1 a1
BB2:
    beqz BB3 a1
    add a1 a0 t1
    lbu -1 t1 t1
    li 39 t2
    bne rel:BB3 t2 t1
    addi -1 a1 a1
    j BB2
BB3:
    bne rel:BBZ a3 a1
    call streq
    beqz BBZ a0
    mv s4 a0
    mv s5 a1
    call cxmbare
    leave5
BBZ:
    li 0 a0
    leave5
", 6);
$p .= cfn('cxbsz', "the base type a0 of the struct node a0 (0 if none) and a1 the bytes it takes in the class: its data size, or its whole size where whole (as fields lays it out)", "
    enter2
    call cxbtype
    beqz BZ9 a0
    mv a0 s4
    bnez BZW a1
    ld TY_base a0 a0
    li 0 a1
    li -1 a2
    call fields
    mv a3 a1
    mv s4 a0
    leave2
BZW:
    call tsize
    mv a0 a1
    mv s4 a0
    leave2
BZ9:
    li 0 a1
    leave2
", 6);
my $data = "      cxb_s:\n        ascii\n          basewholethis\n      align\n        8\n";
once(\$t, "\n      cxmfind:\n", "\n$p$data      cxmfind:\n", 'cc cxmfind');

# fields: the base laid out first (LB), not an item of its own; a name the class has not is its base's (cxbfind, at
# the walk's end); the data size in a3
at('cc/fields', "ld 0 s8 t0\nlbu NODE_children_len t0 t1\nbeqz L7 t1\nld NODE_children t0 a0\nslli 3 t1 t1\nadd t1 a0 a1\nsd 72 a1 sp",
    "ld 0 s8 a0\ncall cxbis\nbnez LB a0\n", 'before');
at('cc/fields', "addi 7 s9 a0\nsrli 3 a0 a0\nadd s10 a0 a0", "mv s4 a0\nmv s5 a1\nmv s6 a2\ncall cxbfind\nbnez L9 a2\naddi 7 s9 a3\nsrli 3 a3 a3\n", 'before');
{
    my ($from, $to) = find(\$t, 'cc/fields');
    my $e = substr($t, $from, $to - $from);
    my $lb = asm(8, "
LB:
    mv s4 a0
    call cxbtype
    beqz L7 a0
    sd 72 a0 sp
    bnez LBW a1
    ld TY_base a0 a0
    li 0 a1
    li -1 a2
    call fields
    mv a3 a0
    j LBS
LBW:
    call tsize
LBS:
    slli 3 a0 s9
    ld 72 sp a0
    call talign
    ble LBA s10 a0
    mv a0 s10
LBA:
    addi 8 s8 s8
    addi -1 s7 s7
    j L1
");
    my $c = () = $e =~ /^        L9:\n/mg;
    die "cxxbase: fields: L9 found $c times\n" unless $c == 1;
    $e =~ s/^(        L9:\n)/$lb$1/m;
    substr($t, $from, $to - $from) = $e;
}
# cxmfind: a method the struct has not, its base's; a name with ::, the page's
at('cc/cxmfind', "MF7:\naddi 256 sp sp\nleave3", "MF7:\naddi 256 sp sp\nmv s4 a1\nmv s5 a2\ncall cxbmore\nleave3", 'replace');
# primary: a base's constructor's or destructor's call, before its name is read as its class's
at('cc/primary', "mv s4 a0\ncall dotted\nbltz L81 a0", "mv s4 a0\nli 1 a1\ncall cxbbare\nbnez L9 a0\n", 'before');
# the C ABI's walks over a struct's fields (riscv64's flattening rvfl, aarch64's and arm's HFA hfa0, x86_64's
# eightbytes x64eb) and the Itanium test of a class not trivial for calls (cxmnontriv): the base a field of its type
# at its offset, taking its bytes in the class (an empty base none: no field)
for my $w (['cc/rvfl', "LF:\nbeqz L9 s8\nld 0 s7 s10", 'FLB', "LAR:\nld TY_count s4 s8", 'rvfl'],
           ['cc/x64eb', "LF:\nbeqz L9 s8\nld 0 s7 s10", 'XEB', "LA:\nld TY_count s4 s8", 'x64eb']) {
    my ($fn, $hook, $l, $before, $self) = @$w;
    at($fn, $hook, "$hook\nmv s10 a0\ncall cxbis\nbnez $l a0", 'replace');
    at($fn, $before, "$l:
ld TY_base s4 a0
call cxbsz
beqz LN a0
beqz LN a1
mv a0 s6
call talign
addi -1 a0 t0
add t0 s9 s9
neg a0 t0
and t0 s9 s9
add s9 s5 a1
mv s6 a0
call $self
ld TY_base s4 a0
call cxbsz
add a1 s9 s9
j LN
$before", 'replace');
}
at('cc/hfa0', "LF:\nbeqz LE s7\nld 0 s6 s10", "LF:\nbeqz LE s7\nld 0 s6 s10\nmv s10 a0\ncall cxbis\nbnez HFB a0", 'replace');
at('cc/hfa0', "LA:\nld TY_count s4 s5", "HFB:
mv s5 a0
call cxbsz
beqz LN a0
beqz LN a1
call hfa
beqz L0 a0
beqz LG s8
bne rel:L0 s8 a0
j LG
LA:
ld TY_count s4 s5", 'replace');
at('cc/cxmnontriv', "NTF:\nbeqz NT0 s8\nld 0 s7 s10", "NTF:\nbeqz NT0 s8\nld 0 s7 s10\nmv s10 a0\ncall cxbis\nbnez NTB a0", 'replace');
at('cc/cxmnontriv', "NT9:\nli 1 a0\nleave8", "NTB:
ld TY_base s4 a0
call cxbsz
beqz NTN a0
call cxmnontriv
bnez NT9 a0
j NTN
NT9:
li 1 a0
leave8", 'replace');
save();

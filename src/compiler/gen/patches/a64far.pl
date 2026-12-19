# a64far.pl: an aarch64 call of more than 255 arguments whose stack
# arguments reach past what a load or store off sp holds (manyargs3.pl
# stopped it "not yet": the scaled imm12 of ldr/str, 32760 bytes, add's
# 4095). Such a call is far (a64_far 1): each primitive a64p emits for
# it goes through a64q, which gives each offset off sp a base of its own
# (x9 = SP + k for what is read, x10 = SP + k for what is written, x17
# for the call through a pointer: L and X are set only after the
# arguments, x17 is callp's own; k the offset's multiple of 4096 below
# it, cc_a64_base9, cc_a64_base10, cc_a64_base17) and the primitive's
# form off them (cc_a64_<name>g: sp read as x9, sp written as x10; callp's
# as x17). A call that compiled before compiles as before. Test:
# progs/cmanyargs3, cmanyargs4 (10000 arguments) on aarch64.
#
# Run on ttpc.ff, and with T=macros/aarch64.ff.txt (the new forms), then
# make refresh.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my @one = qw(lds ldd ldq ldxw ldsw lddw ldqw ldhw adr);    # one sp, read
my @two = qw(stk stkw stadr);                              # read, then written

if ($tf =~ m{aarch64\.ff\.txt$}) {
    my $add = '';
    my $form = sub {
        my ($name, $new, @regs) = @_;
        my ($s, $e) = find(\$t, $name);
        my $b = substr($t, $s, $e - $s);
        $b =~ s/^  \Q$name\E:\n/  $new:\n/ or die "a64far: $name\n";
        for my $r (@regs) { $b =~ s/^      sp\n/      $r\n/m or die "a64far: $name has too few sp\n" }
        $b =~ /^      sp$/m and die "a64far: $name has more sp\n";
        $add .= $b;
    };
    $form->("cc_a64_$_", "cc_a64_${_}g", 'x9') for @one;
    $form->("cc_a64_$_", "cc_a64_${_}g", 'x9', 'x10') for @two;
    $form->('cc_a64_callp', 'cc_a64_callpg', 'x17');
    $form->('cc_arg', 'cc_a64_argg', 'x9');
    my $base = sub { my $r = shift; "  cc_a64_base" . ($r =~ s/x//r) . ":\n    k\n    movz\n      0\n      bits\n        k\n        48\n        48\n        0\n      $r\n    movk\n      1\n      bits\n        k\n        32\n        48\n        0\n      $r\n    add.ext\n      $r\n      3\n      0\n      sp\n      $r\n" };
    my ($s, $e) = find(\$t, 'cc_a64_callp');
    substr($t, $e, 0) = "  comment\n    A call whose stack arguments are past what ldr and str off SP hold (a64far.pl): cc_a64_base9 k, cc_a64_base10 k, cc_a64_base17 k: x9, x10, x17 = SP + k;\n"
        . "    cc_a64_ldsg r s ... cc_a64_stadrg c d, cc_a64_argg i off: as cc_a64_lds ..., cc_arg, what is read at x9 + s, what is written at x10 + d; cc_a64_callpg off: as cc_a64_callp, the address at x17 + off.\n"
        . $base->('x9') . $base->('x10') . $base->('x17') . $add;
    save();
    exit;
}

# a64call: where manyargs3.pl stopped, far
edit(\$t, 'a64call',
    asm(8, "L5Z:\nla msg_a64stack a1\nli msg_a64stack_len a2\nli 0 a4\nj die_name\n") => asm(8, "L5Z:\nla a64_far t0\nli 1 t1\nsd 0 t1 t0\n"),
    asm(10, "la a64n_callp a0\ncall seq\n") => asm(10, "la a64n_callp a0\nla a64_far t0\nld 0 t0 t0\nbnez LC2 t0\ncall seq\n"),
    asm(8, "LD:\n") => asm(8, "LD:\nla a64_far t0\nsd 0 zero t0\n"));
{
    my ($s, $e) = find(\$t, 'a64call');
    substr($t, $e, 0) = asm(8, "LC2:\nmv a1 a2\nli 1 a1\ncall a64p\nj LD\n");
}
# a64p: in far, a64q
{
    my ($s, $e) = find(\$t, 'a64p');
    my $b = substr($t, $s, $e - $s);
    $b =~ s/^(      a64p:\n)/$1 . asm(8, "la a64_far t0\nld 0 t0 t0\nbnez AQ t0\n")/e or die "a64far: a64p\n";
    $b .= asm(8, "AQ:\nj a64q\n");
    # a64q: a64p's a0 (the primitive) a1 (its count) a2 a3 a4, each offset off sp given its base, emitted by prim
    $b .= fn('a64q', "
    enter5
    la a64q_args t0
    sd 0 a2 t0
    sd 8 a3 t0
    sd 16 a4 t0
    la cc_names t0
    addi 30 t0 t0
    bne rel:Q0 t0 a0
    la a64n_arg a0
Q0:
    mv a0 s4
    mv a1 s5
    la a64_farmap t1
Q1:
    ld 0 t1 t2
    beqz Q8 t2
    beq rel:Q2 t2 a0
    addi 48 t1 t1
    j Q1
Q2:
    ld 8 t1 s4
    ld 16 t1 s6
    ld 24 t1 s7
    ld 32 t1 s8
    bltz Q3 s6
    la a64q_args t0
    slli 3 s6 t2
    add t2 t0 t2
    ld 0 t2 t3
    li32 -4096 t4
    and t4 t3 a2
    sub a2 t3 t3
    sd 0 t3 t2
    mv s7 a0
    li 1 a1
    li 0 a5
    call prim
Q3:
    bltz Q4 s8
    la a64q_args t0
    slli 3 s8 t2
    add t2 t0 t2
    ld 0 t2 t3
    li32 -4096 t4
    and t4 t3 a2
    sub a2 t3 t3
    sd 0 t3 t2
    la a64n_base10 a0
    li 1 a1
    li 0 a5
    call prim
Q4:
    mv s4 a0
Q8:
    mv s5 a1
    la a64q_args t0
    ld 0 t0 a2
    ld 8 t0 a3
    ld 16 t0 a4
    li 0 a5
    call prim
    leave5
", 6);
    substr($t, $s, $e - $s) = $b;
}

sub esc { my $s = shift; $s =~ s/([^\x21-\x7e])/sprintf '\\x%02x', ord $1/ge; $s }
my $h = '';
for my $n ('arg', (map { "${_}g" } @one, @two, 'callp', 'arg'), 'base9', 'base10', 'base17') {
    my $b = $n eq 'arg' ? "cc_arg\0" : "cc_a64_$n\0"; $b .= "\0" x (-length($b) % 8);
    $h .= "      a64n_$n:\n        ascii\n          " . esc($b) . "\n";
}
# the far map: the primitive, its form, the index (0..2 of a2..a4) of the offset read and the base it is read off,
# the index of the offset written (-1 none; its base x10)
$h .= "      a64_farmap:\n";
my @map = ((map { [$_, "${_}g", 1, 'base9', -1] } grep { $_ ne 'adr' } @one), ['adr', 'adrg', 1, 'base9', -1],
    (map { [$_, "${_}g", 0, 'base9', 1] } @two), ['callp', 'callpg', 0, 'base17', -1], ['arg', 'argg', 1, 'base9', -1]);
for (@map) {
    my ($n, $f, $r, $rb, $w) = @$_;
    $h .= "        dword\n          a64n_$n\n        dword\n          a64n_$f\n        dword\n          $r\n        dword\n          a64n_$rb\n        dword\n          $w\n        dword\n          0\n";
}
$h .= "        dword\n          0\n";
{
    my ($from, $to) = find(\$t, 'cc/4');
    substr($t, $to, 0) = $h;
}
once(\$t, "  rv_far:\n    reserve\n      8\n", "  rv_far:\n    reserve\n      8\n  a64_far:\n    reserve\n      8\n  a64q_args:\n    reserve\n      24\n", 'rv_far');
save();

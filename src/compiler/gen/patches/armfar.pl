# armfar.pl: an arm call of more than 255 arguments (manyargs3.pl stopped
# it "not yet" where its stack arguments reach past ldr's 4095 bytes off
# sp; vldr holds 1020). Such a call is far (arm_far 1): while its
# arguments are placed and it is called, prim hands each primitive to
# armq, which gives the offsets off sp of those that place arguments a
# base of their own: lr = SP + k for what is read (a pushed value, the
# address called through), r1 = SP + k for what is written (a stack
# argument: r1 is given its argument after the stack's), k the offset's
# multiple of 256 below it (cc_arm_basel, cc_arm_base1), and the
# primitive's form off them (cc_arm_<name>g). Calls of 255 or fewer
# arguments compile as before. Test: progs/cmanyargs3, cmanyargs4 (10000
# arguments) on arm.
#
# Run on ttpc.ff, and with T=macros/arm.ff.txt (the new forms), then make
# refresh.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# the primitive (its ttpc label, its macro), the form's base registers by the order of sp in it
my @forms = (
    ['arg',   'cc_arg',    'lr'],
    ['argw',  'cc_arg_w',  'lr'],
    ['argfw', 'cc_arg_fw', 'lr'],
    ['argdw', 'cc_arg_dw', 'lr'],
    ['argd',  'cc_arg_d',  'lr'],
    ['argf',  'cc_arg_f',  'lr'],
    ['argdr', 'cc_arg_dr', 'lr'],
    ['stkw',  'cc_stk_w',  'lr', 'r1'],
    ['stkd',  'cc_stk_d',  'lr', 'r1', 'r1'],
    ['stsp',  'cc_stsp',   'r1'],
    ['callp', 'cc_callp',  'lr'],
);
# the index (0..2 of a2..a4) of the offset read off lr, of the offset written off r1 (-1 none)
my %idx = (arg => [1, -1], argw => [1, -1], argfw => [1, -1], argdw => [1, -1], argd => [1, -1], argf => [1, -1],
    argdr => [1, -1], stkw => [0, 1], stkd => [0, 1], stsp => [-1, 0], callp => [0, -1]);

if ($tf =~ m{arm\.ff\.txt$}) {
    my $add = '';
    for (@forms) {
        my ($n, $m, @regs) = @$_;
        my ($s, $e) = find(\$t, $m);
        my $b = substr($t, $s, $e - $s);
        $b =~ s/^  \Q$m\E:\n/  cc_arm_${n}g:\n/ or die "armfar: $m\n";
        for my $r (@regs) { $b =~ s/^      sp\n/      $r\n/m or die "armfar: $m has too few sp\n" }
        $b =~ /^      sp$/m and die "armfar: $m has more sp\n";
        $add .= $b;
    }
    my $base = sub { my ($n, $r) = @_; "  cc_arm_base$n:\n    k\n    movw\n      lo16\n        k\n      $r\n    movt\n      hi16\n        k\n      $r\n    add\n      $r\n      sp\n      $r\n" };
    my ($s, $e) = find(\$t, 'cc_alloca');
    substr($t, $s, 0) = "  comment\n    A call of more than 255 arguments (armfar.pl): cc_arm_basel k, cc_arm_base1 k: lr, r1 = SP + k;\n"
        . "    cc_arm_argg i off ... cc_arm_callpg off: as cc_arg ... cc_callp, what is read at lr + off, what is written at r1 + d.\n"
        . $base->('l', 'lr') . $base->('1', 'r1') . $add;
    save();
    exit;
}

# abicall: past 255 arguments, far (in place of manyargs3.pl's "not yet"); near again after the call
edit(\$t, 'abicall',
    asm(10, "slli 2 s11 t2\nadd s10 t2 t2\nli32 4095 t3\nbge rel:L4A t2 t3\nla msg_armstack a1\nli msg_armstack_len a2\nli 0 a4\nj die_name\n")
        => asm(10, "la arm_far t3\nli 1 t2\nsd 0 t2 t3\n"),
    asm(8, "L13:\n") => asm(8, "L13:\nla arm_far t0\nsd 0 zero t0\n"));
# prim: in far, armq
edit(\$t, 'prim', asm(8, "la opt_on t0\nld 0 t0 t0\nbnez P1 t0\nj prim0\n")
    => asm(8, "la arm_far t0\nld 0 t0 t0\nbnez AQ t0\nla opt_on t0\nld 0 t0 t0\nbnez P1 t0\nj prim0\n"));
{
    my ($s, $e) = find(\$t, 'prim');
    substr($t, $e, 0) = asm(8, "AQ:\nj armq\n");
}
{
    my ($s, $e) = find(\$t, 'prim');
    # armq: prim's a0 (the primitive) a1 (its count) a2 a3 a4 a5; one of the map's given its bases and its form, another as it is
    # (prim near: arm_far 0 while armq calls it)
    substr($t, $e, 0) = fn('armq', "
    enter5
    la arm_far t0
    sd 0 zero t0
    la armq_args t0
    sd 0 a2 t0
    sd 8 a3 t0
    sd 16 a4 t0
    sd 24 a5 t0
    la cc_names t0
    addi 30 t0 t0
    bne rel:Q0 t0 a0
    la armn_arg a0
Q0:
    mv a0 s4
    mv a1 s5
    la arm_farmap t1
Q1:
    ld 0 t1 t2
    beqz Q8 t2
    beq rel:Q2 t2 a0
    addi 1 t2 t2
    beq rel:Q2 t2 a0
    addi 32 t1 t1
    j Q1
Q2:
    ld 8 t1 s4
    ld 16 t1 s6
    ld 24 t1 s7
    bltz Q3 s6
    la armq_args t0
    slli 3 s6 t2
    add t2 t0 t2
    ld 0 t2 t3
    andi -256 t3 a2
    sub a2 t3 t3
    sd 0 t3 t2
    la armn_basel a0
    li 1 a1
    li 0 a5
    call prim
Q3:
    bltz Q4 s7
    la armq_args t0
    slli 3 s7 t2
    add t2 t0 t2
    ld 0 t2 t3
    andi -256 t3 a2
    sub a2 t3 t3
    sd 0 t3 t2
    la armn_base1 a0
    li 1 a1
    li 0 a5
    call prim
Q4:
    mv s4 a0
Q8:
    mv s5 a1
    la armq_args t0
    ld 0 t0 a2
    ld 8 t0 a3
    ld 16 t0 a4
    ld 24 t0 a5
    call prim
    la arm_far t0
    li 1 t1
    sd 0 t1 t0
    leave5
", 6);
}

sub esc { my $s = shift; $s =~ s/([^\x21-\x7e])/sprintf '\\x%02x', ord $1/ge; $s }
my $h = '';
for my $n ('arg', (map { "$_->[0]g" } @forms), 'basel', 'base1') {
    my $b = $n eq 'arg' ? "cc_arg\0" : "cc_arm_$n\0"; $b .= "\0" x (-length($b) % 8);
    $h .= "      armn_$n:\n        ascii\n          " . esc($b) . "\n";
}
# the far map: the primitive (its label; a name with its count before it is found at the label + 1), its form,
# the index of the offset read off lr, of the offset written off r1
$h .= "      arm_farmap:\n";
for (@forms) {
    my $n = $_->[0];
    my $l = $n eq 'arg' ? 'armn_arg' : "cc_$n";
    $h .= "        dword\n          $l\n        dword\n          armn_${n}g\n        dword\n          $idx{$n}[0]\n        dword\n          $idx{$n}[1]\n";
}
$h .= "        dword\n          0\n";
{
    my ($from, $to) = find(\$t, 'cc/4');
    substr($t, $to, 0) = $h;
}
once(\$t, "  rv_far:\n    reserve\n      8\n", "  rv_far:\n    reserve\n      8\n  arm_far:\n    reserve\n      8\n  armq_args:\n    reserve\n      32\n", 'rv_far');
save();

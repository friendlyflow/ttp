# cxxcond.pl: a condition's C++ temporaries destroyed right after its value
# is taken (lane A-cxx, after cxxtemp.pl; the master: no silent
# deviation). cxxtemp.pl destroyed an if's, while's, for's, do while's or
# switch's condition temporaries at the statement's end, so they lived
# through its body; now each condition's expr is followed by cxmkeep (the
# exit actions it pushed compiled and dropped there, the value kept), so
# they are destroyed before the jump on it, each round of a loop, and the
# body's exits do not see them. -O compiles no condition of a C++ program
# (a method on the page) as jumps (cjok), so this holds with -O too; a
# condition compiled as jumps with such a temporary would stop ttpc
# (cxmnocond), as && and || of one do (cxmnocj). -O's rotated loops
# (optrot.pl: rwhile, rdowhile, rforloop, where they are) the same way.
# Test: progs/ctemps (if, while, for, do while, switch conditions that make
# a temporary), src/cxx tests/m1/condtemps (ff-check, as g++).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my $msg = 'ttpc: not yet: a temporary with a destructor in a condition that -O compiles as jumps\n';
(my $plain = $msg) =~ s/\\n/\n/; my $mlen = length $plain;
my $hmsg = 'ttpc: conditions nested more than 64 deep\\n';
(my $hplain = $hmsg) =~ s/\\n/\n/; my $hlen = length $hplain;
once(\$t, "\n  opt_on:\n", "\n  cxm_hs:\n    reserve\n      512\n  cxm_hn:\n    reserve\n      8\n  opt_on:\n", 'opt_on');
my $fn = "      cxmnocond:\n        comment\n          a condition compiled as jumps (-O): a temporary with a destructor pushed above height a0 stops ttpc\n"
    . asm(8, "
    la se_top t0
    ld 0 t0 t1
    bgeu rel:ND9 t1 a0
    la cxm_cmsg a1
    li $mlen a2
    j die
ND9:
    ret
") . "      cxmhpush:\n        comment\n          the exit actions' height kept on cxm_hs before a condition (not on ttpc's sp: -O's cond mode keys its records by sp)\n"
    . asm(8, "
    la cxm_hn t0
    ld 0 t0 t1
    li 64 t2
    bgeu rel:HP8 t2 t1
    la se_top t3
    ld 0 t3 t3
    slli 3 t1 t4
    la cxm_hs t5
    add t4 t5 t5
    sd 0 t3 t5
    addi 1 t1 t1
    sd 0 t1 t0
    ret
HP8:
    la cxm_hmsg a1
    li $hlen a2
    j die
") . "      cxmhpop:\n        comment\n          a0 the height cxmhpush kept last, taken off cxm_hs\n"
    . asm(8, "
    la cxm_hn t0
    ld 0 t0 t1
    addi -1 t1 t1
    sd 0 t1 t0
    slli 3 t1 t4
    la cxm_hs t5
    add t4 t5 t5
    ld 0 t5 a0
    ret
") . "      cxmcjck:\n        comment\n          after a condition compiled as jumps: cxmnocond of the height cxmhpush kept, a0 and a1 (expr's) kept\n"
    . asm(8, "
    addi -32 sp sp
    sd 0 ra sp
    sd 8 a0 sp
    sd 16 a1 sp
    call cxmhpop
    call cxmnocond
    ld 16 sp a1
    ld 8 sp a0
    ld 0 sp ra
    addi 32 sp sp
    ret
") . "      cxm_cmsg:\n        ascii\n          $msg\n      cxm_hmsg:\n        ascii\n          $hmsg\n      align\n        8\n";
{
    my ($f, $e) = find(\$t, 'cc/cxmnocj');
    substr($t, $e, 0) = $fn;
}
my ($n_keep, $n_cj) = (0, 0);
# (-O's rotated loops, optrot.pl's rwhile, rdowhile, rforloop: their conditions the same way, where they are)
my @rot = grep { $t =~ /^      $_:\n/m } qw(rwhile rdowhile rforloop);
for my $name (qw(if while dowhile forloop switch), @rot) {
    my ($f, $e) = find(\$t, "cc/$name");
    my $b = substr($t, $f, $e - $f);
    $b =~ s{^( +)li\n +1\n +a0\n +call\n +expr\n(?=((?: .*\n){8}))}{
        my ($ind, $next) = ($1, $2);
        my $w = join ' ', map { s/^\s+//r } split /\n/, $next;
        my $i = length $ind;
        my $push = asm($i, "call cxmhpush\n");
        my $call = "$ind" . "li\n$ind  1\n$ind  a0\n$ind" . "call\n$ind  expr\n";
        if ($w =~ /^ld 0 sp a0/) { $call }
        elsif ($w =~ /^mv a0 s7 j|^mv s8 a1|^la ccs t0 ld CC_brk t0 a1|^mv s4 a1 call cjalias/) { $n_cj++; $push . $call . asm($i, "call cxmcjck\n") }
        else { $n_keep++; $push . $call . asm($i, "call cxmhpop\ncall cxmkeep\n") }
    }gme;
    substr($t, $f, $e - $f) = $b;
}
die "cxxcond: $n_keep conditions kept and $n_cj as jumps, not " . (5 + @rot) . " and " . (4 + @rot) . "\n" unless $n_keep == 5 + @rot && $n_cj == 4 + @rot;
# a C++ program's conditions are not compiled as jumps (cjok 0 where a method is on the page): exact, as above
edit(\$t, 'cc/cjok', "        la\n          opt_on\n          t0\n" => asm(8, "
    la cxm_this t1
    ld 0 t1 t1
    li 0 a0
    bnez CK9 t1
") . "        la\n          opt_on\n          t0\n");
save();

# optspt.pl: -O, what sp is kept by target (lane S4), after optds.pl;
# run on ttpc.ff (in src/compiler: it reads macros/<target>.ff.txt).
#
#   optsync.pl's list of the primitives that leave sp as it is (opt_spht,
#   made again by optrf.pl and optrd.pl) was one for all four targets: a
#   macro that touches sp on one target forgot sp on all (x86_64's cc_shl,
#   cc_rem, cc_div push and pop rcx and rdx; arm's 64-bit cc_rem calls a
#   helper), so riscv64 set sp again after i % 2 (x86_64 too). Now each
#   name of the list has a byte before it (opt_spnm), a bit by target
#   (1 << targ_abi: arm 1, aarch64 2, x86_64 3, riscv64 4) where it keeps
#   sp, and a macro whose pushes and pops are the same registers (x86_64's
#   pushq rcx ... popq rcx) keeps it too: sp is what it was after it.
#   prim0 takes a name in the list only where its target's bit is set.
#
# The decisions depend only on the primitives' names and the target, the
# same in both passes. Not inside compile time. Without -O every byte is
# as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my %bit = (arm => 1, aarch64 => 2, x86_64 => 3, riscv64 => 4);
my (%all, %kill, %body, %push);
for my $k (qw(riscv64 x86_64 aarch64 arm)) {
    open my $h, '<', "macros/$k.ff.txt" or die "optspt: macros/$k.ff.txt: $!\n";
    my ($g, $m, $op, @ops);
    my $done = sub {
        if (defined $op) {
            $kill{$m}++ if $op =~ /^(jal|jalr)$/ && ($ops[-1] // '') ne 'zero';
            if ($op =~ /^(push\S*|pop\S*)$/) { push @{ $push{$m}{$op =~ /^push/ ? 'push' : 'pop'} }, join(' ', @ops) }
        }
        $op = undef; @ops = ();
    };
    while (<$h>) {
        if (/^(\S+):$/) { $done->() if defined $m; $g = $1; $m = undef; next }
        if (/^  (\S+):$/) { $done->() if defined $m; $m = "$k $1"; $all{$1}{$k}++ if $g eq 'c' || $g eq 'opt'; next }
        next unless defined $m;
        if (/^( +)(\S+)$/) {
            my ($i, $w) = (length $1, $2);
            if ($i == 4) { $done->(); $op = $w } elsif ($i >= 6) { push @ops, $w }
            $kill{$m}++ if $w =~ /^(sp|rsp|esp|wsp)$/
                || ($i == 4 && $w =~ /^(call\S*|leave|enter|ret|retr|bl|blr|blx|svc|ecall|syscall|stm\S*|ldm\S*)$/);
            push @{ $body{$m} }, $w;
        }
    }
    $done->() if defined $m;
}
# a bx or br after a return address made from pc (arm's cc_call_l) is a call: not kept (cc_jv's jump is)
for my $m (keys %body) {
    my @w = @{ $body{$m} };
    $kill{$m}++ if grep({ /^(bx|br)$/ } @w) && grep({ /^(r15|pc)$/ } @w);
}
# pushes and pops: kept where they are the same registers (each push's operands a pop's), else not
for my $m (keys %push) {
    my @a = sort @{ $push{$m}{push} // [] };
    my @b = sort @{ $push{$m}{pop} // [] };
    $kill{$m}++ unless "@a" eq "@b" && @a;
}
for (my $more = 1; $more;) {
    $more = 0;
    for my $m (keys %body) {
        next if $kill{$m};
        my ($k) = split ' ', $m;
        if (grep { $kill{"$k $_"} } @{ $body{$m} }) { $kill{$m}++; $more = 1 }
    }
}
# each name of c and opt with its bits: the targets that have it and keep sp
my %mask;
for my $n (keys %all) {
    my $b = 0;
    for my $k (keys %{ $all{$n} }) { $b |= 1 << $bit{$k} unless $kill{"$k $n"} }
    $mask{$n} = $b if $b;
}
die "optspt: cc_spfp is not a stack pointer macro\n" if $mask{cc_spfp} || $mask{cc_push} || $mask{cc_drop};
die "optspt: cc_ldfp_i64 not kept\n" unless ($mask{cc_ldfp_i64} // 0) == 30;
die "optspt: x86_64's cc_shl not kept\n" unless ($mask{cc_shl} // 0) & 8;
die "optspt: arm's cc_call_l kept\n" if ($mask{cc_call_l} // 0) & 2;
my @keep = sort keys %mask;
# the hash of a name, as prim0 has it: h = h * 31 + byte, now its low 10 bits (1024 slots of two bytes, 7 bits each: text is UTF-8)
sub h { my $h = 0; $h = ($h * 31 + ord) & 0xffffffff for split //, $_[0]; $h & 1023 }
die "optspt: " . scalar(@keep) . " names, past 900\n" if @keep > 900;
my (@slot, $blob, $off) = ((0) x 1024);
$blob = "\\x00"; $off = 1;
for my $n (@keep) {
    my $i = h($n);
    $i = ($i + 1) & 1023 while $slot[$i];
    $slot[$i] = $off + 1;
    $blob .= sprintf("\\x%02x", $mask{$n}) . "$n\\x00"; $off += length($n) + 2;
}
die "optspt: the names are past 16 KiB\n" if $off > 16383;
my $tab = '';
for (my $i = 0; $i < 1024; $i += 30) {
    $tab .= "    ascii\n      " . join('', map { sprintf "\\x%02x\\x%02x", $slot[$_] & 127, $slot[$_] >> 7 } grep { $_ < 1024 } $i .. $i + 29) . "\n";
}
my @nm;
while (length $blob > 200) { $blob =~ s/^(.{180,200}?\\x00)//s or die "optspt: the names' text\n"; push @nm, $1 }
push @nm, $blob if length $blob;
my $nm = join '', map { "    ascii\n      $_\n" } @nm;
$t =~ s/^  opt_spnm:\n.*?^  opt_spht:\n(?:    dword\n      0x[0-9a-f]+\n){128}/  opt_spnm:\n$nm  opt_spht:\n$tab/ms or die "optspt: optsync's table\n";

# ---- prim0: the hash's 10 bits, slots of 7 and 7 bits, and a name found keeps sp only where its target's bit is set
edit(\$t, 'prim0', asm(8, "
    S7:
    andi 511 t1 t1
"), asm(8, "
    S7:
    andi 1023 t1 t1
"), asm(10, "
    lbu 1 t2 t4
    slli 8 t4 t4
"), asm(10, "
    lbu 1 t2 t4
    slli 7 t4 t4
"), asm(10, "
    addi 1 t1 t1
    andi 511 t1 t1
    j S8
"), asm(10, "
    addi 1 t1 t1
    andi 1023 t1 t1
    j S8
"), asm(10, "
    beqz S9 t5
    addi 1 t2 t2
    addi 1 t4 t4
    j SC
"), asm(10, "
    beqz SM t5
    addi 1 t2 t2
    addi 1 t4 t4
    j SC
") . asm(8, "
    SM:
    la opt_spnm t2
    add t3 t2 t2
    lbu -1 t2 t5
    la targ_abi t6
    ld 0 t6 t6
    srl t6 t5 t5
    andi 1 t5 t5
    bnez S9 t5
    la opt_spk t0
    sd 0 zero t0
    j S9
"));
$t =~ s/^(      prim0:\n        comment\n)/$1          with -O a primitive keeps what sp is only where its name's byte in opt_spnm has its target's bit (1 << targ_abi), and x86_64's push and pop of the same registers keep it (optspt.pl)\n/m or die;
print STDERR "optspt: ", scalar(@keep), " names; kept on some targets only: ", join(' ', grep { $mask{$_} != 30 && keys %{ $all{$_} } == 4 } @keep), "\n" if $ENV{OPTSPT_LIST};
save();

# s5gl.pl: a global's address, load and store into and from any register,
# for ttpc -O2's ffopt (lane S5, M2 item 2): macros of the opt: group,
# ffopt's own (kind 7), which no ttpc code calls, so that without -O2
# every byte is as before. Run on macros/<target>.ff.txt (make patch
# P=gen/patches/s5gl.pl T=macros/<target>.ff.txt for riscv64 and aarch64,
# then make refresh).
#
#   cc_gaddr target rd: rd = target, a global's address, as cc_global
#   makes it in V (riscv64 auipc, addi; aarch64 adrp, addi).
#   cc_gld_X target rd (riscv64): rd = the load at target, as cc_load_X
#   reads it.
#   cc_gst_N rs target rt (riscv64): the store of rs's low N bits at
#   target, the address's high part in rt.
#
# riscv64: each load and store in two instructions, auipc and the access
# (pcrel_lo is the auipc's, 4 bytes before it; any address). aarch64: the
# address alone: a load's or store's lo12 is scaled by its size, and a
# global (one placed where it is reached is as aligned as its type; a
# packed field) need not be aligned so; a byte's (ldrb, strb: scaled by 1)
# would do at any address, but T6's tools have none at a global's address
# (12-28: no gain, left out). x86_64 has its rip-relative forms in ffopt
# already; arm, movw and movt (ffopt's own).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my ($k) = $tf =~ m{(?:^|/)(riscv64|aarch64|x86_64|arm)\.ff\.txt$} or die "s5gl: $tf is no target's macros\n";
exit unless $k eq 'riscv64' || $k eq 'aarch64';
die "s5gl: cc_gaddr is there already in $tf\n" if $t =~ /^  cc_gaddr:$/m;

my (%ld, %st, $line);
if ($k eq 'riscv64') {
    %ld = (i8 => 'lb', i16 => 'lh', i32 => 'lw', i64 => 'ld', u8 => 'lbu', u16 => 'lhu', u32 => 'lwu', u64 => 'ld');
    %st = (8 => 'sb', 16 => 'sh', 32 => 'sw', 64 => 'sd');
    $line = "    cc_gaddr target rd, cc_gld_X target rd, cc_gst_N rs target rt (s5gl.pl, -O2's ffopt): rd = target, a global's address (as cc_global target),"
        . " rd = the load at it (as cc_load_X), there the store of rs's low N bits (as cc_str_N, auipc into rt).\n";
} else {
    $line = "    cc_gaddr target rd (s5gl.pl, -O2's ffopt): rd = target, a global's address (as cc_global target: adrp, addi).\n";
}

my $m;
if ($k eq 'riscv64') {
    $m = "  cc_gaddr:\n    target\n    rd\n    auipc\n      pcrel_hi\n        target\n      rd\n    addi\n      pcrel_lo\n        target\n      rd\n      rd\n";
    for my $x (qw(i8 i16 i32 i64 u8 u16 u32 u64)) {
        $m .= "  cc_gld_$x:\n    target\n    rd\n    auipc\n      pcrel_hi\n        target\n      rd\n    $ld{$x}\n      pcrel_lo\n        target\n      rd\n      rd\n";
    }
    for my $n (8, 16, 32, 64) {
        $m .= "  cc_gst_$n:\n    rs\n    target\n    rt\n    auipc\n      pcrel_hi\n        target\n      rt\n    $st{$n}\n      pcrel_lo\n        target\n      rs\n      rt\n";
    }
} else {
    $m = "  cc_gaddr:\n    target\n    rd\n    adrp\n      pagerel\n        target\n      rd\n    addi\n      lo12\n        target\n      rd\n      rd\n";
}
die "s5gl: a comment line past 255 bytes\n" if length($line) - 5 > 255;
$t =~ s/^(opt:\n  comment\n(?:    .*\n)+)/$1$line/m or die "s5gl: no opt: group in $tf\n";
$t =~ s/^(opt:\n(?:  .*\n)+)/$1$m/m or die "s5gl: no opt: group in $tf\n";
save();

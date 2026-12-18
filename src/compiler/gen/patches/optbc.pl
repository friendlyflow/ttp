# optbc.pl: -O, aarch64's conditional jumps in one instruction (lane S4),
# after optrf.pl; run with T=macros/aarch64.ff.txt (then make refresh).
#
#   The jumps of a condition that -O fuses (optcmp.pl's cc_jeq ...
#   cc_jgeu, optimm.pl's cc_jltpi ..., optrf.pl's cc_jltr ...) were the
#   other condition's b.cond over a b: b.hs 8; b target. b.cond reaches
#   +-1 MiB (imm[20:2], range-checked), a function's labels are in it: the
#   macros of the group opt are b.lo target. cc_jz and cc_jnz (without -O
#   too) stay as they are.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

exit unless $tf =~ m{(?:^|/)aarch64\.ff\.txt$};
my %inv = (eq => 'ne', ne => 'eq', hs => 'lo', lo => 'hs', hi => 'ls', ls => 'hi', ge => 'lt', lt => 'ge', gt => 'le', le => 'gt',
    mi => 'pl', pl => 'mi', vs => 'vc', vc => 'vs');
$t =~ /^opt:\n((?:  .*\n|    .*\n)*)/m or die "optbc: no group opt\n";
my ($at, $len) = ($-[1], length $1);
my $g = $1;
my $n = ($g =~ s{^    b\.(\w+)\n      8\n    b\n      rel\n        target\n}{"    b." . ($inv{$1} // die("optbc: b.$1\n")) . "\n      rel\n        target\n"}mge);
die "optbc: $n jumps\n" unless $n >= 50;
substr($t, $at, $len) = $g;
$t =~ s/^(opt:\n  comment\n(?:    .*\n)+)/$1    with -O on aarch64 (optbc.pl) the jumps of a condition are one b.cond to target (+-1 MiB), not the other condition's b.cond over a b.\n/m or die "optbc: opt's comment\n";
save();

# s5sys2.pl: SYS_rt_sigaction on the shared page (lane S5, M1), for ttpc
# -O2 (gen/patches/s5win.pl): the parent ignores SIGPIPE once ffopt runs,
# so that a write to an optimiser that stopped fails (EPIPE) and ttpc says
# so, instead of dying of the signal without a word. Run on
# macros/<target>.ff.txt (make patch P=gen/patches/s5sys2.pl
# T=macros/<target>.ff.txt for each target, then make refresh): after
# s5sys.pl's SYS_dup3, the last of the group linux:, each target's number.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my ($k) = $tf =~ m{(riscv64|x86_64|aarch64|arm)\.ff\.txt$} or die "s5sys2: $tf is no target's macros\n";
my %n = (riscv64 => 134, aarch64 => 134, x86_64 => 13, arm => 174);
$t =~ /^  SYS_dup3:\n    addi\n      \d+\n      zero\n      a0\n/m or die "s5sys2: no SYS_dup3 in $tf\n";
my $at = $+[0];
die "s5sys2: SYS_dup3 is not the last of linux: in $tf\n" unless substr($t, $at) =~ /^\S/;
die "s5sys2: SYS_rt_sigaction is there already in $tf\n" if $t =~ /^  SYS_rt_sigaction:$/m;
substr($t, $at, 0) = "  SYS_rt_sigaction:\n    addi\n      $n{$k}\n      zero\n      a0\n";
save();

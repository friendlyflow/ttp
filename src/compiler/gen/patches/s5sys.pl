# s5sys.pl: SYS_pipe2 and SYS_dup3 on the shared page (lane S5, M0), for
# ttpc -O2's child process (ffopt, gen/patches/s5rec.pl): pipe2 makes its
# two pipes, dup3 puts them on the child's 0 and 1 before execve. Run on
# macros/<target>.ff.txt (make patch P=gen/patches/s5sys.pl
# T=macros/<target>.ff.txt for each target, then make refresh): after
# SYS_wait4, the last of the group linux:, each target's numbers.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my ($k) = $tf =~ m{(riscv64|x86_64|aarch64|arm)\.ff\.txt$} or die "s5sys: $tf is no target's macros\n";
my %n = (riscv64 => [59, 24], aarch64 => [59, 24], x86_64 => [293, 292], arm => [359, 358]);
my ($pipe2, $dup3) = @{ $n{$k} };
$t =~ /^  SYS_wait4:\n    addi\n      \d+\n      zero\n      a0\n/m or die "s5sys: no SYS_wait4 in $tf\n";
my $at = $+[0];
die "s5sys: SYS_wait4 is not the last of linux: in $tf\n" unless substr($t, $at) =~ /^\S/;
die "s5sys: SYS_pipe2 is there already in $tf\n" if $t =~ /^  SYS_pipe2:$/m;
substr($t, $at, 0) = "  SYS_pipe2:\n    addi\n      $pipe2\n      zero\n      a0\n  SYS_dup3:\n    addi\n      $dup3\n      zero\n      a0\n";
save();

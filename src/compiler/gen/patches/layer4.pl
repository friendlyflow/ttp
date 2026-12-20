# layer4.pl: the bss's last layer 3: full (lane S4), after optfa.pl; run on
# ttpc.ff.
#
#   The top's layer 3: (the memory's overflow of 2:) had 249 children after
#   the merge of ports' far forms (rvfar2.pl, a64far.pl, armfar.pl: their
#   variables) with this lane's; check-Ol's optlcheck.pl and optxcheck.pl
#   add 10 more after optc_s, past ff's 255. Its last labels, from eh_stk
#   (the C layer's exceptions and debug tables, then mem_end), go to a new
#   layer 4: after it, in the same order: layers are transparent, every
#   byte of what ttpc makes is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

$t =~ /^3:\n/mg or die "layer4: no layer 3:\n";
my $s = pos $t;
die "layer4: a layer after 3:\n" if substr($t, $s) =~ /^\S/m;
my $rest = substr($t, $s);
$rest =~ /^  eh_stk:\n/m or die "layer4: no eh_stk in 3:\n";
my $at = $s + $-[0];
my $moved = () = substr($t, $at) =~ /^  \S/mg;
my $kept = () = substr($t, $s, $at - $s) =~ /^  \S/mg;
die "layer4: $kept children kept, $moved moved\n" if $kept > 230 || $moved > 200;
substr($t, $at, 0) = "4:\n";
save();

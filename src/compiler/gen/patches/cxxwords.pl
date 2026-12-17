# cxxwords.pl: the C++ words ttpc takes by name (lane A-cxx, 2026-12-17),
# after cxxnew.pl. The C++ patches match their words by name where they
# compile them (this and const in cxxmeth.pl, explicit in cxxexpl.pl,
# implicit, default and delete as marks in cxxmark.pl, new, new array,
# new in, delete and delete array in cxxnew.pl), not through cc_kw; like
# cc_kw's, each must be declared on the shared page (the user's rule of
# 2026-10-16), so this table lists them for make decls (gen/decls.pl and
# tools/decls.ff read it beside cc_kw, cc_ops and cc_tynames). A patch that
# matches another C++ word by name adds it here.
#
# The table is data before the bss, after cc_prec in layer 1 of the root;
# layers 1 and 2 are full, so two children move on each, keeping their
# order (the same layout): msg_tlsbig and msg_tlslate, layer 1's last
# (texts), to the start of layer 2; data_state and data_at, layer 2's last
# (reserves), to the start of layer 3, where the bss goes on.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

once(\$t, "\n  msg_tlsbig:\n    ascii\n      ttpc: a thread local past 2 GiB in the TLS image, with -O:\\x20\n  msg_tlslate:\n    ascii\n      ttpc: a thread local reached only from a thread local's value:\\x20\n2:\n",
    "\n2:\n  msg_tlsbig:\n    ascii\n      ttpc: a thread local past 2 GiB in the TLS image, with -O:\\x20\n  msg_tlslate:\n    ascii\n      ttpc: a thread local reached only from a thread local's value:\\x20\n", 'msg_tls');
once(\$t, "\n  data_state:\n    reserve\n      24\n  data_at:\n    reserve\n      2048\n3:\n", "\n3:\n  data_state:\n    reserve\n      24\n  data_at:\n    reserve\n      2048\n", 'data_at');
my @words = ('this', 'const', 'explicit', 'implicit', 'default', 'delete', 'new', 'new array', 'new in', 'delete array');
my $tab = join('', map { "$_\\x00" } @words) . "\\x00";
once(\$t, "\n  cc_prec:\n    ascii\n      1112345677888899::;;;\n",
    "\n  cc_prec:\n    ascii\n      1112345677888899::;;;\n  comment\n    the C++ words the C++ patches take by name (cxxwords.pl), for make decls: each is declared on the shared page\n  cc_cxxwords:\n    ascii\n      $tab\n", 'cc_prec');
save();

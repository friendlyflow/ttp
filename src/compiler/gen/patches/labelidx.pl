# labelidx.pl: label_entry's index of labels by node holds 786432 of them
# (fault 44's second part, progs4's tmp/manytypes: 70000 struct types and
# a global of each, some 210000 labels with the structs' fields, ran past
# 600 s without a word; 60000 took seconds). place puts each new label
# into a hash of 2^18 slots (32 bytes: node, generation, label) after
# lookcache's header, and stops filling it at 196608 (three quarters
# full); past that label_entry finds every label by walking all of them,
# once per lookup: quadratic. Now the slots are their own room (lbl_slots,
# 2^20 of them, 32 MiB of memory, none of the file) and place fills them
# to 786432. Test: ctime's cmanytypes (gen/mkmanytypes.pl, 70000 types).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

for my $f (qw(place label_entry)) {
    my ($from, $to) = find(\$t, $f);
    my $b = substr($t, $from, $to - $from);
    my $n = ($b =~ s/^( +)li32\n\1  1572928\n\1  t4\n\1add\n\1  t4\n\1  t2\n\1  t2\n\1add\n\1  t0\n\1  t2\n\1  t2\n/$1la\n$1  lbl_slots\n$1  t4\n$1add\n$1  t4\n$1  t2\n$1  t2\n/mg);
    die "labelidx: $f: slots $n times, not 1\n" unless $n == 1;
    $n = ($b =~ s/^( +)262143\n/${1}1048575\n/mg);
    die "labelidx: $f: mask $n times, not 2\n" unless $n == 2;
    if ($f eq 'place') {
        $n = ($b =~ s/^( +)196608\n/${1}786432\n/mg);
        die "labelidx: place: cap $n times, not 1\n" unless $n == 1;
    }
    substr($t, $from, $to - $from) = $b;
}
once(\$t, "  tdefonly:\n    reserve\n      8\n", "  tdefonly:\n    reserve\n      8\n  lbl_slots:\n    reserve\n      33554432\n", 'tdefonly');
save();

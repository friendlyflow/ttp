# cxxvdel.pl: a deleted constructor of a class with virtual functions (lane A-cxx, batch 4, a fault found
# 2027-01-01 with RTTI's std::type_info, whose copy constructor and operator= are = delete), after cxxvirt.pl.
# cxvdyn gave each constructor of a dynamic class its vptr's store (cxvstore), a deleted one too: the store
# went in before its mark delete, so cxmdelm didn't know it any more, and it was compiled as a function
# (ttpc: wrong number of arguments: delete). A member = delete now gets no store: it is no function (cxvdelm:
# cxmdelm's, its access mark private or protected first too, as cxacc drops it only later, in cxmpage).
# Tests: src/cxx tests/m1/vdeleted (ff-check on 4 targets).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
my ($from, $to) = find(\$t, 'cxvdyn');
my $e = substr($t, $from, $to - $from);
my @hit;
for my $n (4, 6, 8, 10, 12, 14, 16) {
    my $a = asm($n, "call cxmstructor\nbeqz VD7 a0");
    my $c = () = $e =~ /^\Q$a\E/mg;
    die "cxxvdel: cxvdyn's store found $c times\n" if $c > 1;
    push @hit, [$n, $a] if $c == 1;
}
die "cxxvdel: cxvdyn's store not found once\n" unless @hit == 1;
my ($n, $a) = @{$hit[0]};
my $b = asm($n, "call cxmstructor\nbeqz VD7 a0\nslli 3 s9 t0\nadd t0 s7 t0\nld 0 t0 a0\ncall cxvdelm\nbnez VD7 a0");
$e =~ s/^\Q$a\E/$b/m;
substr($t, $from, $to - $from) = $e;
my $f = "      cxvdelm:\n        comment\n          1 if the struct's child a0 is a member = delete, its mark delete first under its name or after private or protected (cxacc drops those later), else 0\n"
  . asm(8, "enter1\nmv a0 s4\nlbu NODE_children_len s4 t0\nli 2 t1\nbltu rel:DV8 t1 t0\nld NODE_children s4 t0\nld 0 t0 a0\nla cxa_s a1\nli 7 a2\ncall cxmword\nbnez DV1 a0\nld NODE_children s4 t0\nld 0 t0 a0\nla cxa_s a1\naddi 7 a1 a1\nli 9 a2\ncall cxmword\nbeqz DV8 a0\nDV1:\nld NODE_children s4 t0\nld 8 t0 a0\nlbu NODE_children_len a0 t2\nbnez DV9 t2\nla cxl_s a1\nli 6 a2\ncall cxmword\nleave1\nDV8:\nmv s4 a0\ncall cxmdelm\nleave1\nDV9:\nli 0 a0\nleave1");
once(\$t, "\n      cxmdelm:\n", "\n$f      cxmdelm:\n", 'cxmdelm');
save();

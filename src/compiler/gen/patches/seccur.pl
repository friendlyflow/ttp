# seccur.pl: secnth goes on from where its last call stopped (tst-swscanf,
# tst-vfprintf-mbs-prec: "ttpc: too many types"). secentry and secplace
# walk every global a section may hold, secnth(0), secnth(1), ... up to the
# last of the library's (syms), and secnth read the program's page from its
# first child each time, kind on each: an array's kind reads its type, and
# typerun takes a new record of the types' room for each array (newtype),
# so a program's 20 wide texts (array int N each) took 20 records for each
# of glibc's globals, for each section, and used up the room (3355443
# records). Now secnth keeps a cursor (sec_cur: the page, the number of the
# first global of a child, the child's index, the number asked for): a
# call for a number no smaller than the cursor's, on the same page, starts
# at the cursor's child, and each call sets it where it stopped (past the
# page's children: their count, so the library's are reached directly).
# secnth(0) starts from the first child, so each walk reads the page anew.
# The globals it gives are the same. Test: progs/csecscan.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'secnth', "        ld\n          NODE_children\n          s5\n          s7\n        N1:\n          beqz\n            N5\n            s6\n" => "        ld\n          NODE_children\n          s5\n          s7\n" . asm(8, "
    la sec_cur t0
    sd 24 s4 t0
    beqz N1 s4
    ld 0 t0 t1
    bne rel:N1 t1 s5
    ld 8 t0 t1
    bltu rel:N1 t1 s4
    sub t1 s4 s4
    ld 16 t0 t2
    sub t2 s6 s6
    slli 3 t2 t2
    add t2 s7 s7
") . "        N1:\n          beqz\n            NE\n            s6\n",
"              N3\n            t0\n            s4\n          ld\n            NODE_children\n" => "              N3\n            t0\n            s4\n          call\n            seccur\n          ld\n            NODE_children\n",
"        N6:\n          mv\n            s8\n            a0\n" => "        N6:\n          call\n            seccur\n          mv\n            s8\n            a0\n",
"        N5:\n" => asm(8, "
NE:
    call seccur
    j N5
") . "        N5:\n");
{
    my ($from, $to) = find(\$t, 'secnth');
    my $f = fn('seccur', "
    la sec_cur t0
    sd 0 s5 t0
    ld 24 t0 t1
    sub s4 t1 t1
    sd 8 t1 t0
    lbu NODE_children_len s5 t1
    sub s6 t1 t1
    sd 16 t1 t0
    ret
", 6);
    $f =~ s/^(.*\n)/$1        comment\n          secnth's cursor: the child s6 from the end of the page s5, whose first global is the number asked for less s4\n/;
    substr($t, $to, 0) = $f;
}
once(\$t, "  opt_on:\n", "  sec_cur:\n    reserve\n      32\n  opt_on:\n", 'opt_on');
save();

# optcp.pl: -O, arm's branch on a compare of pairs (lane S4), after
# optlp.pl; run with T=macros/arm.ff.txt (then make refresh), then on
# ttpc.ff.
#
#   On arm an i64 or u64 compare is cc_eq_p ... cc_geu_p: the flags of L
#   and V (cmp of the high words, then of the low ones where they are
#   equal; subs, sbcs for the signed order), then 0 or 1 in r0 (mov, mov
#   on the condition), and the condition's cc_jz tested r0 again (cmp, beq):
#   in headers under qemu that was about 7% of arm's instructions. Stage C
#   (optcmp.pl's optc) held only the compares of words. Now on arm (targ_abi
#   1) it holds a pair's compare as well (its index in optcp_cmp, optc_pp 1:
#   the same states 1..10, cc_not inverts it, cc_bool leaves it), and a
#   condition's cc_jz or cc_jnz after it is cc_j<cond>_p target: the
#   compare's flags and b<cond> (macros/arm.ff.txt, made from cc_<cond>_p:
#   its instructions but the two movs, then the branch on the movs'
#   condition). Anything else emits the compare as it was (optcf, by
#   optc_pp). Stage E (optbj.pl's optecj) takes _p after a compare's
#   condition too, so a pair's jump over a cc_jmp becomes the other
#   condition's jump (opteinv keeps the suffix).
#
# The decisions depend only on the primitives' names and the target, the
# same in both passes. Not inside compile time. Without -O every byte is as
# before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my @cond = qw(eq ne lt ltu gt gtu le leu ge geu);

# ---- the macros (T=macros/arm.ff.txt; the other targets have no pairs)
if ($tf =~ m{macros/} && $tf =~ m{(?:^|/)(\w+)\.ff\.txt$}) {
    exit unless $1 eq 'arm';
    die "optcp: $tf has cc_jlt_p already\n" if $t =~ /^  cc_jlt_p:$/m;
    my %b = (eq => 'beq', ne => 'bne', lt => 'blt', ge => 'bge', lo => 'blo', hs => 'bhs', hi => 'bhi', ls => 'bls');
    my $m = '';
    for my $c (@cond) {
        $t =~ /^  cc_${c}_p:\n((?:    .*\n)+?)    movi\n      0\n      0\n      r0\n    movi\.if\n      cond\.(\w+)\n      0\n      1\n      r0\n(?=  \S)/m
            or die "optcp: cc_${c}_p is not the flags, then mov 0 and mov on a condition\n";
        my ($flags, $k) = ($1, $2);
        $b{$k} or die "optcp: cc_${c}_p: condition $k\n";
        $flags =~ /^    (?:cmp|cmp\.if|subs|sbcs)\n/ or die "optcp: cc_${c}_p: $flags\n";
        $m .= "  cc_j${c}_p:\n    target\n$flags    $b{$k}\n      arel\n        target\n";
    }
    my $c = "    cc_jeq_p ... cc_jgeu_p target (optcp.pl): to target if L <cond> V, pairs, as cc_eq_p ... cc_geu_p and a cc_jnz do (with -O stage C makes a pair's compare and a condition's jump one of them).\n";
    $t =~ s{^(opt:\n  comment\n(?:    .*\n)+)}{$1$c}m or die "optcp: no opt group comment in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$m/m or die "optcp: no opt: group in $tf\n";
    save();
    exit;
}

# (optidx.pl's table optx_tab, the last room of layer 2: what a later patch adds is appended there, at its offset)
sub xtab_add {
    my ($asc) = @_;
    $t =~ /^  optx_tab:\n((?:    ascii\n      .*\n)+)/m or die "no optx_tab (optidx.pl first)\n";
    my ($end, $body) = ($+[1], $1);
    my $off = 0;
    # (a byte each escape of FF.pm's: \\ \n \xNN; \e is none)
    for my $l ($body =~ /^      (.*)$/mg) { next if $l eq '\e'; (my $b = $l) =~ s/\\(?:\\|n|x[0-9a-fA-F]{2})/X/g; $off += length $b }
    substr($t, $end, 0) = $asc;
    $off;
}
# (12 bytes a name: the pair's compares, then their branches)
my $s12 = sub { join '', map { $_ . ('\x00' x (12 - length)) } @_ };
my $cmp = xtab_add("    ascii\n      " . $s12->(map { "cc_${_}_p" } @cond) . $s12->(map { "cc_j${_}_p" } @cond) . "\n");
my $br = $cmp + 120;
my $tab = sub { my ($o, $r) = @_; "la optx_tab $r\nli32 $o t0\nadd t0 $r $r" };

# ---- the variable: after optc_s
once(\$t, "  optc_s:\n    reserve\n      8\n", "  optc_s:\n    reserve\n      8\n  optc_pp:\n    reserve\n      8\n", 'optc_s');

# ---- optc: a pair's compare (arm), before the words'; a word's compare clears optc_pp; the branch by it
edit(\$t, 'optc', asm(8, "
    li 0 s11
    OC1:
"), asm(8, "
    la targ_abi t0
    ld 0 t0 t0
    li 1 t1
    bne rel:OQ9 t1 t0
    li 0 s11
    OQ1:
    li 10 t0
    bge rel:OQ9 t0 s11
    li 12 t1
    mul t1 s11 t1
    @{[ $tab->($cmp, 'a2') ]}
    add t1 a2 a2
    mv s4 a0
    call cstreq
    bnez OQC a0
    addi 1 s11 s11
    j OQ1
    OQC:
    call optcf
    la optc_pp t0
    li 1 t1
    sd 0 t1 t0
    addi 1 s11 s10
    j OCH
    OQ9:
    li 0 s11
    OC1:
"), asm(8, "
    OCC:
    call optcf
    addi 1 s11 s10
"), asm(8, "
    OCC:
    call optcf
    la optc_pp t0
    sd 0 zero t0
    addi 1 s11 s10
"), asm(8, "
    OCB:
    slli 3 t1 t1
    la optc_br s4
    add t1 s4 s4
    OCE0:
"), asm(8, "
    OCB:
    la optc_pp t0
    ld 0 t0 t0
    bnez OQB t0
    slli 3 t1 t1
    la optc_br s4
    add t1 s4 s4
    j OCE0
    OQB:
    li 12 t0
    mul t0 t1 t1
    @{[ $tab->($br, 's4') ]}
    add t1 s4 s4
    OCE0:
"));

# ---- optcf: a pair's compare by its name
edit(\$t, 'optcf', asm(10, "
    addi -1 t1 t1
    slli 3 t1 t1
    la optc_cmp a0
    add t1 a0 a0
") . asm(8, "
    OF2:
"), asm(10, "
    addi -1 t1 t1
    la optc_pp t0
    ld 0 t0 t0
    bnez OQF t0
    slli 3 t1 t1
    la optc_cmp a0
    add t1 a0 a0
    j OF2
") . asm(8, "
    OQF:
    li 12 t0
    mul t0 t1 t1
    @{[ $tab->($cmp, 'a0') ]}
    add t1 a0 a0
    OF2:
"));

# ---- optecj (optbj.pl): _p after a compare's condition too
edit(\$t, 'optecj', asm(8, "
    SA:
    li 114 t1
"), asm(8, "
    SA:
    li 95 t1
    bne rel:SA1 t1 t0
    lbu 1 a1 t0
    li 112 t1
    bne rel:C0 t1 t0
    lbu 2 a1 t0
    bnez C0 t0
    j OK
    SA1:
    li 114 t1
"));

$t =~ s/^(      optc:\n        comment\n)/$1          on arm a pair's compare too (optc_pp 1, optcp.pl): its branch cc_j<cond>_p\n/m or die "optcp: optc's comment\n";
save();

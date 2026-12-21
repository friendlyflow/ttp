# cxxref.pl: C++'s references (lane A-cxx, the user's choices Q4 of
# 2026-12-06: 1a, 2b, 3b, the words & reference and && moved), after
# cxxcond.pl. A reference type is a postfix in a type run, as * pointer
# is: int / & reference is C++'s int &, F / && moved is F &&. Every use
# of a reference and every binding of one is written out (csema writes
# r / * pointer and n / & address), so to ttpc both words make an
# address type (TY_ADDRESS), as * pointer does: its size and alignment
# in parameters, results, fields, locals and globals, and the same code
# (cxrkw, called after kwof where ptrsuf and tskip read a type run's
# postfixes; cxmfix, which puts a method's this: after its type run, by
# cxrptrw). A temporary bound to a declared reference lives as long as
# the reference (Q3): a declaration whose type run holds & reference or
# && moved (cxmrefd) does not end its temporaries at its end (stmt's
# cxmflush); their destructors stay exit actions of its block, destroyed
# where a local of that place would be, newest first (csema writes only
# such declarations whose one temporary is the one bound: C++'s
# lifetime extension). With cxxrefdefs in ttpc.defs.ff (KW_lref 67,
# KW_rref 68, after KW_basepcs; 69 and 70 after avx.pl's KW_avx512):
# run on ttpc.ff, then with T=ttpc.defs.ff. & address after a call of a function whose result is
# in memory (cxrcall, chain) is the address of that result's temporary:
# C++'s F &&h = make (3) is h: / F / && moved / make / 3 / & address.
# Test: progs/crefs (ctest), src/cxx tests/m1/references
# (ff-check, as g++).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# (after avx.pl's avx and avx512, 67 and 68, where it ran: then 69 and 70)
if ($t =~ /^ttpc:\n/m) {
    my ($last, $n) = $t =~ /^  KW_avx512:\n/m ? ('KW_avx512', 68) : ('KW_basepcs', 66);
    once(\$t, "  $last:\n    addi\n      $n\n      zero\n      a0\n",
        "  $last:\n    addi\n      $n\n      zero\n      a0\n  KW_lref:\n    addi\n      " . ($n + 1) . "\n      zero\n      a0\n  KW_rref:\n    addi\n      " . ($n + 2) . "\n      zero\n      a0\n", 'KW_basepcs');
    save();
    exit;
}

# the words, after base pcs (and avx.pl's avx, avx512)
my $kw = $t =~ /base pcs\\x00avx\\x00avx512\\x00\\x00\n/ ? "base pcs\\x00avx\\x00avx512\\x00" : "base pcs\\x00";
once(\$t, "      set debug\\x00set optimise\\x00set jobs\\x00$kw\\x00\n",
    "      set debug\\x00set optimise\\x00set jobs\\x00$kw& reference\\x00&& moved\\x00\\x00\n", 'cc_kw');

my $fn = "      cxrkw:\n        comment\n          a0 a word's number (kwof's): & reference and && moved as * pointer (an address type in a type run), any other kept\n"
    . asm(8, "
    li KW_lref t0
    beq rel:RK1 t0 a0
    li KW_rref t0
    bne rel:RK9 t0 a0
RK1:
    li KW_content a0
RK9:
    ret
") . "      cxmrefd:\n        comment\n          a0 a declaration's node: 1 if its type run holds & reference or && moved (a leaf child), else 0\n"
    . asm(8, "
    enter3
    lbu NODE_children_len a0 s4
    ld NODE_children a0 s5
RD1:
    beqz RD8 s4
    ld 0 s5 a0
    addi 8 s5 s5
    addi -1 s4 s4
    lbu NODE_children_len a0 t0
    bnez RD1 t0
    call kwof
    li KW_lref t0
    beq rel:RD7 t0 a0
    li KW_rref t0
    beq rel:RD7 t0 a0
    j RD1
RD7:
    li 1 a0
    leave3
RD8:
    li 0 a0
    leave3
");
$fn .= "      cxrcall:\n        comment\n          a0 the node before an & address: 1 if it is a call of a function whose result is in memory (a struct's), else 0\n"
    . asm(8, "
    enter2
    mv a0 s4
    lbu NODE_children_len s4 t0
    beqz CR8 t0
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    call vfind
    bnez CR8 a0
    la tscan_quiet t0
    li 1 t1
    sd 0 t1 t0
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    mv s4 a2
    call cfind
    la tscan_quiet t0
    sd 0 zero t0
    beqz CR8 a0
    mv a0 s5
    call isdef
    bnez CR8 a0
    mv s5 a0
    call kind
    li 1 t0
    bne rel:CR8 t0 a0
    mv s5 a0
    lbu NODE_children_len a0 t0
    ld NODE_children a0 t1
    slli 3 t0 t0
    add t0 t1 a1
    mv t1 a0
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    call typerun
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
    bltz CR8 a0
    call inmem
    beqz CR8 a0
    li 1 a0
    leave2
CR8:
    li 0 a0
    leave2
");
# (in cxmmeth's group, beside cxmfix, which runs before compiling: its texts)
my $pw = "    cxrptrw:\n      comment\n        1 if the leaf a0 is * pointer, & reference or && moved (a postfix of a type run), else 0\n"
    . asm(6, "
    enter1
    mv a0 s4
    la cxm_s a1
    addi 5 a1 a1
    li 9 a2
    call cxmword
    bnez PW1 a0
    mv s4 a0
    la cxr_s a1
    li 11 a2
    call cxmword
    bnez PW1 a0
    mv s4 a0
    la cxr_s a1
    addi 11 a1 a1
    li 8 a2
    call cxmword
    leave1
PW1:
    li 1 a0
    leave1
");
once(\$t, "\n    cxmfix:\n", "\n" . $pw . "    cxmfix:\n", 'cxmfix');
once(\$t, "\n    cxm_s:\n", "\n    cxr_s:\n      ascii\n        & reference&& moved\n    cxm_s:\n", 'cxm_s');
{
    my ($f, $e) = find(\$t, 'cc/cxmnocond');
    substr($t, $e, 0) = $fn;
}

# ptrsuf and tskip: the postfixes of a type run
my $kw = "          call\n            kwof\n          li\n            KW_fs\n            t0\n";
edit(\$t, 'cc/ptrsuf', $kw => "          call\n            kwof\n          call\n            cxrkw\n          li\n            KW_fs\n            t0\n");
edit(\$t, 'cc/tskip', $kw => "          call\n            kwof\n          call\n            cxrkw\n          li\n            KW_fs\n            t0\n");

# a method's type run, where cxmfix puts this: after it: its postfixes,
# & reference and && moved too (at: / int / & reference / i: ...)
edit(\$t, 'cxmfix', asm(8, "
    mv a0 a0
    la cxm_s a1
    addi 5 a1 a1
    li 9 a2
    call cxmword
    beqz FX3 a0
") => asm(8, "
    call cxrptrw
    beqz FX3 a0
"));
# & address of a call's result in memory (C++'s F &&h = make (3), csema's
# make / 3, then & address): the address of the temporary the call's
# result is in (its destructor an exit action, cxxtemp's), as of a struct
# literal
edit(\$t, 'cc/chain', "        call\n          prefixw\n        li\n          2\n          t0\n        bne\n          rel\n            C2\n          t0\n          a0\n        mv\n          s4\n          a0\n        call\n          oneexpr\n"
    => "        call\n          prefixw\n        li\n          2\n          t0\n        bne\n          rel\n            C2\n          t0\n          a0\n" . asm(8, "
    mv s4 a0
    call cxrcall
    bnez CR a0
") . "        mv\n          s4\n          a0\n        call\n          oneexpr\n");
edit(\$t, 'cc/chain', "        C3:\n" => asm(8, "
CR:
    mv s4 a0
    call primary
    li 1 s5
    j C1
") . "        C3:\n");
# a declaration of a reference keeps its temporaries to its block's end
edit(\$t, 'cc/stmt', asm(8, "
L2:
    call next
    la se_top t0
    ld 0 t0 s5
    call decl
    mv s5 a0
    call cxmflush
    mv s4 a0
    call secl
    j L9
") => asm(8, "
L2:
    call next
    la se_top t0
    ld 0 t0 s5
    call decl
    mv s4 a0
    call cxmrefd
    bnez L2R a0
    mv s5 a0
    call cxmflush
L2R:
    mv s4 a0
    call secl
    j L9
"));
save();

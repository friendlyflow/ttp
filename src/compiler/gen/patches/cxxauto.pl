# cxxauto.pl: C++'s auto and constexpr as the user chose them (lane A-cxx,
# Q17's "1b 2a 3b 4a", 2026-12-19), after cxxnest.pl. (2a, static_assert,
# and 4a, if constexpr, leave nothing in the tree: csema's.)
#
# (1b) auto is a word where the type is; ttpc finds the type from the value:
#
#   total:                    twice:
#     long                      auto
#     ...                       v:
#     s:                          int
#       auto                    return
#       L                         v
#       0                         *
#                                 2
#
# A local's (decl, through cxudrun in place of typerun): the value after
# auto compiled for its type only, as _Generic's x (cxutry: the state put
# back), an array's or a function's the address; then the local is declared
# with that type and its value compiled as for a type written. One value,
# none stops. A function's result (fnbody, cxufnin): its first return gives
# the type, each other return the same type or ttpc stops; none, void. The
# type of each auto (by its node) goes into cxu_tab, which lives through the
# passes: typerun meets auto (cxatype, in place of type) where something
# needs the type before its value is compiled (a call of the function
# before its body, the room of a function's locals): the table's type; in
# the first pass one not in it yet is long for now and the first pass runs
# again (tls_redo, tlsredo.pl's), so the passes that count know every auto;
# one still unknown then (a global's or a parameter's auto) stops. Only
# a definition's auto is a type (P1's cxumark notes each: name: whose
# first child after its marks is the leaf auto); a text auto (cast /
# char / * pointer / auto, csema's own "auto") stays a text.
#
# (3b) a mark constexpr first under the name of a variable, function or
# method (after the access mark and static): P1 (cxkwalk, first in
# cxmmeth) drops it (the leaves before it move up one), and notes the
# definition (cxk_tab). declare notes a local's (cxk_vf), and a write to a
# name that is a constexpr local or global (=, op=, ++, --) stops. csema
# has worked out every constant C++ needs (N: / constexpr / int / 9).
#
# C has no leaf auto or constexpr, so C's output is byte for byte the same.
# Tests: progs/cauto, cautofail1..3, cconstfail1 (ctest), src/cxx tests/m1
# autos, constexprs (ff-check).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
# $new put before (after, or in place of) the instructions $src in
# function $fn: they are there once, at one level
sub at {
    my ($fn, $src, $new, $where) = @_;
    my ($from, $to) = find(\$t, $fn);
    my $e = substr($t, $from, $to - $from);
    my @hit;
    for my $n (4, 6, 8, 10, 12, 14, 16) {
        my $a = asm($n, $src);
        my $c = () = $e =~ /^\Q$a\E/mg;
        die "cxxauto: $fn: $src found $c times\n" if $c > 1;
        push @hit, [$n, $a] if $c == 1;
    }
    die "cxxauto: $fn: $src not found once\n" unless @hit == 1;
    my ($n, $a) = @{ $hit[0] };
    my $ins = asm($n, $new);
    my $rep = $where eq 'before' ? $ins . $a : $where eq 'after' ? $a . $ins : $ins;
    $e =~ s/^\Q$a\E/$rep/m;
    substr($t, $from, $to - $from) = $e;
}

# ---- the words, the messages, the tables -------------------------------------
my $words = 'auto';
my @msgs = (['nauto', 'ttpc: auto with no type known for it (a global\'s or a parameter\'s auto, or a function\'s result that no compiled return gives)\n'],
    ['aone', 'ttpc: auto takes its type from one value, in\x20'],
    ['adiff', 'ttpc: returns of different types in a function whose result is auto:\x20'],
    ['atab', 'ttpc: more than 6000 autos, in\x20'],
    ['adeep', 'ttpc: functions inside functions over 64 deep:\x20'],
    ['kwrite', 'ttpc: a write to the constexpr\x20']);
my (%off, %len);
my $o = length $words;
my $data = "      cxu_s:\n        ascii\n          $words\n";
for my $m (@msgs) {
    (my $plain = $m->[1]) =~ s/\\x20/ /g; $plain =~ s/\\n/\n/g;
    $off{$m->[0]} = $o; $len{$m->[0]} = length $plain; $o += length $plain;
    $data .= "        ascii\n          $m->[1]\n";
}
$data .= "      align\n        8\n";
# (P1's, in cxmmeth: the words and its message)
my $kwords = 'constexprprivateprotectedstaticautoimplicitdefaultexplicitconst';
my $ktab = 'ttpc: more than 16384 constexpr marks:\x20';
my $kdata = "    cxk_s:\n      ascii\n        $kwords\n      ascii\n        $ktab\n    align\n      8\n";
my $kmsg = "ld NODE_content s4 a3\nlbu NODE_content_len s4 a4\nla cxk_s a1\naddi 63 a1 a1\nli 39 a2\ncall die_name\n";
sub msg { my ($m, $node) = @_; "mv $node a0\nld NODE_content a0 a3\nlbu NODE_content_len a0 a4\nadd a4 a3 t0\nlbu -1 t0 t0\naddi -58 t0 t0\nseqz t0 t0\nsub t0 a4 a4\nla cxu_s a1\naddi $off{$m} a1 a1\nli $len{$m} a2\ncall die_name\n" }
once(\$t, "\n  opt_on:\n", "\n  cxu_n:\n    reserve\n      8\n  cxu_tab:\n    reserve\n      131072\n  cxu_fs:\n    reserve\n      1056\n  cxk_n:\n    reserve\n      8\n  cxk_tab:\n    reserve\n      262144\n  cxk_vf:\n    reserve\n      32768\n  opt_on:\n", 'opt_on');
once(\$t, "reinterpret cast\\x00static\\x00private\\x00protected\\x00friend\\x00\\x00\n", "reinterpret cast\\x00static\\x00private\\x00protected\\x00friend\\x00auto\\x00constexpr\\x00\\x00\n", 'cc_cxxwords');

# ---- auto ----------------------------------------------------------------------
my $slot = cfn('cxuslot', "the slot of cxu_tab (node, type) of the auto a0: its own, else the empty one it would take", "
    srli 4 a0 t1
    li32 8191 t2
    and t2 t1 t1
    la cxu_tab t3
US1:
    slli 4 t1 t4
    add t3 t4 t4
    ld 0 t4 t5
    beq rel:US9 t5 a0
    beqz US9 t5
    addi 1 t1 t1
    and t2 t1 t1
    j US1
US9:
    mv t4 a0
    ret
", 2);
my $p = cfn('cxuisauto', '1 if the node a0 is the leaf auto, else 0', "
    lbu NODE_children_len a0 t0
    bnez UI0 t0
    lbu NODE_content_len a0 a1
    ld NODE_content a0 a0
    la cxu_s a2
    li 4 a3
    j streq
UI0:
    li 0 a0
    ret
", 6)
. cfn('cxuput', 'the auto a0 of type a1 noted in cxu_tab', "
    enter2
    mv a0 s4
    mv a1 s5
    call cxuslot
    ld 0 a0 t0
    bnez UP1 t0
    la cxu_n t1
    ld 0 t1 t2
    li32 6000 t3
    bgeu rel:UPX t3 t2
    addi 1 t2 t2
    sd 0 t2 t1
UP1:
    sd 0 s4 a0
    sd 8 s5 a0
    leave2
UPX:
    la wfn_node t0
    ld 0 t0 a0
    bnez UPN a0
    mv s4 a0
UPN:
" . msg('atab', 'a0'), 6)
. cfn('cxatype', "typerun's type of the leaf a0: auto's from cxu_tab (in the first pass one not known yet long, and the first pass again, tls_redo); else type's", "
    enter2
    mv a0 s4
    call cxuisauto
    beqz AT9 a0
    mv s4 a0
    call cxuslot
    ld 0 a0 t0
    beqz AT9 t0
    ld 8 a0 a0
    li -2 t0
    beq rel:AT5 t0 a0
    leave2
AT5:
    la pass t0
    ld 0 t0 t0
    li 1 t1
    bne rel:ATX t1 t0
    la ccs t0
    ld CC_jit t0 t0
    bnez ATX t0
    la tls_redo t0
    ld 8 t0 t1
    li 8 t2
    bgeu rel:ATX t2 t1
    li 1 t1
    sd 0 t1 t0
    li TY_LONG a0
    leave2
AT9:
    mv s4 a0
    call type
    leave2
# (a leaf auto that is no definition's type, a text: as before, no type)
ATX:
    la cxu_s a1
    addi $off{nauto} a1 a1
    li $len{nauto} a2
    j die
", 6)
. cfn('cxuconv', 'the type a0 of a value as a variable takes it: an array\'s its element\'s address, a function\'s its address', "
    enter1
    mv a0 s4
    call isarray
    beqz UC1 a0
    li TY_ADDRESS a0
    ld TY_base s4 a1
    li 0 a2
    call newtype
    leave1
UC1:
    mv s4 a0
    li TY_FUNC t1
    call iskind
    beqz UC2 a0
    li TY_ADDRESS a0
    mv s4 a1
    li 0 a2
    call newtype
    leave1
UC2:
    mv s4 a0
    leave1
", 6)
. cfn('cxutry', "the type of the value a0..a1 (a run of nodes) as a variable takes it, compiled for its type only (as generic's x), the state put back", "
    enter3
    mv a0 s4
    mv a1 s5
    call optflush
    addi -288 sp sp
    la ccs a0
    mv sp a1
    li CC_size a2
    call gcopy
    la cur_pc t0
    ld 0 t0 t1
    sd 192 t1 sp
    la out_end t0
    ld 0 t0 t1
    sd 200 t1 sp
    la label_next t0
    ld 0 t0 t1
    sd 208 t1 sp
    la in_bss t0
    ld 0 t0 t1
    sd 216 t1 sp
    addi 224 sp a0
    sb NODE_content_len zero a0
    sub s4 s5 t0
    srli 3 t0 t0
    sb NODE_children_len t0 a0
    sd NODE_children s4 a0
    call exprof
    call getty
    mv a0 s6
    la ccs t0
    ld CC_types t0 s4
    mv sp a0
    la ccs a1
    li CC_size a2
    call gcopy
    la ccs t0
    sd CC_types s4 t0
    la opt_held t0
    sd 0 zero t0
    la opt_a t0
    sd 0 zero t0
    la opt_c t0
    sd 0 zero t0
    la opt_n t0
    sd 0 zero t0
    la optb_n t0
    sd 0 zero t0
    la opt_dead t0
    sd 0 zero t0
    la opt_jheld t0
    sd 0 zero t0
    la opt_spk t0
    sd 0 zero t0
    la opt_spset t0
    sd 0 zero t0
    la opt_spdrop t0
    sd 0 zero t0
    la opt_insync t0
    sd 0 zero t0
    la optc_s t0
    sd 0 zero t0
    la or_pk t0
    sd 0 zero t0
    la or_v t0
    sd 0 zero t0
    la or_l t0
    sd 0 zero t0
    la or_sn t0
    sd 0 zero t0
    ld 192 sp t1
    la cur_pc t0
    sd 0 t1 t0
    ld 200 sp t1
    la out_end t0
    sd 0 t1 t0
    ld 208 sp t1
    la label_next t0
    sd 0 t1 t0
    ld 216 sp t1
    la in_bss t0
    sd 0 t1 t0
    addi 288 sp sp
    mv s6 a0
    call cxuconv
    leave3
", 6)
. cfn('cxudrun', "decl's type run a0..a1: after the leaf auto, the type of the one value after it (cxutry), noted in cxu_tab, the run's end after auto (a1); else typerun's", "
    enter5
    mv a0 s4
    mv a1 s5
    bgeu rel:UD9 s5 s4
    ld 0 s4 a0
    call cxuisauto
    beqz UD9 a0
    addi 8 s4 s6
    bgeu rel:UDX s5 s6
    mv s6 a0
    mv s5 a1
    call cxutry
    mv a0 s7
    ld 0 s4 a0
    mv s7 a1
    call cxuput
    mv s7 a0
    mv s6 a1
    leave5
UD9:
    mv s4 a0
    mv s5 a1
    call typerun
    leave5
UDX:
    la wfn_node t0
    ld 0 t0 a0
    bnez UDN a0
    ld 0 s4 a0
UDN:
" . msg('aone', 'a0'), 6)
. cfn('cxufnin', "fnbody's start, its type run at a0 (a2 its end), its definition a1: the function's auto (or 0) on cxu_fs", "
    enter2
    li 0 s4
    mv a1 s5
    bgeu rel:FI1 a2 a0
    ld 0 a0 a0
    mv a0 s4
    call cxuisauto
    bnez FI1 a0
    li 0 s4
FI1:
    la cxu_fs t0
    ld 0 t0 t1
    li 64 t2
    bgeu rel:FIX t2 t1
    addi 1 t1 t1
    sd 0 t1 t0
    slli 4 t1 t2
    add t2 t0 t2
    sd 0 s4 t2
    sd 8 s5 t2
    leave2
FIX:
" . msg('adeep', 's5'), 6)
. cfn('cxufnout', "fnbody's end: its auto off cxu_fs, void if no return gave it a type (a0 and a1 kept)", "
    enter3
    mv a0 s5
    mv a1 s6
    la cxu_fs t0
    ld 0 t0 t1
    beqz FO9 t1
    slli 4 t1 t2
    add t2 t0 t2
    ld 0 t2 s4
    addi -1 t1 t1
    sd 0 t1 t0
    beqz FO9 s4
    mv s4 a0
    call cxuslot
    ld 0 a0 t0
    beqz FO1 t0
    ld 8 a0 t0
    li -2 t1
    bne rel:FO9 t1 t0
FO1:
    mv s4 a0
    li 0 a1
    call cxuput
FO9:
    mv s5 a0
    mv s6 a1
    leave3
", 6)
. cfn('cxurett', "a return of type a0 in the function compiled now: if its result is auto, the first gives it (CC_rty), each other the same or ttpc stops", "
    enter5
    mv a0 s7
    la cxu_fs t0
    ld 0 t0 t1
    beqz UR9 t1
    slli 4 t1 t2
    add t2 t0 t2
    ld 0 t2 s4
    ld 8 t2 s5
    beqz UR9 s4
    mv s4 a0
    call cxuslot
    ld 0 a0 t0
    beqz UR5 t0
    ld 8 a0 a0
    li -2 t0
    beq rel:UR5 t0 a0
    mv s7 a1
    call teq
    bnez UR9 a0
" . msg('adiff', 's5') . "
UR5:
    mv s4 a0
    mv s7 a1
    call cxuput
    la ccs t0
    sd CC_rty s7 t0
UR9:
    leave5
", 6)
. cfn('cxuret', "a return's value compiled: its type to cxurett (a0 and a1 kept)", "
    enter2
    mv a0 s4
    mv a1 s5
    call getty
    call cxuconv
    call cxurett
    mv s4 a0
    mv s5 a1
    leave2
", 6)
. cfn('cxuvoid', "a return without a value: void to cxurett (a0 and a1 kept)", "
    enter2
    mv a0 s4
    mv a1 s5
    li 0 a0
    call cxurett
    mv s4 a0
    mv s5 a1
    leave2
", 6)
. cfn('cxkisl', "1 if the definition a0 was marked constexpr (cxk_tab), else 0", "
    la cxk_n t0
    ld 0 t0 t1
    la cxk_tab t2
KI1:
    beqz KI0 t1
    ld 0 t2 t3
    beq rel:KIY t3 a0
    addi 16 t2 t2
    addi -1 t1 t1
    j KI1
KI0:
    li 0 a0
    ret
KIY:
    li 1 a0
    ret
", 6)
. cfn('cxkwrite', "a write to the leaf a0: a constexpr local's or global's stops", "
    enter2
    mv a0 s4
    la cxk_n t0
    ld 0 t0 t0
    beqz KX9 t0
    lbu NODE_children_len s4 t0
    bnez KX9 t0
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    call vfind
    beqz KXG a0
    la cc_vars t1
    sub t1 a0 t1
    srli 2 t1 t1
    la cxk_vf t2
    add t2 t1 t1
    ld 0 t1 t0
    bnez KXX t0
    leave2
KXG:
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    mv s4 a2
    call cfind
    beqz KX9 a0
    call cxkisl
    bnez KXX a0
KX9:
    leave2
KXX:
" . msg('kwrite', 's4'), 6);

# ---- constexpr -----------------------------------------------------------------
my $q0 = cfn('cxkword', "1 if the leaf a0 is constexpr, 2 if private, protected or static, else 0", "
    enter1
    mv a0 s4
    la cxk_s a1
    li 9 a2
    call cxmword
    bnez KC1 a0
    mv s4 a0
    la cxk_s a1
    addi 9 a1 a1
    li 7 a2
    call cxmword
    bnez KC2 a0
    mv s4 a0
    la cxk_s a1
    addi 16 a1 a1
    li 9 a2
    call cxmword
    bnez KC2 a0
    mv s4 a0
    la cxk_s a1
    addi 25 a1 a1
    li 6 a2
    call cxmword
    bnez KC2 a0
    li 0 a0
    leave1
KC1:
    li 1 a0
    leave1
KC2:
    li 2 a0
    leave1
", 4)
. cfn('cxkdrop', "the definition a0 (a1: 1 a global's or a struct member's): a constexpr among its first leaves (after private, protected, static) dropped, those before it one later, the definition noted in cxk_tab", "
    enter5
    mv a0 s4
    mv a1 s5
    lbu NODE_children_len s4 s6
    ld NODE_children s4 s7
    li 0 s8
KD1:
    bgeu rel:KD9 s6 s8
    slli 3 s8 t0
    add t0 s7 t0
    ld 0 t0 a0
    lbu NODE_children_len a0 t1
    bnez KD9 t1
    call cxkword
    li 1 t0
    beq rel:KD2 t0 a0
    beqz KD9 a0
    addi 1 s8 s8
    j KD1
KD2:
    addi 1 s8 t0
    bgeu rel:KD9 s6 t0
KD3:
    beqz KD4 s8
    slli 3 s8 t0
    add t0 s7 t0
    ld -8 t0 t1
    sd 0 t1 t0
    addi -1 s8 s8
    j KD3
KD4:
    addi 8 s7 s7
    sd NODE_children s7 s4
    addi -1 s6 s6
    sb NODE_children_len s6 s4
    la cxk_n t0
    ld 0 t0 t1
    li32 16384 t2
    bgeu rel:KDX t2 t1
    slli 4 t1 t3
    la cxk_tab t2
    add t3 t2 t2
    sd 0 s4 t2
    sd 8 s5 t2
    addi 1 t1 t1
    sd 0 t1 t0
KD9:
    leave5
KDX:
" . $kmsg, 4)
. cfn('cxkwalk', "the children of a0, and theirs, through: each one's constexpr dropped (cxkdrop; a1 1 where the page's or a struct's)", "
    enter8
    mv a0 s4
    mv a1 s5
    lbu NODE_children_len s4 s6
    ld NODE_children s4 s7
    li 0 s8
KW1:
    bgeu rel:KW9 s6 s8
    slli 3 s8 t0
    add t0 s7 t0
    ld 0 t0 s9
    addi 1 s8 s8
    lbu NODE_children_len s9 t0
    beqz KW1 t0
    mv s9 a0
    mv s5 a1
    call cxkdrop
    mv s9 a0
    call cxumark
    mv s9 a0
    call is_layer
    bnez KWL a0
    li 0 s10
    beqz KWR s5
    mv s9 a0
    call cxmisst
    mv a0 s10
KWR:
    mv s9 a0
    mv s10 a1
    call cxkwalk
    j KW1
KWL:
    mv s9 a0
    mv s5 a1
    call cxkwalk
    j KW1
KW9:
    leave8
", 4)
. cfn('cxumarkw', "1 if the leaf a0 is auto, 2 if a mark that goes before a type (private, protected, static, constexpr, implicit, default, explicit, const), else 0", "
    enter1
    mv a0 s4
    la cxk_s a1
    addi 31 a1 a1
    li 4 a2
    call cxmword
    bnez UW1 a0
    mv s4 a0
    call cxkword
    bnez UW2 a0
    mv s4 a0
    la cxk_s a1
    addi 35 a1 a1
    li 8 a2
    call cxmword
    bnez UW2 a0
    mv s4 a0
    la cxk_s a1
    addi 43 a1 a1
    li 7 a2
    call cxmword
    bnez UW2 a0
    mv s4 a0
    la cxk_s a1
    addi 50 a1 a1
    li 8 a2
    call cxmword
    bnez UW2 a0
    mv s4 a0
    la cxk_s a1
    addi 58 a1 a1
    li 5 a2
    call cxmword
    bnez UW2 a0
    li 0 a0
    leave1
UW1:
    li 1 a0
    leave1
UW2:
    li 2 a0
    leave1
", 4)
. cfn('cxumark', "the definition a0 (name:) whose type run starts with the leaf auto, after its marks: that auto noted in cxu_tab as a type to come (-2), so typerun takes it as one (a text auto elsewhere stays a text)", "
    enter5
    mv a0 s4
    lbu NODE_content_len s4 t0
    beqz UM9 t0
    ld NODE_content s4 t1
    add t0 t1 t1
    lbu -1 t1 t1
    li 58 t2
    bne rel:UM9 t2 t1
    lbu NODE_children_len s4 s5
    ld NODE_children s4 s6
    li 0 s7
UM1:
    bgeu rel:UM9 s5 s7
    slli 3 s7 t0
    add t0 s6 t0
    ld 0 t0 s8
    lbu NODE_children_len s8 t0
    bnez UM9 t0
    mv s8 a0
    call cxumarkw
    li 1 t0
    beq rel:UM2 t0 a0
    beqz UM9 a0
    addi 1 s7 s7
    j UM1
UM2:
    la cxu_n t0
    ld 0 t0 t1
    li32 6000 t2
    bgeu rel:UM9 t2 t1
    mv s8 a0
    call cxuslot
    ld 0 a0 t0
    bnez UM9 t0
    sd 0 s8 a0
    li -2 t1
    sd 8 t1 a0
    la cxu_n t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
UM9:
    leave5
", 4);
my $q = $q0;
once(\$t, "\n    cxmword:\n", "\n$q    cxmword:\n", 'cxmmeth');
once(\$t, "\n    cxm_s:\n", "\n$kdata    cxm_s:\n", 'cxmmeth data');
once(\$t, "\n      generic:\n", "\n$p$data      generic:\n", 'cc');
once(\$t, "\n  is_layer:\n", "\n$slot  is_layer:\n", 'top');

# P1: constexpr dropped first, before the access marks and static
at('cxmmeth', "mv a0 s4\ncall cxypage", "mv a0 s4\nli 1 a1\ncall cxkwalk\nmv s4 a0\n", 'before');

# auto: typerun's leaf, decl's run, fnbody, return
edit(\$t, 'typerun', "        mv\n          s6\n          a0\n        call\n          type\n" => "        mv\n          s6\n          a0\n        call\n          cxatype\n");
at('decl', "addi 1 t1 t1\nsd 0 t1 t0\ncall typerun\nla tdefonly t3", "addi 1 t1 t1\nsd 0 t1 t0\ncall cxudrun\nla tdefonly t3", 'replace');
# (avx.pl's fnbody skips its marks with mkskip, base pcs's bpskip among them)
my $bpk = $t =~ /^      mkskip:\n/m ? 'mkskip' : 'bpskip';
at('fnbody', "call $bpk\nadd a0 s6 s6", "mv s6 a0\nmv s4 a1\nmv s10 a2\ncall cxufnin\n", 'after');
at('fnbody', "call stmts\ncall cjvpop", "call cxufnout\n", 'after');
at('stmt', "call exprof\ncall cxmintoclr", "call exprof\ncall cxuret\ncall cxmintoclr", 'replace');
at('stmt', "li 0 a0\ncall seemit", "call cxuvoid\n", 'before');

# constexpr: declare notes a local's mark, a write to one stops
at('declare', "call orbind", "addi -16 sp sp\nsd 0 a0 sp\nmv s4 a0\ncall cxkisl\nld 0 sp t0\nla cc_vars t1\nsub t1 t0 t1\nsrli 2 t1 t1\nla cxk_vf t2\nadd t2 t1 t1\nsd 0 a0 t1\nld 0 sp a0\naddi 16 sp sp\n", 'before');
at('expr', "call next\nmv a0 s6\ncall xreg", "call next\nmv a0 s6\nmv s6 a0\ncall cxkwrite\nmv s6 a0\ncall xreg", 'replace');
at('unary', "mv s4 a0\ncall addr", "mv s4 a0\ncall cxkwrite\n", 'before');
# -O2 (s5rec.pl, when it ran first): cxutry reads cur_pc and out_end and takes its code back, as generic's x: a flush
# first, and nothing recorded meanwhile (s5_v 16 - 16, as s5rec gives generic)
if ($t =~ /^  s5_v:\n/m) {
    at('cxutry', "mv a1 s5\ncall optflush", "addi -16 sp sp\nsd 0 ra sp\ncall s5fl\nld 0 sp ra\naddi 16 sp sp\nla s5_v t0\nld 16 t0 t1\naddi -16 t1 t1\nsd 16 t1 t0\n", 'after');
    at('cxutry', "la in_bss t0\nsd 0 t1 t0\naddi 288 sp sp", "la s5_v t0\nld 16 t0 t1\naddi 16 t1 t1\nsd 16 t1 t0\naddi 288 sp sp", 'replace');
}
save();

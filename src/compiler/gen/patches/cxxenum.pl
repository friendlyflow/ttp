# cxxenum.pl: C++'s scoped enums and an enum's underlying type as the user
# chose them (lane A-cxx, Q14's 1b 2a 3a, 2026-12-18), after cxxstatic.pl.
# csema writes a scoped enum's constants under the enum by their own names
# and names each use by the enum's name and :: (no mark for enum class);
# an underlying type, C++'s or C23's, is a type run after enum:
#
#   Color:                      Small:              c:
#     enum                        enum                Color
#     red:                        u8                  Color::blue
#     green:                      a:
#       5                           1
#     blue:                       b:
#                                   200
#
# An enum whose run after enum is a type word has that type's size,
# alignment and signedness (enumty, in tyword), and its bitfields are not
# made unsigned (enumbits); the run is no constant (enumskip, in enumfind
# and in the index's enixenum). E::c is the constant c of the enum E
# (enumscope, first in enumconst, and in istext, so that a byte array's
# item E::c is no text: the name's part before its last :: names an enum
# of the page). A constant is still found by its own name
# alone, as C's; a name two enums of one scope define with different
# values is then an error (enumamb): "ttpc: ambiguous: red in Color and
# Light: write Color::red" (enumconst's walk looks on after a find and
# compares each further one's value; the index marks a second enum's
# entry, enixadd, and enixq compares the two values on the mark). Equal
# values are the first enum's constant, as before: csema's merged C trees
# hold an enum once per unit (curl's SSL_HRR_NONE), two names of one enum
# (xz) and enums of equal constants (openssl's OPT_EOF), and it renames a
# constant whose value differs from another unit's (found by the fault
# lane, 2026-12-28). The index keeps a name's first two enums only. C
# writes no type run after enum and no :: in a constant's name, so C's
# output is byte for byte the same.
# Tests: progs/cenumty, cenumambfail (ctests), src/cxx tests/m1/scopedenums
# and enumtypes (ff-check), tests/stop/enum*.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . join '', map { ' ' x ($ind + 4) . "$_\n" } split /\n/, $text;
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}

# ---- the message's pieces -----------------------------------------------------
my @pieces = (['msg', 'ttpc: ambiguous:\x20'], ['cc', '::'], ['in', '\x20in\x20'], ['and', '\x20and\x20'], ['write', ':\x20write\x20']);
my (%off, %len, $text);
my $o = 0;
for my $p (@pieces) {
    (my $plain = $p->[1]) =~ s/\\x20/ /g;
    $off{$p->[0]} = $o; $len{$p->[0]} = length $plain; $o += length $plain;
    $text .= $p->[1];
}
# (written to stderr piece by piece, die_name the last: the C layer has no room of its own for the message)
sub wr { "li STDERR a0\nli SYS_write a7\necall\n" }
sub piece { my $p = shift; "la cxq_s a1\naddi $off{$p} a1 a1\nli $len{$p} a2\n" . wr() }
sub node { my $r = shift; "ld NODE_content $r a1\nlbu NODE_content_len $r a2\naddi -1 a2 a2\n" . wr() }

my $fns = cfn('enumty', "the type of the enum a0 where a type word follows its word enum (its underlying type, as C++ and C23 write it), else -1", "
    enter1
    call lhead
    mv a0 s4
    lbu NODE_children_len s4 t0
    li 2 t1
    bltu rel:QT9 t1 t0
    ld NODE_children s4 t0
    ld 8 t0 a0
    lbu NODE_children_len a0 t1
    bnez QT9 t1
    ld NODE_content a0 t2
    lbu NODE_content_len a0 t3
    beqz QT9 t3
    add t3 t2 t2
    lbu -1 t2 t2
    li CH_colon t1
    beq rel:QT9 t1 t2
    call tyname
    leave1
QT9:
    li -1 a0
    leave1
", 6)
. cfn('enumskip', "the children a0 (a1 of them) after an enum's word enum, past its type words (a leaf not ending in a colon that is a type's name): a0 and a1 then", "
    enter2
    mv a0 s4
    mv a1 s5
QK1:
    beqz QK9 s5
    ld 0 s4 a0
    lbu NODE_children_len a0 t0
    bnez QK9 t0
    ld NODE_content a0 t2
    lbu NODE_content_len a0 t3
    beqz QK9 t3
    add t3 t2 t2
    lbu -1 t2 t2
    li CH_colon t1
    beq rel:QK9 t1 t2
    call tyname
    bltz QK9 a0
    addi 8 s4 s4
    addi -1 s5 s5
    j QK1
QK9:
    mv s4 a0
    mv s5 a1
    leave2
", 6)
. cfn('enumscope', "enumconst's name a0 (a1 bytes) as E::c, the constant c of the enum E of the page (its part before its last ::): 1 and its value in a1; else 0", "
    enter5
    mv a0 s4
    mv a1 s5
    addi -2 s5 s6
QS1:
    beqz QS9 s6
    bltz QS9 s6
    add s4 s6 t0
    lbu 0 t0 t1
    li CH_colon t2
    bne rel:QS2 t2 t1
    lbu 1 t0 t1
    beq rel:QS3 t2 t1
QS2:
    addi -1 s6 s6
    j QS1
QS3:
    mv s4 a0
    mv s6 a1
    call find_label
    beqz QS9 a0
    mv a0 s7
    call isdef
    beqz QS9 a0
    mv s7 a0
    call defkw
    li KW_enum t0
    bne rel:QS9 t0 a0
    mv s7 a0
    add s4 s6 a1
    addi 2 a1 a1
    sub s6 s5 a2
    addi -2 a2 a2
    call enumfind
    leave5
QS9:
    li 0 a0
    leave5
", 6)
. cfn('enumamb', "stops: the name a2 (a3 bytes) is a constant of the enums a0 and a1 of one scope of different values, so it is ambiguous alone", "
    enter5
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
" . piece('msg') . "
    mv s6 a1
    mv s7 a2
" . wr() . piece('in') . node('s4') . piece('and') . node('s5') . piece('write') . node('s4') . "
    la cxq_s a1
    addi $off{cc} a1 a1
    li $len{cc} a2
    mv s6 a3
    mv s7 a4
    call die_name
", 6)
. cfn('enumlit', "leafval's enum constant of the value a0: the value into a0 (a pair where the target's word is 4 bytes and its type 8),\nits type in a0: the enum's underlying type where it has one (en_def, int for one narrower), else int, u32, long or u64 as the value needs", "
    enter3
    mv a0 s5
    la en_def t0
    ld 0 t0 a0
    beqz QL1 a0
    call enumty
    bltz QL1 a0
    mv a0 s6
    andi 15 a0 t0
    li 4 t1
    bgeu rel:QL5 t1 t0
    li TY_INT s6
    j QL5
QL1:
    li TY_INT s6
    slli 32 s5 t0
    srai 32 t0 t0
    beq rel:QL5 t0 s5
    li TY_U32 s6
    srli 32 s5 t0
    beqz QL5 t0
    li TY_LONG s6
    bgez QL5 s5
    li TY_U64 s6
QL5:
    andi 8 s6 t0
    beqz QL6 t0
    call pairson
    beqz QL6 t0
    li 64 t0
    or t0 s6 s6
    la cc_lip a0
    li 2 a1
    slli 32 s5 a2
    srli 32 a2 a2
    srli 32 s5 a3
    li 0 a5
    call prim
    j QL9
QL6:
    mv s5 a0
    li R_a0 a1
    call li
QL9:
    mv s6 a0
    leave3
", 6) . "      cxq_s:\n        ascii\n          $text\n      align\n        8\n";
once(\$t, "\n    2:\n", "\n$fns    2:\n", 'cc layer 2');

once(\$t, "\n  opt_on:\n", "\n  en_def:\n    reserve\n      8\n  opt_on:\n", 'opt_on');

# ---- an enum of a type: its type --------------------------------------------------
edit(\$t, 'tyword',
    asm(8, "L7:\nli TY_INT a0\nj L9\n") => asm(8, "L7:\nmv s5 a0\ncall enumty\nbgez L9 a0\nli TY_INT a0\nj L9\n"));
edit(\$t, 'enumbits',
    asm(10, "call defkw\nli KW_enum t0\nbne rel:L9 t0 a0\n") => asm(10, "call defkw\nli KW_enum t0\nbne rel:L9 t0 a0\nmv s5 a0\ncall enumty\nbgez L9 a0\n"));

# ---- its type words are no constants ----------------------------------------------
edit(\$t, 'enumfind',
    asm(8, "lbu NODE_children_len a0 s9\n") => asm(8, "mv a0 s6\nlbu NODE_children_len a0 s9\n"),
    asm(8, "addi -1 s9 s9\naddi 8 s10 s10\nli 0 s11\n") => asm(8, "addi -1 s9 s9\naddi 8 s10 s10\nmv s10 a0\nmv s9 a1\ncall enumskip\nmv a0 s10\nmv a1 s9\nli 0 s11\n"),
    asm(8, "L22:\nli 1 a0\n") => asm(8, "L22:\nla en_def t0\nsd 0 s6 t0\nli 1 a0\n"));
edit(\$t, 'enixenum',
    asm(8, "addi -1 s8 s8\naddi 8 s9 s9\nli 0 s7\n") => asm(8, "addi -1 s8 s8\naddi 8 s9 s9\nmv s9 a0\nmv s8 a1\ncall enumskip\nmv a0 s9\nmv a1 s8\nli 0 s7\n"));

# ---- E::c ---------------------------------------------------------------------------
edit(\$t, 'enumconst',
    asm(8, "enter8\nmv a0 s4\nmv a1 s5\n") => asm(8, "enter8\nmv a0 s4\nmv a1 s5\nla en_def t0\nsd 0 zero t0\ncall enumscope\nbnez L9 a0\n"));

# ---- its constant's value is of its type: 8 bytes a pair on a 4-byte target (arm) -----------
edit(\$t, 'leafval',
    asm(10, "beqz L60 a0\nmv a1 s5\nmv a1 a0\nli R_a0 a1\ncall li\nli TY_INT a0\nslli 32 s5 t0\nsrai 32 t0 t0\nbeq rel:L8 t0 s5\nli TY_U32 a0\nsrli 32 s5 t0\nbeqz L8 t0\nli TY_LONG a0\nbgez L8 s5\nli TY_U64 a0\nj L8\n")
    => asm(10, "beqz L60 a0\nmv a1 a0\ncall enumlit\nj L8\n"));

# (a global's byte array: an item E::c is no text, as a number is not)
edit(\$t, 'istext',
    asm(8, "call parse_num\nmv a1 a0\nbnez L1 a0\nla text_item t0\n") => asm(8, "call parse_num\nmv a1 a0\nbnez L1 a0\nld NODE_content s4 a0\nlbu NODE_content_len s4 a1\ncall enumscope\nbnez L1 a0\nla text_item t0\n"));

# ---- a name of two enums of one scope, alone ------------------------------------------
edit(\$t, 'enumconst/EN0',
    asm(12, "call enumfind\nbnez E5 a0\n") => asm(12, "call enumfind\nbnez EF a0\n"),
    "          E4:\n" => asm(10, "
EF:
    addi -16 sp sp
    sd 0 a1 sp
    ld 0 s6 t0
    sd 8 t0 sp
EF1:
    addi 8 s6 s6
    addi -1 s8 s8
    beqz EF9 s8
    ld 0 s6 a0
    call defkw
    li KW_enum t0
    bne rel:EF1 t0 a0
    ld 0 s6 a0
    mv s4 a1
    mv s5 a2
    call enumfind
    beqz EF1 a0
    ld 0 sp t0
    beq rel:EF1 t0 a1
    ld 8 sp a0
    ld 0 s6 a1
    mv s4 a2
    mv s5 a3
    call enumamb
EF9:
    la en_def t0
    ld 8 sp t1
    sd 0 t1 t0
    ld 0 sp a1
    addi 16 sp sp
    li 1 a0
    j E5
") . "          E4:\n");
edit(\$t, 'enixadd',
    asm(10, "call streq\nbnez A9 a0\n") => asm(10, "call streq\nbnez AD a0\n"),
    asm(8, "AF:\nli -1 a0\nleave5\n") => asm(8, "AF:\nli -1 a0\nleave5\n
AD:
    slli 5 s8 t1
    la en_tab t2
    add t2 t1 t3
    ld 24 t3 t0
    andi 1 t0 t1
    bnez A9 t1
    beq rel:A9 t0 s7
    li 1 t1
    or t1 t0 t0
    sd 24 t0 t3
    li 2 t1
    or t1 s4 s4
    j A4
"));
edit(\$t, 'enixq',
    asm(10, "call enixfind\nbeqz Z8 a0\n") => asm(10, "call enixfind\nbeqz Z8 a0\nandi 1 a0 t0\nbnez ZA t0\n"),
    asm(8, "Z0:\nli 0 a2\nleave5\n") => asm(8, "Z0:\nli 0 a2\nleave5\n
ZA:
    andi -2 a0 a0
    addi -16 sp sp
    sd 0 a0 sp
    li 2 t0
    or t0 s7 a0
    mv s4 a1
    mv s5 a2
    call enixfind
    bnez ZB a0
    ld 0 sp a0
ZB:
    sd 8 a0 sp
    mv s4 a1
    mv s5 a2
    call enumfind
    mv a1 s8
    ld 0 sp a0
    mv s4 a1
    mv s5 a2
    call enumfind
    beq rel:ZC s8 a1
    ld 0 sp a0
    ld 8 sp a1
    mv s4 a2
    mv s5 a3
    call enumamb
ZC:
    addi 16 sp sp
    li 1 a2
    leave5
"));
save();

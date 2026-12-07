# cxxctor.pl: C++'s constructors and destructors as the user chose them
# (lane A-cxx, Q2 and Q3, 2026-12-05/06), after cxxmeth.pl:
#
#   F:
#     struct
#     m_fd:
#       int
#     F:              a constructor: named as its struct, no type run
#       fd:
#         int
#       m_fd
#       =
#       fd
#     ~F:             the destructor
#       close
#         m_fd
#
# P1 (cxmmeth): a struct's child named as the struct, or ~ and its name, is
# a method too (cxmstructor), whatever its children: it moves out as S::S:
# or S::~S:, a void type run put first (cxmfix), so it is the function
# void S::S (S *this, ...). The struct notes it (cxm_st: has a constructor,
# has a destructor). A global of such a struct (a page item whose first
# child names it) keeps its type alone, so it is
# zero, and its items (leaves, or a : holding an expression) go to the
# program's one function ::init: (first
# under it constructor, so ttpc lays its address out among the .init_array
# ones): g / S / items (S's constructor on g), then __cxa_atexit / S::~S /
# & address / g / & address / 0 (its destructor at exit), in the page's
# order; ::init: goes at the end of the program page.
#
# P2, in cc: a local of a struct with a constructor runs it where it is
# declared, its items the arguments (decl, cxmdecl: f: / F / 3, g: / G), and
# one with a destructor gets it as a cleanup does (secl, cxmdnode): called
# with its address at every exit of its block and on unwinding, newest
# first. A struct name as a value (complits: F / fd, return / F / fd) runs
# the constructor on its temporary, as many items after it as the
# constructor's parameters but this (cxmlit); a temporary's destructor is
# cxxtemp.pl's. cxmcall takes the end of the arguments in a4 (0: up to a .).
# Tests: progs/cctors (ctest), src/cxx tests/m1/ctors (ff-check).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . ' ' x ($ind + 4) . "$text\n";
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
my $zero = sub { my ($b) = @_; join '', map { "sd $_ zero $b\n" } map { 8 * $_ } 0 .. 7 };

# the texts: void (cxm_s has it), ::init:, __cxa_atexit, 0, & address, constructor
my %w = (void => 'void');
my @more = (['init', '::init:'], ['atexit', '__cxa_atexit'], ['zero', '0'], ['addr', '& address'], ['ctor', 'constructor']);
my $ct = '';
my ($s0) = $t =~ /^    cxm_s:\n      ascii\n        (.*)\n/m or die "cxxctor: no cxm_s\n";
(my $s0p = $s0) =~ s/\\x3a/:/g;
my (%off, %len);
$off{void} = index($s0p, 'void'); $len{void} = 4;
die "cxxctor: no void in cxm_s\n" if $off{void} < 0;
my $o = 0;
for my $m (@more) { $off{$m->[0]} = $o; $len{$m->[0]} = length $m->[1]; $o += length $m->[1]; $ct .= $m->[1] }
(my $cttext = $ct) =~ s/:/\\x3a/g;
my @msgs = (['mglob', 'ttpc: the program page has no room for ::init:, its 255 children taken:\x20'],
    ['mgn', 'ttpc: more than 4096 globals of structs with a constructor or destructor:\x20'],
    ['mst', 'ttpc: more than 4096 structs with a constructor or destructor\n']);
my $cdata = "    cxm_c:\n      ascii\n        $cttext\n";
for my $m (@msgs) {
    (my $plain = $m->[1]) =~ s/\\x20/ /g;
    $off{$m->[0]} = $o; $len{$m->[0]} = length $plain; $o += length $plain;
    $cdata .= "      ascii\n        $m->[1]\n";
}
sub cmsg { my ($m, $node) = @_; "la cxm_c a1\naddi $off{$m} a1 a1\nli $len{$m} a2\nld NODE_content $node a3\nlbu NODE_content_len $node a4\ncall die_name\n" }
# a leaf of text w (in cxm_c) into register r (a new node; a0, t0..t2 used)
sub cleaf { my ($w, $r) = @_; my $base = $w eq 'void' ? 'cxm_s' : 'cxm_c'; "call cxmnode\nla $base t0\naddi $off{$w} t0 t0\nsd NODE_content t0 a0\nli $len{$w} t0\nsb NODE_content_len t0 a0\nmv a0 $r\n" }

# ---- the marks: the structs with a constructor or destructor, the globals of them; the destructor's fake node
once(\$t, "\n  opt_on:\n", "\n  cxm_st:\n    reserve\n      65536\n  cxm_nst:\n    reserve\n      8\n  cxm_gl:\n    reserve\n      131072\n  cxm_ngl:\n    reserve\n      8\n  cxm_dn:\n    reserve\n      64\n  opt_on:\n", 'opt_on');

# ---- P1 ---------------------------------------------------------------------
# cxmismeth and cxmfix take the struct in a1 (their callers pass it)
edit(\$t, 'cxmmeth/cxmcount', "        ld\n          0\n          t0\n          a0\n        call\n          cxmismeth\n" =>
    "        ld\n          0\n          t0\n          a0\n        mv\n          s4\n          a1\n        call\n          cxmismeth\n");
edit(\$t, 'cxmmeth/cxmsplit', "        mv\n          s11\n          a0\n        call\n          cxmismeth\n" =>
    "        mv\n          s11\n          a0\n        mv\n          s4\n          a1\n        call\n          cxmismeth\n");
# a constructor or the destructor is a method
edit(\$t, 'cxmmeth/cxmismeth', "      enter5\n      mv\n        a0\n        s4\n" =>
    "      enter5\n      mv\n        a0\n        s4\n      mv\n        a1\n        s8\n",
    "      lbu\n        NODE_children_len\n        s4\n        s5\n      beqz\n        IM0\n        s5\n" => asm(6, "
    mv s4 a0
    mv s8 a1
    call cxmstructor
    bnez IM1 a0
    lbu NODE_children_len s4 s5
    beqz IM0 s5
"));
# cxmfix: a constructor's or destructor's void first; the struct noted
edit(\$t, 'cxmmeth/cxmfix', "      enter8\n      mv\n        a0\n        s4\n      mv\n        a1\n        s5\n" => asm(6, "
    enter8
    mv a0 s4
    mv a1 s5
    mv s5 a0
    mv s4 a1
    call cxmstructor
    beqz FX0 a0
    mv a0 a1
    mv s4 a0
    call cxmnote
    mv s5 a0
    call cxmvoid
FX0:
"));

my $p1 = cfn('cxmstructor', "1 if the node a0 is named as the struct a1 (its constructor), 2 if as ~ and its name (its destructor), else 0", "
    lbu NODE_content_len a0 t0
    lbu NODE_content_len a1 t1
    ld NODE_content a0 t2
    ld NODE_content a1 t3
    beq rel:SR1 t1 t0
    addi 1 t1 t4
    bne rel:SR9 t4 t0
    lbu 0 t2 t4
    li 126 t5
    bne rel:SR9 t5 t4
    addi 1 t2 t2
    li 2 a2
    j SR2
SR1:
    li 1 a2
SR2:
    beqz SR8 t1
    lbu 0 t2 t4
    lbu 0 t3 t5
    bne rel:SR9 t5 t4
    addi 1 t2 t2
    addi 1 t3 t3
    addi -1 t1 t1
    j SR2
SR8:
    mv a2 a0
    ret
SR9:
    li 0 a0
    ret
", 4)
. cfn('cxmnote', "the struct a0 noted in cxm_st with a1 (1 a constructor, 2 a destructor): 16 bytes each, the struct and its kinds or'd", "
    la cxm_nst t0
    ld 0 t0 t1
    la cxm_st t2
    mv t1 t3
CN1:
    beqz CN3 t3
    ld 0 t2 t4
    beq rel:CN2 t4 a0
    addi 16 t2 t2
    addi -1 t3 t3
    j CN1
CN2:
    ld 8 t2 t4
    or a1 t4 t4
    sd 8 t4 t2
    ret
CN3:
    li32 4096 t4
    bgeu rel:CNX t4 t1
    sd 0 a0 t2
    sd 8 a1 t2
    addi 1 t1 t1
    sd 0 t1 t0
    ret
CNX:
" . msg_st() . "
", 4)
. cfn('cxmvoid', "the method a0 (a constructor or destructor) given a void type run first: a new child array", "
    enter3
    mv a0 s4
    lbu NODE_children_len s4 s5
    li 255 t0
    bgeu rel:VD9 t0 s5
    addi 1 s5 a0
    slli 3 a0 a0
    call cxmptrs
    mv a0 s6
    call cxmnode
    la cxm_s t0
    addi $off{void} t0 t0
    sd NODE_content t0 a0
    li $len{void} t0
    sb NODE_content_len t0 a0
    sd 0 a0 s6
    ld NODE_children s4 a0
    addi 8 s6 a1
    slli 3 s5 a2
    call cxmcopy
    sd NODE_children s6 s4
    addi 1 s5 s5
    sb NODE_children_len s5 s4
VD9:
    leave3
", 4)
. cfn('cxmstof', "the kinds noted for the struct a0 (1 a constructor, 2 a destructor), 0 if none or not noted", "
    la cxm_nst t0
    ld 0 t0 t1
    la cxm_st t2
SO1:
    beqz SO9 t1
    ld 0 t2 t3
    beq rel:SO2 t3 a0
    addi 16 t2 t2
    addi -1 t1 t1
    j SO1
SO2:
    ld 8 t2 a0
    ret
SO9:
    li 0 a0
    ret
", 4)
. cfn('cxmstname', "the struct of cxm_st named as the node a0's content (a struct with a constructor or destructor), or 0", "
    enter5
    mv a0 s4
    la cxm_nst t0
    ld 0 t0 s5
    la cxm_st s6
SN1:
    beqz SN9 s5
    ld 0 s6 s7
    lbu NODE_content_len s7 t0
    addi -1 t0 t0
    lbu NODE_content_len s4 t1
    bne rel:SN3 t1 t0
    ld NODE_content s7 a0
    mv t0 a1
    ld NODE_content s4 a2
    mv t1 a3
    call streq
    beqz SN3 a0
    mv s7 a0
    leave5
SN3:
    addi 16 s6 s6
    addi -1 s5 s5
    j SN1
SN9:
    li 0 a0
    leave5
", 4)
. cfn('cxmglobs', "a0 a page or layer (a1 the program page): each global of a struct with a constructor or destructor noted in cxm_gl (its node, its struct, its items, how many) and left its type alone", "
    enter8
    mv a0 s4
    mv a1 s5
    la cxm_nst t0
    ld 0 t0 t0
    beqz GB9 t0
    lbu NODE_children_len s4 s6
    ld NODE_children s4 s7
GB1:
    beqz GB9 s6
    ld 0 s7 s8
    mv s8 a0
    call is_layer
    beqz GB2 a0
    mv s8 a0
    mv s5 a1
    call cxmglobs
    j GB3
GB2:
    lbu NODE_content_len s8 t0
    li 2 t1
    bltu rel:GB3 t1 t0
    ld NODE_content s8 t1
    add t0 t1 t1
    lbu -1 t1 t1
    li CH_colon t2
    bne rel:GB3 t2 t1
    lbu NODE_children_len s8 s9
    beqz GB3 s9
    ld NODE_children s8 s10
    li 0 t0
GB4:
    bgeu rel:GB5 s9 t0
    slli 3 t0 t1
    add t1 s10 t1
    ld 0 t1 t1
    lbu NODE_children_len t1 t2
    beqz GB6 t2
    lbu NODE_content_len t1 t2
    li 1 t3
    bne rel:GB3 t3 t2
    ld NODE_content t1 t2
    lbu 0 t2 t2
    li CH_colon t3
    bne rel:GB3 t3 t2
GB6:
    addi 1 t0 t0
    j GB4
GB5:
    ld 0 s10 a0
    call cxmstname
    beqz GB3 a0
    mv a0 s11
    call cxmstof
    beqz GB3 a0
    la cxm_ngl t0
    ld 0 t0 t1
    li32 4096 t2
    bgeu rel:GBX t2 t1
    slli 5 t1 t2
    la cxm_gl t3
    add t2 t3 t3
    sd 0 s8 t3
    sd 8 s11 t3
    addi 8 s10 t2
    sd 16 t2 t3
    addi -1 s9 t2
    sd 24 t2 t3
    addi 1 t1 t1
    sd 0 t1 t0
    li 1 t0
    sb NODE_children_len t0 s8
GB3:
    addi 8 s7 s7
    addi -1 s6 s6
    j GB1
GB9:
    leave8
GBX:
" . cmsg('mgn', 's8') . "
", 4)
. cfn('cxminit', "a0 the program page: ::init: made of cxm_gl's globals and put last on it (if there are any)", "
    enter8
    mv a0 s4
    la cxm_ngl t0
    ld 0 t0 s5
    beqz IN9 s5
    lbu NODE_children_len s4 t0
    li 255 t1
    bgeu rel:INX t1 t0
    slli 1 s5 s6
    addi 2 s6 s6
    li 255 t1
    bltu rel:INX s6 t1
    call cxmnode
    mv a0 s7
    la cxm_c t0
    addi $off{init} t0 t0
    sd NODE_content t0 s7
    li $len{init} t0
    sb NODE_content_len t0 s7
    slli 3 s6 a0
    call cxmptrs
    sd NODE_children a0 s7
    mv a0 s8
" . cleaf('ctor', 't3') . "
    sd 0 t3 s8
" . cleaf('void', 't3') . "
    sd 8 t3 s8
    addi 16 s8 s8
    li 2 s9
    la cxm_gl s10
IN1:
    beqz IN8 s5
    ld 8 s10 a0
    call cxmstof
    andi 1 a0 t0
    beqz IN2 t0
    call cxmgctor
    sd 0 a0 s8
    addi 8 s8 s8
    addi 1 s9 s9
IN2:
    ld 8 s10 a0
    call cxmstof
    andi 2 a0 t0
    beqz IN3 t0
    call cxmgdtor
    sd 0 a0 s8
    addi 8 s8 s8
    addi 1 s9 s9
IN3:
    addi 32 s10 s10
    addi -1 s5 s5
    j IN1
IN8:
    sb NODE_children_len s9 s7
    lbu NODE_children_len s4 t0
    addi 1 t0 a0
    slli 3 a0 a0
    call cxmptrs
    mv a0 s8
    ld NODE_children s4 a0
    mv s8 a1
    lbu NODE_children_len s4 a2
    slli 3 a2 a2
    call cxmcopy
    sd 0 s7 a1
    sd NODE_children s8 s4
    lbu NODE_children_len s4 t0
    addi 1 t0 t0
    sb NODE_children_len t0 s4
IN9:
    leave8
INX:
" . cmsg('mglob', 's4') . "
", 4)
. cfn('cxmgctor', "cxm_gl's entry s10: g / S / items, a new statement (in a0)", "
    enter5
    call cxmnode
    mv a0 s4
    ld 0 s10 t0
    ld NODE_content t0 t1
    sd NODE_content t1 s4
    lbu NODE_content_len t0 t1
    addi -1 t1 t1
    sb NODE_content_len t1 s4
    ld 24 s10 s5
    addi 1 s5 a0
    slli 3 a0 a0
    call cxmptrs
    mv a0 s6
    sd NODE_children s6 s4
    addi 1 s5 t0
    sb NODE_children_len t0 s4
    call cxmnode
    ld 8 s10 t0
    ld NODE_content t0 t1
    sd NODE_content t1 a0
    lbu NODE_content_len t0 t1
    addi -1 t1 t1
    sb NODE_content_len t1 a0
    sd 0 a0 s6
    ld 16 s10 a0
    addi 8 s6 a1
    slli 3 s5 a2
    call cxmcopy
    mv s4 a0
    leave5
", 4)
. cfn('cxmgdtor', "cxm_gl's entry s10: __cxa_atexit / S::~S / & address / g / & address / 0, a new statement (in a0)", "
    enter5
    call cxmnode
    mv a0 s4
    la cxm_c t0
    addi $off{atexit} t0 t0
    sd NODE_content t0 s4
    li $len{atexit} t0
    sb NODE_content_len t0 s4
    li 40 a0
    call cxmptrs
    mv a0 s5
    sd NODE_children s5 s4
    li 5 t0
    sb NODE_children_len t0 s4
    ld 8 s10 a0
    call cxmdname
    sd 0 a0 s5
" . cleaf('addr', 't3') . "
    sd 8 t3 s5
    call cxmnode
    ld 0 s10 t0
    ld NODE_content t0 t1
    sd NODE_content t1 a0
    lbu NODE_content_len t0 t1
    addi -1 t1 t1
    sb NODE_content_len t1 a0
    sd 16 a0 s5
" . cleaf('addr', 't3') . "
    sd 24 t3 s5
" . cleaf('zero', 't3') . "
    sd 32 t3 s5
    mv s4 a0
    leave5
", 4)
. cfn('cxmdname', "a leaf S::~S for the struct a0 (its text new, after the trees' text)", "
    enter3
    mv a0 s4
    lbu NODE_content_len s4 s5
    addi -1 s5 s5
    slli 1 s5 a0
    addi 3 a0 a0
    call cxmbytes
    mv a0 s6
    ld NODE_content s4 a0
    mv s6 a1
    mv s5 a2
    call cxmcopy
    li 58 t0
    sb 0 t0 a1
    sb 1 t0 a1
    li 126 t0
    sb 2 t0 a1
    addi 3 a1 a1
    ld NODE_content s4 a0
    mv s5 a2
    call cxmcopy
    call cxmnode
    sd NODE_content s6 a0
    slli 1 s5 t0
    addi 3 t0 t0
    sb NODE_content_len t0 a0
    leave3
", 4)
. $cdata . "    align\n      8\n";

sub msg_st { "la cxm_c a1\naddi $off{mst} a1 a1\nli $len{mst} a2\ncall die\n" }

# the helpers nested in cxmmeth (before its cxm_s data)
once(\$t, "    cxm_s:\n      ascii\n", $p1 . "    cxm_s:\n      ascii\n", 'cxm_s');
# cxmmeth: after the methods, the globals and ::init:
edit(\$t, 'cxmmeth', "    ld\n      -8\n      t1\n      a0\n    call\n      cxmpage\n" => asm(4, "
    ld -8 t1 a0
    mv a0 s4
    call cxmpage
    mv s4 a0
    mv s4 a1
    call cxmglobs
    mv s4 a0
    call cxminit
"));

# ---- P2: in cc ----------------------------------------------------------------
my $z64 = sub { my ($b) = @_; join '', map { "sd $_ zero $b\n" } map { 8 * $_ } 0 .. 7 };
my $p2 = cfn('cxmsfind', "the constructor (a1 0) or destructor (a1 1) of the struct type a0: its definition S::S or S::~S, else 0; only a struct P1 noted (cxm_st: x86_64's va_list is a struct of no node)", "
    enter3
    mv a0 s4
    mv a1 s5
    li 0 a0
    la cxm_this t0
    ld 0 t0 t0
    beqz SF9 t0
    ld TY_base s4 t2
    addi 1 s5 t3
    la cxm_nst t0
    ld 0 t0 t1
    la cxm_st t0
SFA:
    beqz SF9 t1
    ld 0 t0 t4
    bne rel:SFB t4 t2
    ld 8 t0 t4
    and t3 t4 t4
    bnez SFC t4
    j SF9
SFB:
    addi 16 t0 t0
    addi -1 t1 t1
    j SFA
SFC:
    addi -256 sp sp
    ld TY_base s4 t0
    lbu NODE_content_len t0 t1
    addi -1 t1 t1
    ld NODE_content t0 t4
    slli 1 t1 s6
    addi 2 s6 s6
    add s5 s6 s6
    li 255 t3
    bltu rel:SF8 s6 t3
    mv sp t5
    mv t1 t2
SF1:
    beqz SF2 t2
    lbu 0 t4 t6
    sb 0 t6 t5
    addi 1 t4 t4
    addi 1 t5 t5
    addi -1 t2 t2
    j SF1
SF2:
    li 58 t6
    sb 0 t6 t5
    sb 1 t6 t5
    addi 2 t5 t5
    beqz SF3 s5
    li 126 t6
    sb 0 t6 t5
    addi 1 t5 t5
SF3:
    ld TY_base s4 t0
    ld NODE_content t0 t4
    mv t1 t2
SF4:
    beqz SF5 t2
    lbu 0 t4 t6
    sb 0 t6 t5
    addi 1 t4 t4
    addi 1 t5 t5
    addi -1 t2 t2
    j SF4
SF5:
    mv sp a0
    mv s6 a1
    ld TY_base s4 a2
    call cfind
    beqz SF7 a0
    mv a0 t6
    lbu NODE_content_len a0 t0
    addi -1 t0 t0
    bne rel:SF6 t0 s6
    ld NODE_content a0 a0
    mv s6 a1
    mv sp a2
    mv s6 a3
    call streq
    beqz SF6 a0
    mv t6 a0
SF7:
    addi 256 sp sp
    leave3
SF6:
    li 0 a0
    j SF7
SF8:
    li 0 a0
    addi 256 sp sp
SF9:
    leave3
", 6)
. cfn('cxmdecl', "the local a0 (its variable) of type a1 just declared and zeroed: a struct with a constructor runs it, the declaration's items (from CC_cur) its arguments: 1; else 0", "
    enter5
    mv a0 s4
    mv a1 s5
    la cxm_this t0
    ld 0 t0 t0
    beqz DC9 t0
    mv s5 a0
    call isstruct
    beqz DC9 a0
    mv s5 a0
    li 0 a1
    call cxmsfind
    beqz DC9 a0
    mv a0 s6
    mv s4 a0
    call vaddr
    mv s5 a0
    mv s6 a1
    li 0 a2
    li 0 a3
    li 0 a4
    call cxmcall
    li 1 a0
    leave5
DC9:
    li 0 a0
    leave5
", 6)
. cfn('cxmdnode', "after the declaration a0 of a local of a struct with a destructor: a node named as the destructor (cxm_dn), for secl to call it as a cleanup; else 0", "
    enter3
    mv a0 s4
    la cxm_this t0
    ld 0 t0 t0
    beqz DN9 t0
    la ccs t0
    ld CC_nvars t0 t1
    ld CC_vbase t0 t2
    beq rel:DN9 t2 t1
    addi -1 t1 t1
    li VAR_sz t2
    mul t2 t1 t1
    la cc_vars t2
    add t1 t2 t1
    ld VAR_name t1 t0
    ld NODE_content s4 t2
    bne rel:DN9 t2 t0
    ld VAR_type t1 s5
    mv s5 a0
    call isstruct
    beqz DN9 a0
    mv s5 a0
    li 1 a1
    call cxmsfind
    beqz DN9 a0
    la cxm_dn t0
" . $z64->('t0') . "
    ld NODE_content a0 t1
    sd NODE_content t1 t0
    lbu NODE_content_len a0 t1
    addi -1 t1 t1
    sb NODE_content_len t1 t0
    mv t0 a0
    leave3
DN9:
    li 0 a0
    leave3
", 6)
. cfn('cxmlit', "a struct name as a value, its temporary zeroed at s0 - a1 (a0 its type): a struct with a constructor runs it there, as many items after it as its parameters but this: 1; else 0", "
    enter8
    mv a0 s4
    mv a1 s5
    la cxm_this t0
    ld 0 t0 t0
    beqz LT9 t0
    mv s4 a0
    li 0 a1
    call cxmsfind
    beqz LT9 a0
    mv a0 s6
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    ld NODE_children s6 a0
    lbu NODE_children_len s6 t0
    slli 3 t0 t0
    add t0 a0 s7
    mv s7 a1
    call tlskip
    call typerun
    mv a1 a0
    sub a0 s7 a1
    srli 3 a1 a1
    call nparams
    addi -1 a0 s8
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
    la ccs t0
    ld CC_cur t0 s9
    ld CC_end t0 s10
    mv s9 s11
LT1:
    bgeu rel:LT3 s10 s11
    addi 8 s11 a1
    mv s9 a0
    call items
    bltu rel:LT3 a0 s8
    addi 8 s11 s11
    j LT1
LT3:
    neg s5 a0
    li R_a0 a1
    call li
    la cc_add_s0 a0
    call seq
    mv s4 a0
    mv s6 a1
    li 0 a2
    li 0 a3
    mv s11 a4
    call cxmcall
    li 1 a0
    leave8
LT9:
    li 0 a0
    leave8
", 6);
{
    my ($f, $e) = find(\$t, 'cc/cxmbare');
    substr($t, $e, 0) = $p2;
}
# cxmcall: a4 the end of its arguments (0: up to a .)
edit(\$t, 'cc/cxmcall',
    "        mv\n          a3\n          s7\n" => "        mv\n          a3\n          s7\n        mv\n          a4\n          s8\n",
    "          li\n            0\n            s6\n        MC2:\n" => "          li\n            0\n            s6\n" . asm(10, "
    beqz MC2 s8
    sub t1 s8 s6
    srli 3 s6 s6
    j MC4
") . "        MC2:\n",
    "          addi\n            64\n            sp\n            sp\n" => "          addi\n            64\n            sp\n            sp\n" . asm(10, "
    beqz MCD s8
    la ccs t0
    sd CC_cur s8 t0
    li 1 a0
    leave5
") . "        MCD:\n");
{
    my ($f, $e) = find(\$t, 'cc/index');
    my $b = substr($t, $f, $e - $f);
    my $n = $b =~ s/(          mv\n            s4\n            a3\n)(          call\n            cxmcall\n)/$1          li\n            0\n            a4\n$2/g;
    die "cxxctor: index's cxmcall twice, not $n\n" unless $n == 2;
    substr($t, $f, $e - $f) = $b;
}
# decl: a struct's constructor on the local, after it is zeroed
edit(\$t, 'cc/decl', "          call\n            zerosz\n          beqz\n            L9\n            s8\n" =>
    "          call\n            zerosz\n" . asm(10, "
    mv s9 a0
    mv s7 a1
    call cxmdecl
    bnez L9 a0
") . "          beqz\n            L9\n            s8\n");
# secl: a struct's destructor as the local's cleanup
edit(\$t, 'cc/secl', "          clval\n        beqz\n          C9\n          a0\n        mv\n          a0\n          s6\n" =>
    "          clval\n" . asm(8, "
    bnez CK a0
    mv s4 a0
    call cxmdnode
    beqz C9 a0
CK:
") . "        mv\n          a0\n          s6\n");
# complits: a struct's constructor on its temporary
edit(\$t, 'cc/complits', "        mv\n          s5\n          a0\n        mv\n          s6\n          a1\n        call\n          litinit\n" => asm(8, "
    mv s5 a0
    mv s6 a1
    call cxmlit
    bnez CX a0
    mv s5 a0
    mv s6 a1
    call litinit
CX:
"));
save();

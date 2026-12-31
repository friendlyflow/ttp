# cxxmulti.pl: C++'s several base classes as the user chose them (M2 Q21 (a),
# 2026-12-29), after cxxvdtor.pl. csema writes one node base for each base,
# in C++'s order:
#
#   Square:
#     struct
#     base
#       Shape
#     base
#       Named
#     side:
#       int
#
# Layout (fields, cxtlay): the first base at 0; each later one at its
# alignment after the data size so far (its whole size where csema writes
# whole); an empty one at 0 (csema stops where a subobject of its class is
# at 0 already). The C ABI's walks (rvfl, x64eb, hfa0, cxmnontriv) take
# each base at its offset.
#
# Names: a field or method the class has not is its bases', in their order
# (csema stops where two have it): a field at its base's offset plus its
# own (cxbfind), a method's call with the object's address moved to its
# class's subobject (cxtthis, in cxmcall: the class its this: names). A
# base's constructor or destructor named alone (Named / n, ~Named / .) is
# any base's (cxbbare, cxtisb).
#
# Conversions (cxtup, in pwassign and in a cast): an address of a class to
# an address of a base adds the base's offset, back down takes it away; an
# address 0 stays 0. An initialization, an assignment, an argument, a
# return and a cast convert so; a reference is an address too.
#
# Virtual functions, P0 (in cxvdyn, after its vtable): each dynamic base
# that is not the first (and each such base of a base, at any depth) is a
# subobject with a vptr of its own. Its vtable is a group after the class's
# own in the same array, laid out as its class's (the class L of that
# subobject): the offset to top, 0 (the RTTI, Q23), then L's slots, each
# the function that overrides it last on the way from the class down to
# that subobject. Where that function is a method of a class P at another
# address than the subobject's, the slot holds P's thunk, a method of P
# that ttpc makes, named for the base:
#
#   thunk Named label:          (the thunk of Square::label for Square's
#     static                     Named: Square::thunk Named label; a
#     char                       destructor's thunk Named ~Square; static:
#     * pointer                  no this, so that the call is a function's
#     self:                      by name, its result built in this one's
#       void                     place)
#       * pointer
#     return
#       Square::label
#         :                      (self moved: the Named part's address
#           cast                  taken as the Square's)
#             Square
#             * pointer
#           :
#             cast
#               Named
#               * pointer
#             :
#               cast
#                 void
#                 * pointer
#               self
#
# the overrider's type run (its const left out: a static method has none),
# self, its parameters, its arguments passed on as they are (a class by
# value is the caller's temporary's address: the same object, a class
# result built in the caller's place); the casts take self from the Named
# subobject to the Square
# (cxtup). A destructor's thunk calls it as a function, Square::~Square /
# (: ...), as the deleting destructor does. The deleting destructor's thunk (thunk Named deleting ~Square)
# is its body with that self: Square::~Square / (: ...), operator delete /
# (: ...), as the deleting destructor's own name, with its space, is no
# name a call takes.
# The offset to top is 0 - the subobject's offset, as offsetof writes it:
# : / 0 / - / cast / long / : (cast / Square * pointer / 0 / . / _vptr.R)
# / & address (R the struct holding the subobject's vptr). Each constructor
# and destructor stores each subobject's vptr after the class's own:
# : / _vptr.R / = / vtable for S / + / n (n its group's first slot).
# A variadic function cannot be passed on: its thunk stops ttpc.
# cxxvirt's vtables were named with one of its messages' texts (its
# words and messages shared the key vtab): they are vtable for S now.
# cxxcast dropped a cast by name to a class's address as one to a class
# value (cxcnot): it is kept, so that static cast converts between bases.
#
# Without a second base node nothing is new.
# Tests: progs/cmulti (ctest), src/cxx tests/m1/multibase, plainbases,
# thunks, thunkargs, emptybases (ff-check).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

sub cfn {
    my ($name, $text, $src, $ind) = @_;
    my $f = fn($name, $src, $ind);
    my $c = ' ' x ($ind + 2) . "comment\n" . join('', map { ' ' x ($ind + 4) . "$_\n" } split /\n/, $text);
    $f =~ s/^(.*\n)/$1$c/;
    $f;
}
# $new put before (after, or in place of) the instructions $src in function $fn: they are there once, at one level
sub at {
    my ($fn, $src, $new, $where) = @_;
    my ($from, $to) = find(\$t, $fn);
    my $e = substr($t, $from, $to - $from);
    my @hit;
    for my $n (4, 6, 8, 10, 12, 14, 16) {
        my $a = asm($n, $src);
        my $c = () = $e =~ /^\Q$a\E/mg;
        die "cxxmulti: $fn: $src found $c times\n" if $c > 1;
        push @hit, [$n, $a] if $c == 1;
    }
    die "cxxmulti: $fn: $src not found once\n" unless @hit == 1;
    my ($n, $a) = @{$hit[0]};
    my $b = asm($n, $new);
    my $r = $where eq 'before' ? "$b$a" : $where eq 'after' ? "$a$b" : $b;
    $e =~ s/^\Q$a\E/$r/m;
    substr($t, $from, $to - $from) = $e;
}
# the function $fn in place of the one of that name
sub repl {
    my ($fn, $text) = @_;
    my ($from, $to) = find(\$t, $fn);
    substr($t, $from, $to - $from) = $text;
}

# ---- the texts -----------------------------------------------------------------
my @words = (['thk', 'thunk '], ['sp', ' '], ['cc', '::'], ['colon', ':'], ['cast', 'cast'], ['ptr', '* pointer'],
    ['void', 'void'], ['this', 'this'], ['thisc', 'this:'], ['ret', 'return'], ['zero', '0'], ['minus', '-'],
    ['long', 'long'], ['dot', '.'], ['vptr', '_vptr.'], ['vtab', 'vtable for '], ['set', '='], ['plus', '+'],
    ['addr', '& address'], ['del', 'deleting '], ['pv', '__cxa_pure_virtual'], ['const', 'const'], ['volat', 'volatile'],
    ['dflt', 'default'], ['dots', '...'], ['base', 'base'], ['static', 'static'], ['self', 'self'], ['selfc', 'self:']);
my @msgs = (['tva', 'ttpc: not yet: a thunk of a variadic function (its arguments cannot be passed on):\x20'],
    ['tmany', 'ttpc: more than 255 children in a class with its thunks, a vtable or a constructor with its vptr stores:\x20'],
    ['tdeep', 'ttpc: more than 30 levels of base classes:\x20'],
    ['ttab', 'ttpc: more than 16384 vtables of base subobjects, or 4096 thunks in one class\'s:\x20'],
    ['tnob', 'ttpc: a class whose base is not on the page:\x20'],
    ['tbig', 'ttpc: a vtable over 999 entries:\x20']);
my (%off, %len);
my $o = 0;
for my $w (@words) { $off{$w->[0]} = $o; $len{$w->[0]} = length $w->[1]; $o += length $w->[1] }
my $wtext = join '', map { $_->[1] } @words;
$wtext =~ s/:/\\x3a/g;
$wtext =~ s/ /\\x20/g;
my $data = "      cxt_s:\n        ascii\n          $wtext\n";
for my $m (@msgs) {
    die "$0: the text key $m->[0] twice\n" if exists $off{$m->[0]};
    (my $plain = $m->[1]) =~ s/\\x20/ /g;
    $plain =~ s/\\'/'/g;
    $off{$m->[0]} = $o; $len{$m->[0]} = length $plain; $o += length $plain;
    (my $a = $m->[1]) =~ s/:\\x20$/\\x3a\\x20/;
    $data .= "        ascii\n          $a\n";
}
$data .= "      align\n        8\n";
sub txt { my ($w, $p, $l) = @_; "la cxt_s $p\naddi $off{$w} $p $p\nli $len{$w} $l\n" }
sub msg { my ($m, $node) = @_; "la cxt_s a1\naddi $off{$m} a1 a1\nli $len{$m} a2\nld NODE_content $node a3\nlbu NODE_content_len $node a4\ncall die_name\n" }
# a leaf of the word $w added to the node in $n
sub leaf { my ($w, $n) = @_; txt($w, 'a0', 'a1') . "call cxvleaf\nmv a0 a1\nmv $n a0\ncall cxvadd\n" }
# a new node of the word $w with room for $k children, in $r
sub node { my ($w, $k, $r) = @_; txt($w, 'a0', 'a1') . "li $k a2\ncall cxvnode\nmv a0 $r\n" }

# cxt_cv: the vtable node cxtsec adds to; cxt_ps: the way from the class down (16 bytes a level: a struct's node, its
# cxv_st entry); cxt_np, cxt_pt: the thunks to make (48 bytes: P, L, the overrider's own name and length, the thunk's
# own name and length); cxt_n, cxt_tab: each base subobject's vtable (24 bytes: the class's node, the struct holding
# the subobject's vptr, its group's first slot in the class's vtable)
once(\$t, "\n4:\n", "\n4:\n  cxt_cv:\n    reserve\n      8\n  cxt_ps:\n    reserve\n      512\n  cxt_np:\n    reserve\n      8\n  cxt_pt:\n    reserve\n      196608\n  cxt_n:\n    reserve\n      8\n  cxt_tab:\n    reserve\n      393216\n", 'layer 4');

# ---- P2: layout, names, conversions --------------------------------------------------
my $p = cfn('cxtty', "the type a0 of the base node a0 (base / (whole /) B), 0 if it names none; a1 1 where whole", "
    enter5
    mv a0 t0
    ld NODE_children t0 s4
    lbu NODE_children_len t0 t1
    slli 3 t1 t1
    add t1 s4 s5
    li 0 s7
    ld 0 s4 a0
    lbu NODE_children_len a0 t0
    bnez TY3 t0
    lbu NODE_content_len a0 t0
    li 5 t1
    bne rel:TY3 t1 t0
    ld NODE_content a0 a0
    li 5 a1
    la cxb_s a2
    addi 4 a2 a2
    li 5 a3
    call streq
    beqz TY3 a0
    addi 8 s4 s4
    li 1 s7
TY3:
    mv s4 a0
    mv s5 a1
    call typerun
    bgez TY4 a0
    li 0 a0
TY4:
    mv s7 a1
    leave5
", 6)
. cfn('cxtlay', "the base node a0 laid out at the bit a1 (fields' walk so far): a0 the walk's bit after it, a1 its alignment, a2 its offset in bytes:\nat its alignment after the bytes so far, taking its data size (its whole size where whole); an empty one at 0, taking none", "
    enter5
    mv a0 s4
    mv a1 s5
    call cxtty
    bnez TL1 a0
    mv s4 a0
    call bad
TL1:
    mv a0 s6
    mv a1 s7
    call talign
    mv a0 s4
    mv s6 a0
    bnez TLW s7
    ld TY_base a0 a0
    li 0 a1
    li -1 a2
    call fields
    mv a3 a0
    j TLS
TLW:
    call tsize
TLS:
    li 0 a2
    beqz TL9 a0
    srli 3 s5 t0
    add s4 t0 t0
    addi -1 t0 t0
    neg s4 t1
    and t1 t0 a2
    add a2 a0 t0
    slli 3 t0 s5
TL9:
    mv s5 a0
    mv s4 a1
    leave5
", 6)
. cfn('cxtsz', "the type a0 of the base node a0 (0 if none) and a1 the bytes it takes in its class (as cxtlay lays it out)", "
    enter2
    call cxtty
    beqz TZ9 a0
    mv a0 s4
    bnez TZW a1
    ld TY_base a0 a0
    li 0 a1
    li -1 a2
    call fields
    mv a3 a1
    mv s4 a0
    leave2
TZW:
    call tsize
    mv a0 a1
    mv s4 a0
    leave2
TZ9:
    li 0 a1
    leave2
", 6)
. cfn('cxtoffn', "the offset a0 of the subobject of the class named a1 (a2 bytes) in an object of the struct type a0 (itself 0, else its bases' in their order), -1 if none; a1 its type", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    ld TY_base s4 t0
    lbu NODE_content_len t0 a1
    addi -1 a1 a1
    bne rel:TO1 s6 a1
    ld NODE_content t0 a0
    mv s5 a2
    mv s6 a3
    call streq
    beqz TO1 a0
    li 0 a0
    mv s4 a1
    leave8
TO1:
    ld TY_base s4 t0
    ld NODE_children t0 s7
    lbu NODE_children_len t0 s8
    li 0 s9
TO2:
    li -1 a0
    beqz TO9 s8
    ld 0 s7 a0
    call cxbis
    beqz TO3 a0
    ld 0 s7 a0
    mv s9 a1
    call cxtlay
    mv a0 s9
    mv a2 s10
    ld 0 s7 a0
    call cxtty
    beqz TO3 a0
    mv s5 a1
    mv s6 a2
    call cxtoffn
    bltz TO3 a0
    add s10 a0 a0
    leave8
TO3:
    addi 8 s7 s7
    addi -1 s8 s8
    j TO2
TO9:
    leave8
", 6)
. cfn('cxtisb', "1 if the text a1 (a2 bytes) names a base of the struct node a0 (the last child of one of its base nodes): the same, or (a3 1) followed by a space (a constructor's variant name), else 0", "
    enter8
    mv a1 s5
    mv a2 s6
    mv a3 s9
    ld NODE_children a0 s7
    lbu NODE_children_len a0 s8
TI1:
    li 0 a0
    beqz TI9 s8
    ld 0 s7 a0
    addi 8 s7 s7
    addi -1 s8 s8
    call cxbis
    beqz TI1 a0
    ld -8 s7 t0
    lbu NODE_children_len t0 t1
    ld NODE_children t0 t2
    slli 3 t1 t1
    add t1 t2 t2
    ld -8 t2 t0
    ld NODE_content t0 s10
    lbu NODE_content_len t0 s11
    beq rel:TI2 s6 s11
    beqz TI1 s9
    bgeu rel:TI1 s6 s11
    add s11 s5 t0
    lbu 0 t0 t0
    li 32 t1
    bne rel:TI1 t1 t0
TI2:
    mv s5 a0
    mv s11 a1
    mv s10 a2
    mv s11 a3
    call streq
    beqz TI1 a0
TI9:
    leave8
", 6)
. cfn('cxtsptr', "the struct type a0's address points to, where a0 is an address of a struct; else 0", "
    enter1
    mv a0 s4
    call isaddr
    beqz TR9 a0
    mv s4 a0
    call tbase
    mv a0 s4
    bltz TR8 a0
    call isstruct
    beqz TR8 a0
    mv s4 a0
    leave1
TR8:
    li 0 a0
TR9:
    leave1
", 6)
. cfn('cxtup', "V, of the type a0, as the type a1: an address of a class as one of its base (its offset added) or the base's as the class's (taken away), 0 kept 0, V then of the type a1; else nothing", "
    enter8
    mv a0 s4
    mv a1 s5
    beq rel:TP9 s5 s4
    mv s4 a0
    call cxtsptr
    mv a0 s6
    beqz TP9 s6
    mv s5 a0
    call cxtsptr
    mv a0 s7
    beqz TP9 s7
    ld TY_base s6 t0
    ld TY_base s7 t1
    beq rel:TP9 t1 t0
    mv s6 a0
    ld TY_base s7 t0
    ld NODE_content t0 a1
    lbu NODE_content_len t0 a2
    addi -1 a2 a2
    call cxtoffn
    blez TPD a0
    j TPU
TPD:
    mv s7 a0
    ld TY_base s6 t0
    ld NODE_content t0 a1
    lbu NODE_content_len t0 a2
    addi -1 a2 a2
    call cxtoffn
    blez TP9 a0
    neg a0 a0
TPU:
    mv a0 s8
    call push
    la cc_bool a0
    call seq
    mv s8 a0
    li R_t1 a1
    call li
    la cc_mul_a0_t1 a0
    call seq
    call popt0
    la cc_add_t0 a0
    call seq
    mv s5 a0
    call setty
TP9:
    leave8
", 6)
. cfn('cxtinto', "a method's call on the path a0, a1 arguments, its fake call node a2: where the path is the one node to build in place (cxm_into: a declaration's,\na return's) and ends with the call, the place is the call's (cxm_into's node the fake node, which call's cxmintoc and cxvcall's look for)", "
    la cxm_into t0
    ld 0 t0 t1
    beqz TJ9 t1
    bne rel:TJ9 t1 a0
    ld 8 t0 t1
    beqz TJ9 t1
    la ccs t3
    ld CC_cur t3 t4
    ld CC_end t3 t5
    slli 3 a1 t6
    add t6 t4 t4
    beq rel:TJ1 t4 t5
    addi 8 t4 t4
    bne rel:TJ9 t4 t5
TJ1:
    sd 0 a2 t0
TJ9:
    ret
", 6)
. cfn('cxtthis', "the call of the method a1 on an object of the struct type a0 whose address V holds: V moved to the subobject of the class its this: names (a base's method); a0 that class's type (else a0 kept)", "
    enter8
    mv a0 s4
    mv a1 s5
    ld NODE_children s5 s6
    lbu NODE_children_len s5 s7
TT1:
    beqz TT9 s7
    ld 0 s6 s8
    addi 8 s6 s6
    addi -1 s7 s7
    lbu NODE_children_len s8 t0
    beqz TT1 t0
    ld NODE_content s8 a0
    lbu NODE_content_len s8 a1
    la cxt2_s a2
    li 5 a3
    call streq
    beqz TT1 a0
    ld NODE_children s8 t0
    ld 0 t0 t0
    mv s4 a0
    ld NODE_content t0 a1
    lbu NODE_content_len t0 a2
    call cxtoffn
    blez TT9 a0
    mv a1 s9
    call cxnaddk
    mv s9 a0
    leave8
TT9:
    mv s4 a0
    leave8
", 6);
# cxbfind: each base in its order, at its offset
my $bf = cfn('cxbfind', "fields' name a1 (a2 bytes) that the struct node a0 has not: its bases', in their order (fields of a base's node, at its offset plus the field's: a0);\na2 0 where it has no base, a1 is 0 (an index), or no base has one of that name", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    li 0 a2
    beqz BF9 s5
    ld NODE_children s4 s7
    lbu NODE_children_len s4 s8
    li 0 s9
BF1:
    li 0 a2
    beqz BF9 s8
    ld 0 s7 a0
    call cxbis
    beqz BF3 a0
    ld 0 s7 a0
    mv s9 a1
    call cxtlay
    mv a0 s9
    mv a2 s10
    ld 0 s7 a0
    call cxtty
    beqz BF3 a0
    ld TY_base a0 a0
    mv s5 a1
    mv s6 a2
    call fields
    beqz BF3 a2
    add s10 a0 a0
    leave8
BF3:
    addi 8 s7 s7
    addi -1 s8 s8
    j BF1
BF9:
    leave8
", 6);
repl('cxbfind', $bf);
my $data2 = "      cxt2_s:\n        ascii\n          this\\x3a\n      align\n        8\n";

# ---- P0: the vtables of base subobjects, their thunks, their vptrs' stores -----------
my $p0 = cfn('cxtisbn', "1 if the node a0 is a base node (base with children), else 0 (P0's cxbis)", "
    enter1
    mv a0 s4
    li 0 a0
    lbu NODE_children_len s4 t0
    beqz TJ9 t0
    mv s4 a0
" . txt('base', 'a1', 'a2') . "
    call cxmword
TJ9:
    leave1
", 6)
. cfn('cxtisb0', "1 if the text a1 (a2 bytes) names a base of the struct node a0 (P0's, as cxtisb) (the last child of one of its base nodes): the same, or (a3 1) followed by a space (a constructor's variant name), else 0", "
    enter8
    mv a1 s5
    mv a2 s6
    mv a3 s9
    ld NODE_children a0 s7
    lbu NODE_children_len a0 s8
TI1:
    li 0 a0
    beqz TI9 s8
    ld 0 s7 a0
    addi 8 s7 s7
    addi -1 s8 s8
    call cxtisbn
    beqz TI1 a0
    ld -8 s7 t0
    lbu NODE_children_len t0 t1
    ld NODE_children t0 t2
    slli 3 t1 t1
    add t1 t2 t2
    ld -8 t2 t0
    ld NODE_content t0 s10
    lbu NODE_content_len t0 s11
    beq rel:TI2 s6 s11
    beqz TI1 s9
    bgeu rel:TI1 s6 s11
    add s11 s5 t0
    lbu 0 t0 t0
    li 32 t1
    bne rel:TI1 t1 t0
TI2:
    mv s5 a0
    mv s11 a1
    mv s10 a2
    mv s11 a3
    call streq
    beqz TI1 a0
TI9:
    leave8
", 6)
. cfn('cxtisva', "1 if the function a0 is variadic (a leaf ... among its children), else 0", "
    enter3
    ld NODE_children a0 s4
    lbu NODE_children_len a0 s5
TX1:
    li 0 a0
    beqz TX9 s5
    ld 0 s4 a0
    addi 8 s4 s4
    addi -1 s5 s5
    lbu NODE_children_len a0 t0
    bnez TX1 t0
" . txt('dots', 'a1', 'a2') . "
    call cxmword
    beqz TX1 a0
TX9:
    leave3
", 6)
. cfn('cxtisprm', "1 if the node a0 is a parameter's shape: name: with a type run alone (const or volatile, a type, * pointer, & reference or && moved), or then default and a value; else 0", "
    enter5
    mv a0 s4
    li 0 a0
    lbu NODE_children_len s4 s5
    beqz TQ9 s5
    lbu NODE_content_len s4 t0
    ld NODE_content s4 t1
    add t0 t1 t1
    lbu -1 t1 t1
    li 58 t2
    bne rel:TQ9 t2 t1
    ld NODE_children s4 s6
    li 0 s7
TQ1:
    bgeu rel:TQ2 s5 s7
    slli 3 s7 t0
    add t0 s6 t0
    ld 0 t0 t0
    lbu NODE_children_len t0 t0
    li 0 a0
    bnez TQ9 t0
    addi 1 s7 s7
    j TQ1
TQ2:
    li 0 s7
TQ3:
    li 0 a0
    bgeu rel:TQ9 s5 s7
    slli 3 s7 t0
    add t0 s6 t0
    ld 0 t0 a0
" . txt('const', 'a1', 'a2') . "
    call cxmword
    bnez TQ4 a0
    slli 3 s7 t0
    add t0 s6 t0
    ld 0 t0 a0
" . txt('volat', 'a1', 'a2') . "
    call cxmword
    beqz TQ5 a0
TQ4:
    addi 1 s7 s7
    j TQ3
TQ5:
    addi 1 s7 s7
TQ6:
    li 1 a0
    bgeu rel:TQ9 s5 s7
    slli 3 s7 t0
    add t0 s6 t0
    ld 0 t0 a0
    call cxrptrw
    beqz TQ7 a0
    addi 1 s7 s7
    j TQ6
TQ7:
    slli 3 s7 t0
    add t0 s6 t0
    ld 0 t0 a0
" . txt('dflt', 'a1', 'a2') . "
    call cxmword
TQ9:
    leave5
", 6)
. cfn('cxtbnode', "the struct node on the page of the class the base node a0 names (its last child)", "
    enter1
    mv a0 s4
    lbu NODE_children_len a0 t0
    ld NODE_children a0 t1
    slli 3 t0 t0
    add t0 t1 t1
    ld -8 t1 s4
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    la cxv_root t0
    ld 0 t0 a2
    call cxvfind
    beqz TBX a0
    leave1
TBX:
" . msg('tnob', 's4'), 6)
. cfn('cxtallb', "each base of the struct a0 worked out (cxvinfo) before the struct, so that cxtsec reads their entries", "
    enter3
    ld NODE_children a0 s4
    lbu NODE_children_len a0 s5
TA1:
    beqz TA9 s5
    ld 0 s4 a0
    call cxtisbn
    beqz TA2 a0
    ld 0 s4 a0
    call cxtbnode
    call cxvinfo
TA2:
    addi 8 s4 s4
    addi -1 s5 s5
    j TA1
TA9:
    leave3
", 6)
. cfn('cxtins', "the node a1 put into the node a0's children at the index a2 (a new child array)", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    lbu NODE_children_len s4 s7
    li 255 t0
    bgeu rel:TNX t0 s7
    addi 1 s7 a0
    slli 3 a0 a0
    call cxmptrs
    mv a0 s8
    ld NODE_children s4 t1
    li 0 t2
TN1:
    bgeu rel:TN2 s6 t2
    slli 3 t2 t3
    add t3 t1 t4
    ld 0 t4 t4
    add t3 s8 t5
    sd 0 t4 t5
    addi 1 t2 t2
    j TN1
TN2:
    slli 3 s6 t3
    add t3 s8 t5
    sd 0 s5 t5
TN3:
    bgeu rel:TN4 s7 t2
    slli 3 t2 t3
    add t3 t1 t4
    ld 0 t4 t4
    addi 8 t3 t3
    add t3 s8 t5
    sd 0 t4 t5
    addi 1 t2 t2
    j TN3
TN4:
    sd NODE_children s8 s4
    addi 1 s7 s7
    sb NODE_children_len s7 s4
    leave8
TNX:
" . msg('tmany', 's4'), 6)
. cfn('cxtadd', "the node a1 added as the last child of the node a0 (a new child array)", "
    lbu NODE_children_len a0 a2
    j cxtins
", 6)
. cfn('cxtcopy', "a0 a new copy of the node a0 and all below it", "
    enter5
    mv a0 s4
    lbu NODE_children_len s4 s6
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    bnez TC0 s6
    call cxvleaf
    leave5
TC0:
    mv s6 a2
    call cxvnode
    mv a0 s5
    li 0 s7
TC1:
    bgeu rel:TC9 s6 s7
    ld NODE_children s4 t0
    slli 3 s7 t1
    add t1 t0 t0
    ld 0 t0 a0
    call cxtcopy
    mv a0 a1
    mv s5 a0
    call cxvadd
    addi 1 s7 s7
    j TC1
TC9:
    mv s5 a0
    leave5
", 6)
. cfn('cxtchild', "the child of the node a0 named a1 (a2 bytes) and a colon, else 0", "
    enter5
    mv a1 s5
    mv a2 s6
    ld NODE_children a0 s7
    lbu NODE_children_len a0 s8
TH1:
    li 0 a0
    beqz TH9 s8
    ld 0 s7 s4
    addi 8 s7 s7
    addi -1 s8 s8
    lbu NODE_content_len s4 t0
    addi -1 t0 a1
    bne rel:TH1 s6 a1
    ld NODE_content s4 a0
    add a1 a0 t1
    lbu 0 t1 t1
    li 58 t2
    bne rel:TH1 t2 t1
    mv s5 a2
    mv s6 a3
    call streq
    beqz TH1 a0
    mv s4 a0
TH9:
    leave5
", 6)
. cfn('cxtsec', "the class a0 (its entry a1), its vtable a2: a group of each base subobject's vtable added after its own, noted in cxt_tab, the array's count made the new one; a0 the vtable", "
    enter5
    mv a0 s4
    mv a1 s5
    mv a2 s6
    la cxt_cv t0
    sd 0 s6 t0
    la cxt_np t0
    sd 0 zero t0
    mv s4 a0
    mv s5 a1
    li 0 a2
    call cxtwalk
    lbu NODE_children_len s6 a0
    addi -2 a0 a0
    li 1000 t0
    bgeu rel:TSX t0 a0
    call cxvnum
    ld NODE_children s6 t0
    ld 8 t0 t0
    ld NODE_children t0 t1
    sd 16 a0 t1
    mv s6 a0
    leave5
TSX:
" . msg('tbig', 's4'), 6)
. cfn('cxtwalk', "the struct a0 (its entry a1) at the level a2 of cxt_ps: each dynamic base that is not its first a group of cxt_cv (cxtgroup); each dynamic base walked so too", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s7
    li 30 t0
    bgeu rel:TWX t0 s7
    la cxt_ps t0
    slli 4 s7 t1
    add t1 t0 t0
    sd 0 s4 t0
    sd 8 s5 t0
    ld NODE_children s4 s8
    lbu NODE_children_len s4 s9
    li 0 s11
TW1:
    beqz TW9 s9
    ld 0 s8 a0
    call cxtisbn
    beqz TW8 a0
    ld 0 s8 a0
    call cxtbnode
    mv a0 s10
    call cxvinfo
    mv a0 s6
    ld 16 s6 t0
    beqz TW7 t0
    beqz TW6 s11
    la cxt_ps t0
    addi 1 s7 t1
    slli 4 t1 t1
    add t1 t0 t0
    sd 0 s10 t0
    sd 8 s6 t0
    addi 1 s7 a0
    call cxtgroup
TW6:
    mv s10 a0
    mv s6 a1
    addi 1 s7 a2
    call cxtwalk
TW7:
    addi 1 s11 s11
TW8:
    addi 8 s8 s8
    addi -1 s9 s9
    j TW1
TW9:
    leave8
TWX:
" . msg('tdeep', 's4'), 6)
. cfn('cxtgroup', "the vtable group of the subobject at the level a0 of cxt_ps (L, the class at its level 0 the most derived): its offset to top, 0, L's slots (cxtslot) added to cxt_cv; noted in cxt_tab", "
    enter8
    mv a0 s4
    la cxt_ps t0
    slli 4 s4 t1
    add t1 t0 t0
    ld 0 t0 s5
    ld 8 t0 s6
    la cxt_cv t0
    ld 0 t0 s8
    la cxt_n t0
    ld 0 t0 t1
    li32 16384 t2
    bgeu rel:TGX t2 t1
    la cxt_tab t2
    li 24 t3
    mul t3 t1 t3
    add t3 t2 t2
    la cxt_ps t3
    ld 0 t3 t3
    sd 0 t3 t2
    ld 32 s6 t3
    sd 8 t3 t2
    lbu NODE_children_len s8 t3
    sd 16 t3 t2
    addi 1 t1 t1
    sd 0 t1 t0
    la cxt_ps t0
    ld 0 t0 a0
    ld 32 s6 a1
    call cxtott
    mv a0 a1
    mv s8 a0
    call cxtadd
" . txt('zero', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    mv s8 a0
    call cxtadd
    li 0 s9
TG1:
    ld 16 s6 t0
    bgeu rel:TG9 t0 s9
    mv s4 a0
    mv s9 a1
    call cxtslot
    mv a0 s10
" . node('colon', 2, 's11') . "
    mv s11 a0
    mv s10 a1
    call cxvadd
" . leaf('addr', 's11') . "
    mv s8 a0
    mv s11 a1
    call cxtadd
    addi 1 s9 s9
    j TG1
TG9:
    leave8
TGX:
" . msg('ttab', 's5'), 6)
. cfn('cxtott', "a0 the offset to top of the class a0's subobject whose vptr the struct a1 holds: : / 0 / - / cast / long / : (cast / S * pointer / 0 / . / _vptr.R) / & address", "
    enter8
    mv a0 s4
    mv a1 s5
" . node('colon', 5, 's6') . leaf('zero', 's6') . leaf('minus', 's6') . node('cast', 1, 's7') . leaf('long', 's7') . "
    mv s6 a0
    mv s7 a1
    call cxvadd
" . node('colon', 4, 's7') . node('cast', 2, 's8') . "
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    addi -1 a1 a1
    call cxvleaf
    mv a0 a1
    mv s8 a0
    call cxvadd
" . leaf('ptr', 's8') . "
    mv s7 a0
    mv s8 a1
    call cxvadd
" . leaf('zero', 's7') . leaf('dot', 's7') . txt('vptr', 'a0', 'a1') . "
    ld NODE_content s5 a2
    lbu NODE_content_len s5 a3
    addi -1 a3 a3
    mv s5 a4
    call cxvcat
    call cxvleaf
    mv a0 a1
    mv s7 a0
    call cxvadd
    mv s6 a0
    mv s7 a1
    call cxvadd
" . leaf('addr', 's6') . "
    mv s6 a0
    leave8
", 6)
. cfn('cxtslot', "the leaf of slot a1 of the subobject at the level a0 of cxt_ps (L): the function of the slot's name that the first class on the way down to L declares,\nits thunk where that class is not L (cxtthunk); else L's own slot's (a pure one's too)", "
    enter8
    mv a0 s4
    mv a1 s5
    la cxt_ps t0
    slli 4 s4 t1
    add t1 t0 t0
    ld 8 t0 s6
    ld 24 s6 t0
    li 24 t1
    mul t1 s5 t1
    add t1 t0 s7
    ld 8 s7 s8
    ld 16 s7 s9
    li 0 s11
    bnez TS1 s9
    ld -16 s7 s8
    ld -8 s7 s9
    li 1 s11
TS1:
    li 0 s10
TS2:
    bgeu rel:TS8 s4 s10
    la cxt_ps t0
    slli 4 s10 t1
    add t1 t0 t0
    ld 0 t0 a0
    ld 8 t0 a1
    mv s8 a2
    mv s9 a3
    mv s11 a4
    call cxtover
    bgez TS3 a0
    addi 1 s10 s10
    j TS2
TS3:
    la cxt_ps t0
    slli 4 s10 t1
    add t1 t0 t0
    ld 0 t0 s5
    ld 8 t0 t1
    ld 24 t1 t1
    li 24 t2
    mul t2 a0 t2
    add t2 t1 s7
    ld 0 s7 s10
    ld NODE_content s10 a0
    lbu NODE_content_len s10 a1
" . txt('pv', 'a2', 'a3') . "
    call streq
    bnez TS7 a0
    ld 8 s7 a2
    ld 16 s7 a3
    beqz TS4 s11
" . txt('del', 'a0', 'a1') . "
    ld -16 s7 a2
    ld -8 s7 a3
    mv s5 a4
    call cxvcat
    mv a0 a2
    mv a1 a3
TS4:
    mv s5 a0
    la cxt_ps t0
    slli 4 s4 t1
    add t1 t0 t0
    ld 0 t0 a1
    call cxtthunk
    leave8
TS7:
    mv s10 a0
    leave8
TS8:
    ld 0 s7 a0
    leave8
", 6)
. cfn('cxtover', "the slot (its index) of the struct a0 (its entry a1) for the function named a2 (a3 bytes; a destructor's ~..., a4 1 its deleting one) where the struct declares it (a child of that name), else -1", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    mv a4 s8
    lbu 0 s6 t0
    li 126 t1
    beq rel:TV5 t1 t0
    mv s4 a0
    mv s6 a1
    mv s7 a2
    call cxtchild
    beqz TV0 a0
    li 0 s11
TV2:
    ld 16 s5 t0
    li -1 a0
    bgeu rel:TV9 t0 s11
    ld 24 s5 t0
    li 24 t1
    mul t1 s11 t1
    add t1 t0 t0
    ld 16 t0 t1
    bne rel:TV3 s7 t1
    ld 8 t0 a0
    mv s7 a1
    mv s6 a2
    mv s7 a3
    call streq
    bnez TV4 a0
TV3:
    addi 1 s11 s11
    j TV2
TV4:
    mv s11 a0
    leave8
TV0:
    li -1 a0
    leave8
TV5:
    ld NODE_children s4 s9
    lbu NODE_children_len s4 s10
TV6:
    li -1 a0
    beqz TV9 s10
    ld 0 s9 t0
    addi 8 s9 s9
    addi -1 s10 s10
    lbu NODE_children_len t0 t1
    lbu NODE_content_len t0 t1
    li 2 t2
    bltu rel:TV6 t2 t1
    ld NODE_content t0 t2
    lbu 0 t2 t3
    li 126 t4
    bne rel:TV6 t4 t3
    add t1 t2 t2
    lbu -1 t2 t3
    li 58 t4
    bne rel:TV6 t4 t3
    li 0 s11
TV7:
    ld 16 s5 t0
    li -1 a0
    bgeu rel:TV9 t0 s11
    ld 24 s5 t0
    li 24 t1
    mul t1 s11 t1
    add t1 t0 t0
    ld 16 t0 t1
    beqz TV8 t1
    ld 8 t0 t2
    lbu 0 t2 t2
    li 126 t3
    bne rel:TV8 t3 t2
    add s8 s11 a0
    leave8
TV8:
    addi 1 s11 s11
    j TV7
TV9:
    leave8
", 6)
. cfn('cxtthunk', "a0 the leaf P::thunk L f of the struct P a0's thunk for its subobject of the struct L a1, of its method f (a2, a3 bytes); the thunk noted in cxt_pt to make", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
" . txt('thk', 'a0', 'a1') . "
    ld NODE_content s5 a2
    lbu NODE_content_len s5 a3
    addi -1 a3 a3
    mv s4 a4
    call cxvcat
" . txt('sp', 'a2', 'a3') . "
    mv s4 a4
    call cxvcat
    mv s6 a2
    mv s7 a3
    mv s4 a4
    call cxvcat
    mv a0 s8
    mv a1 s9
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    addi -1 a1 a1
" . txt('cc', 'a2', 'a3') . "
    mv s4 a4
    call cxvcat
    mv s8 a2
    mv s9 a3
    mv s4 a4
    call cxvcat
    call cxvleaf
    mv a0 s10
    la cxt_np t0
    ld 0 t0 t1
    li32 4096 t2
    bgeu rel:THX t2 t1
    la cxt_pt t2
    li 48 t3
    mul t3 t1 t3
    add t3 t2 t2
    sd 0 s4 t2
    sd 8 s5 t2
    sd 16 s6 t2
    sd 24 s7 t2
    sd 32 s8 t2
    sd 40 s9 t2
    addi 1 t1 t1
    sd 0 t1 t0
    mv s10 a0
    leave8
THX:
" . msg('ttab', 's4'), 6)
. cfn('cxtmkall', "the thunks cxt_pt notes made (cxtmk), cxt_pt emptied", "
    enter3
    la cxt_np t0
    ld 0 t0 s4
    la cxt_pt s5
TK1:
    beqz TK9 s4
    ld 0 s5 a0
    ld 8 s5 a1
    ld 16 s5 a2
    ld 24 s5 a3
    ld 32 s5 a4
    ld 40 s5 a5
    call cxtmk
    addi 48 s5 s5
    addi -1 s4 s4
    j TK1
TK9:
    la cxt_np t0
    sd 0 zero t0
    leave3
", 6)
. cfn('cxtmk', "the thunk named a4 (a5 bytes) of the struct P a0 for its subobject of the struct L a1, of its method a2 (a3 bytes), a new method of P where it has none of that name:\nthe method's type run and parameters, then the call of P::f with this cast from L's address to P's, and the parameters: returned (a void function's alone)", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    mv a3 s7
    mv a4 s8
    mv a5 s9
    mv s4 a0
    mv s8 a1
    mv s9 a2
    call cxtchild
    bnez TM9 a0
    mv s4 a0
    mv s6 a1
    mv s7 a2
    call cxtchild
    beqz TM9 a0
    mv a0 s10
    call cxtisva
    bnez TMV a0
    addi -80 sp sp
    ld NODE_children s10 s11
    lbu NODE_children_len s10 t0
    sd 48 t0 sp
    li 0 t1
TM1:
    ld 48 sp t0
    bgeu rel:TM2 t0 t1
    slli 3 t1 t2
    add t2 s11 t2
    ld 0 t2 a0
    lbu NODE_children_len a0 t3
    bnez TM2 t3
    sd 0 t1 sp
    call cxvmark
    ld 0 sp t1
    beqz TM2 a0
    addi 1 t1 t1
    j TM1
TM2:
    sd 0 t1 sp
    sd 8 t1 sp
    li 1 t0
    sd 24 t0 sp
    lbu 0 s6 t3
    li 126 t4
    beq rel:TM5 t4 t3
    sd 24 zero sp
    ld 48 sp t0
    bgeu rel:TM5 t0 t1
    slli 3 t1 t2
    add t2 s11 t2
    ld 0 t2 a0
" . txt('const', 'a1', 'a2') . "
    call cxmword
    ld 8 sp t1
    beqz TM3 a0
    addi 1 t1 t1
TM3:
    addi 1 t1 t1
    sd 8 t1 sp
TM4:
    ld 8 sp t1
    ld 48 sp t0
    bgeu rel:TM5 t0 t1
    slli 3 t1 t2
    add t2 s11 t2
    ld 0 t2 a0
    lbu NODE_children_len a0 t3
    bnez TM5 t3
    call cxrptrw
    beqz TM5 a0
    ld 8 sp t1
    addi 1 t1 t1
    sd 8 t1 sp
    j TM4
TM5:
    ld 24 sp t0
    bnez TM6 t0
    ld 8 sp t1
    addi -1 t1 t1
    slli 3 t1 t1
    add t1 s11 t1
    ld 0 t1 a0
" . txt('void', 'a1', 'a2') . "
    call cxmword
    sd 24 a0 sp
TM6:
    ld 8 sp t1
    sd 16 t1 sp
    lbu 0 s6 t3
    li 126 t4
    beq rel:TM8 t4 t3
TM7:
    ld 16 sp t1
    ld 48 sp t0
    bgeu rel:TM8 t0 t1
    slli 3 t1 t2
    add t2 s11 t2
    ld 0 t2 a0
    call cxtisprm
    beqz TM8 a0
    ld 16 sp t1
    addi 1 t1 t1
    sd 16 t1 sp
    j TM7
TM8:
    ld 16 sp t0
    ld 8 sp t1
    sub t1 t0 t0
    sd 40 t0 sp
    mv s8 a0
    mv s9 a1
" . txt('colon', 'a2', 'a3') . "
    mv s4 a4
    call cxvcat
    ld 8 sp t0
    ld 0 sp t1
    sub t1 t0 t0
    ld 40 sp t1
    add t1 t0 t0
    addi 4 t0 a2
    call cxvnode
    sd 32 a0 sp
" . txt('static', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    ld 32 sp a0
    call cxvadd
    lbu 0 s6 t3
    li 126 t4
    bne rel:TMA t4 t3
" . txt('void', 'a0', 'a1') . "
    call cxvleaf
    mv a0 a1
    ld 32 sp a0
    call cxvadd
TMA:
    ld 0 sp t1
    sd 56 t1 sp
TMB:
    ld 56 sp t1
    ld 8 sp t0
    bgeu rel:TMS t0 t1
    ld 0 sp t0
    bne rel:TMB2 t0 t1
    slli 3 t1 t2
    add t2 s11 t2
    ld 0 t2 a0
" . txt('const', 'a1', 'a2') . "
    call cxmword
    bnez TMB1 a0
TMB2:
    ld 56 sp t1
    slli 3 t1 t2
    add t2 s11 t2
    ld 0 t2 a0
    call cxtcopy
    mv a0 a1
    ld 32 sp a0
    call cxvadd
TMB1:
    ld 56 sp t1
    addi 1 t1 t1
    sd 56 t1 sp
    j TMB
TMS:
" . node('selfc', 2, 's8') . leaf('void', 's8') . leaf('ptr', 's8') . "
    ld 32 sp a0
    mv s8 a1
    call cxvadd
TMS1:
    ld 56 sp t1
    ld 16 sp t0
    bgeu rel:TMC t0 t1
    slli 3 t1 t2
    add t2 s11 t2
    ld 0 t2 a0
    call cxtcopy
    mv a0 a1
    ld 32 sp a0
    call cxvadd
    ld 56 sp t1
    addi 1 t1 t1
    sd 56 t1 sp
    j TMS1
TMC:
" . node('cast', 2, 's8') . "
    ld NODE_content s5 a0
    lbu NODE_content_len s5 a1
    addi -1 a1 a1
    call cxvleaf
    mv a0 a1
    mv s8 a0
    call cxvadd
" . leaf('ptr', 's8') . node('colon', 2, 's5') . "
    mv s5 a0
    mv s8 a1
    call cxvadd
" . node('colon', 2, 's8') . node('cast', 2, 's9') . leaf('void', 's9') . leaf('ptr', 's9') . "
    mv s8 a0
    mv s9 a1
    call cxvadd
" . leaf('self', 's8') . "
    mv s5 a0
    mv s8 a1
    call cxvadd
" . node('colon', 2, 's9') . node('cast', 2, 's8') . "
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    addi -1 a1 a1
    call cxvleaf
    mv a0 a1
    mv s8 a0
    call cxvadd
" . leaf('ptr', 's8') . "
    mv s9 a0
    mv s8 a1
    call cxvadd
    mv s9 a0
    mv s5 a1
    call cxvadd
    sd 64 s9 sp
    li 9 t0
    bltu rel:TMN t0 s7
    mv s6 a0
    li 9 a1
" . txt('del', 'a2', 'a3') . "
    call streq
    bnez TMG a0
TMN:
    lbu 0 s6 t0
    li 126 t1
    beq rel:TMK t1 t0
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    addi -1 a1 a1
" . txt('cc', 'a2', 'a3') . "
    mv s4 a4
    call cxvcat
    mv s6 a2
    mv s7 a3
    mv s4 a4
    call cxvcat
    ld 40 sp a2
    addi 1 a2 a2
    call cxvnode
    mv a0 s8
    mv s8 a0
    ld 64 sp a1
    call cxvadd
TMP0:
    ld 8 sp t1
    sd 56 t1 sp
TMD:
    ld 56 sp t1
    ld 16 sp t0
    bgeu rel:TME t0 t1
    slli 3 t1 t2
    add t2 s11 t2
    ld 0 t2 t0
    ld NODE_content t0 a0
    lbu NODE_content_len t0 a1
    addi -1 a1 a1
    call cxvleaf
    mv a0 a1
    mv s8 a0
    call cxvadd
    ld 56 sp t1
    addi 1 t1 t1
    sd 56 t1 sp
    j TMD
TME:
    ld 24 sp t0
    mv s8 a1
    bnez TMF t0
" . node('ret', 1, 's9') . "
    mv s9 a0
    mv s8 a1
    call cxvadd
    mv s9 a1
TMF:
    ld 32 sp a0
    call cxvadd
    j TMH
TMK:
    ld NODE_content s4 a0
    lbu NODE_content_len s4 a1
    addi -1 a1 a1
" . txt('cc', 'a2', 'a3') . "
    mv s4 a4
    call cxvcat
    mv s6 a2
    mv s7 a3
    mv s4 a4
    call cxvcat
    li 1 a2
    call cxvnode
    mv a0 s8
    mv s8 a0
    ld 64 sp a1
    call cxvadd
    ld 32 sp a0
    mv s8 a1
    call cxtadd
    j TMH
TMG:
    ld 16 sp t1
    sd 56 t1 sp
TMG1:
    ld 56 sp t1
    ld 48 sp t0
    bgeu rel:TMH t0 t1
    slli 3 t1 t2
    add t2 s11 t2
    ld 0 t2 a0
    call cxtcopy
    mv a0 s8
    ld 64 sp a1
    call cxtsubst
    ld 32 sp a0
    mv s8 a1
    call cxtadd
    ld 56 sp t1
    addi 1 t1 t1
    sd 56 t1 sp
    j TMG1
TMH:
    ld 32 sp a1
    mv s4 a0
    call cxtadd
    addi 80 sp sp
TM9:
    leave8
TMV:
" . msg('tva', 's10'), 6)
. cfn('cxtsubst', "each leaf this below the node a0 (a copy, its own child arrays) made a copy of the node a1", "
    enter5
    mv a0 s4
    mv a1 s5
    li 0 s6
TU1:
    lbu NODE_children_len s4 t0
    bgeu rel:TU9 t0 s6
    ld NODE_children s4 t0
    slli 3 s6 t1
    add t1 t0 s7
    ld 0 s7 a0
    lbu NODE_children_len a0 t0
    beqz TU2 t0
    mv s5 a1
    call cxtsubst
    j TU3
TU2:
    lbu NODE_content_len a0 a1
    ld NODE_content a0 a0
" . txt('this', 'a2', 'a3') . "
    call streq
    beqz TU3 a0
    mv s5 a0
    call cxtcopy
    sd 0 a0 s7
TU3:
    addi 1 s6 s6
    j TU1
TU9:
    leave5
", 6)
. cfn('cxtstores', "the constructor or destructor a0 of the struct a1: the store of each base subobject's vptr (cxt_tab), from its index a2 on", "
    enter8
    mv a0 s4
    mv a1 s5
    mv a2 s6
    la cxt_n t0
    ld 0 t0 s7
    la cxt_tab s8
TS1:
    beqz TS9 s7
    ld 0 s8 t0
    bne rel:TS2 s5 t0
    ld 8 s8 a0
    ld 16 s8 a1
    mv s5 a2
    call cxtset
    mv a0 a1
    mv s4 a0
    mv s6 a2
    call cxtins
    addi 1 s6 s6
TS2:
    addi 24 s8 s8
    addi -1 s7 s7
    j TS1
TS9:
    leave8
", 6)
. cfn('cxtset', "a0 a new node : / _vptr.R / = / vtable for S / + / n (R the struct a0, n a1, S the struct a2)", "
    enter5
    mv a0 s4
    mv a1 s5
    mv a2 s6
" . node('colon', 5, 's7') . txt('vptr', 'a0', 'a1') . "
    ld NODE_content s4 a2
    lbu NODE_content_len s4 a3
    addi -1 a3 a3
    mv s4 a4
    call cxvcat
    call cxvleaf
    mv a0 a1
    mv s7 a0
    call cxvadd
" . leaf('set', 's7') . txt('vtab', 'a0', 'a1') . "
    ld NODE_content s6 a2
    lbu NODE_content_len s6 a3
    addi -1 a3 a3
    mv s6 a4
    call cxvcat
    call cxvleaf
    mv a0 a1
    mv s7 a0
    call cxvadd
" . leaf('plus', 's7') . "
    mv s5 a0
    call cxvnum
    mv a0 a1
    mv s7 a0
    call cxvadd
    mv s7 a0
    leave5
", 6);
once(\$t, "\n      cxmisst:\n", "\n$p0$data      cxmisst:\n", 'cxmisst');
once(\$t, "\n      cxmfind:\n", "\n$p$data2      cxmfind:\n", 'cc cxmfind');

# cxxvirt's vtable is named with its message's text, not vtable for S (its words' key vtab is a message's key too, the
# message's offset taken): the vtable's node and its store named vtable for S, as cxtset and gdb's names
at('cxvtab', "la cxv_s a0\naddi 407 a0 a0\nli 62 a1", "la cxv_s a0\naddi 17 a0 a0\nli 11 a1", 'replace');
at('cxvset', "la cxv_s a0\naddi 407 a0 a0\nli 62 a1", "la cxv_s a0\naddi 17 a0 a0\nli 11 a1", 'replace');

# cxxcast's cxcnot took a cast by name to an address of a class (static cast / B / * pointer) for one to a class value
# (its first word names a struct) and dropped it: one with * pointer in its type run is kept, a conversion
at('cxcnot', "CN3:\nld NODE_children s4 t0\nld 0 t0 a0", "CN3:\nlbu NODE_children_len s4 s6\nld NODE_children s4 s7\nCNP:\nbeqz CNQ s6\nld 0 s7 a0\naddi 8 s7 s7\naddi -1 s6 s6\nlbu NODE_children_len a0 t0\nbnez CNP t0\ncall kwof\nli KW_content t0\nbeq rel:CN0 t0 a0\nj CNP\nCNQ:\nld NODE_children s4 t0\nld 0 t0 a0", 'replace');

# ---- the hooks ----------------------------------------------------------------------
# fields: each base at its offset (cxtlay)
at('cc/fields', "LB:\nmv s4 a0\ncall cxbtype\nbeqz L7 a0\nsd 72 a0 sp\nbnez LBW a1\nld TY_base a0 a0\nli 0 a1\nli -1 a2\ncall fields\nmv a3 a0\nj LBS\nLBW:\ncall tsize\nLBS:\nslli 3 a0 s9\nld 72 sp a0\ncall talign\nble LBA s10 a0\nmv a0 s10\nLBA:",
    "LB:\nld 0 s8 a0\nmv s9 a1\ncall cxtlay\nmv a0 s9\nble LBA s10 a1\nmv a1 s10\nLBA:", 'replace');
# the C ABI's walks: the base node they are at, its bytes
at('cc/rvfl', "FLB:\nld TY_base s4 a0\ncall cxbsz", "FLB:\nmv s10 a0\ncall cxtsz", 'replace');
at('cc/rvfl', "call rvfl\nld TY_base s4 a0\ncall cxbsz", "call rvfl\nmv s10 a0\ncall cxtsz", 'replace');
at('cc/x64eb', "XEB:\nld TY_base s4 a0\ncall cxbsz", "XEB:\nmv s10 a0\ncall cxtsz", 'replace');
at('cc/x64eb', "call x64eb\nld TY_base s4 a0\ncall cxbsz", "call x64eb\nmv s10 a0\ncall cxtsz", 'replace');
at('cc/hfa0', "HFB:\nmv s5 a0\ncall cxbsz", "HFB:\nmv s10 a0\ncall cxtsz", 'replace');
at('cc/cxmnontriv', "NTB:\nld TY_base s4 a0\ncall cxbsz", "NTB:\nmv s10 a0\ncall cxtsz", 'replace');
# cxbmore: a method a base has, each base in its order; a class named by S::f any base's
at('cxbmore', "BMQ:\nmv s5 a0\nj BM4C\nBM4:\nld TY_base s8 a0\ncall cxbtype\nli 0 s4\nbeqz BM9 a0\nBM4C:\nmv a0 s8\nld TY_base a0 t0\nlbu NODE_content_len t0 t1\naddi -1 t1 t1\nbne rel:BM4 s7 t1\nld NODE_content s6 a0\nmv s7 a1\nld NODE_content t0 a2\nmv s7 a3\ncall streq\nbeqz BM4 a0",
    "BMQ:\nmv s5 a0\nld NODE_content s6 a1\nmv s7 a2\ncall cxtoffn\nli 0 s4\nbltz BM9 a0", 'replace');
at('cxbmore', "BM3:\nld TY_base s5 a0\ncall cxbtype\nli 0 s4\nbeqz BM9 a0\nmv s6 a1\ncall cxmfind\nmv a0 s4",
    "BM3:\nld TY_base s5 t0\nld NODE_children t0 s7\nlbu NODE_children_len t0 s8\nli 0 s4\nBM3L:\nbeqz BM9 s8\nld 0 s7 a0\naddi 8 s7 s7\naddi -1 s8 s8\ncall cxbis\nbeqz BM3L a0\nld -8 s7 a0\ncall cxtty\nbeqz BM3L a0\nmv s6 a1\ncall cxmfind\nmv a0 s4\nbeqz BM3L s4", 'replace');
# cxbbare: a constructor's or destructor's call of any base named alone
at('cxbbare', "ld TY_base s6 a0\ncall cxbtype\nbeqz BBZ a0\nld TY_base a0 t0\nld NODE_content t0 a2\nlbu NODE_content_len t0 a3\naddi -1 a3 a3\nld NODE_content s4 a0\nlbu NODE_content_len s4 a1\nlbu 0 a0 t1\nli 126 t2\nbne rel:BB2 t2 t1\naddi 1 a0 a0\naddi -1 a1 a1\nBB2:\nbeqz BB3 a1\nadd a1 a0 t1\nlbu -1 t1 t1\nli 39 t2\nbne rel:BB3 t2 t1\naddi -1 a1 a1\nj BB2\nBB3:\nbne rel:BBZ a3 a1\ncall streq\nbeqz BBZ a0",
    "ld NODE_content s4 a1\nlbu NODE_content_len s4 a2\nlbu 0 a1 t1\nli 126 t2\nbne rel:BB2 t2 t1\naddi 1 a1 a1\naddi -1 a2 a2\nBB2:\nbeqz BB3 a2\nadd a2 a1 t1\nlbu -1 t1 t1\nli 39 t2\nbne rel:BB3 t2 t1\naddi -1 a2 a2\nj BB2\nBB3:\nld TY_base s6 a0\nli 0 a3\ncall cxtisb\nbeqz BBZ a0", 'replace');
# conversions: an initialization's, an assignment's, an argument's, a return's (pwassign), a cast's (convert, unary)
at('cc/pwassign', "enter2\nmv a0 s4\ncall getty\nmv a0 s5\nmv s4 a1\ncall fxsame", "enter2\nmv a0 s4\ncall getty\nmv a0 s5\nmv s5 a0\nmv s4 a1\ncall cxtup\nmv s5 a0\nmv s4 a1\ncall fxsame", 'replace');
at('cc/convert', "L2:\nbeqz L2V s5\ncall getty\nld 0 sp a2\ncall fsconv", "L2:\nbeqz L2V s5\ncall getty\nmv s5 a1\ncall cxtup\ncall getty\nld 0 sp a2\ncall fsconv", 'replace');
at('cc/unary', "UV:\nbeqz UVV s6\ncall getty\nmv s8 a2\ncall fsconv", "UV:\nbeqz UVV s6\ncall getty\nmv s6 a1\ncall cxtup\ncall getty\nmv s8 a2\ncall fsconv", 'replace');
# a method's call builds its class result in place, as a call by name does (cxxnrv): the declaration's or return's place
# is the method call's where the path is that one node and ends with the call (cxtinto), through the vtable too
at('cc/cxmcall', "sb NODE_content_len t1 sp\nmv s5 a0\ncall cxvslot", "sb NODE_content_len t1 sp\nbnez MCT s8\nmv s7 a0\nmv s6 a1\nmv sp a2\ncall cxtinto\nMCT:\nmv s5 a0\ncall cxvslot", 'replace');
at('cxvcall', "VC2:\nmv a0 s6\nli 1 a0", "VC2:\nmv a0 s6\nmv s9 a0\nmv s6 a1\nmv s8 a2\ncall cxmintoc\nmv a0 s8\nli 1 a0", 'replace');
at('cxvcall', "call abicall\nmv s8 a0\nmv s6 a1\ncall cxmfptmp", "call abicall\ncall cxmrdynclr\nmv s8 a0\nmv s6 a1\ncall cxmfptmp", 'replace');
# a method's call: the object's address moved to its class's subobject
at('cc/cxmcall', "MC1:\nli TY_ADDRESS a0\nmv s4 a1\nli 0 a2\ncall newtype", "MC1:\nmv s4 a0\nmv s5 a1\ncall cxtthis\nmv a0 s4\nli TY_ADDRESS a0\nmv s4 a1\nli 0 a2\ncall newtype", 'replace');
# P0: the bases worked out first; the base subobjects' vtables after the class's; the thunks made; the stores
at('cxvinfo', "mv s4 a0\ncall cxvbase\nbeqz VI1 a0", "mv s4 a0\ncall cxtallb\n", 'before');
at('cxvdyn', "VD5:\nmv s5 a0\ncall cxvtab", "VD5:\nmv s5 a0\ncall cxvtab\nmv a0 a2\nmv s4 a0\nmv s5 a1\ncall cxtsec", 'replace');
at('cxvdyn', "VD9:\nleave8", "VD9:\ncall cxtmkall\nleave8", 'replace');
at('cxvstore', "VR5:\nmv s5 a0\ncall cxvbase\nbeqz VR8 a0\nlbu NODE_content_len a0 t0\naddi -1 t0 t0\nlbu NODE_content_len s11 t1\nbltu rel:VR8 t0 t1\nbeq rel:VR7 t1 t0\nld NODE_content s11 t2\nadd t0 t2 t2\nlbu 0 t2 t2\nli 32 t3\nbne rel:VR8 t3 t2\nVR7:\nld NODE_content a0 a0\nmv t0 a1\nld NODE_content s11 a2\nmv t0 a3\ncall streq\nbeqz VR8 a0\naddi 1 s10 s9\nj VR8",
    "VR5:\nmv s5 a0\nld NODE_content s11 a1\nlbu NODE_content_len s11 a2\nli 1 a3\ncall cxtisb0\nbeqz VR8 a0\naddi 1 s10 s9\nj VR6", 'replace');
at('cxvstore', "VRC:\nsd NODE_children s11 s4\naddi 1 s7 s7\nsb NODE_children_len s7 s4\nleave8", "VRC:\nsd NODE_children s11 s4\naddi 1 s7 s7\nsb NODE_children_len s7 s4\nmv s4 a0\nld 0 s6 a1\naddi 1 s9 a2\ncall cxtstores\nleave8", 'replace');
save();

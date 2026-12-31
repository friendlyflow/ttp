# libfold.pl: F-34 (A), the user's choice of 2026-12-29: each library folder its own names. A program that includes
# two folders (glibc and libgcc, which share 86 to 95 names) read each name once, the first include's: a type, an enum
# constant or a static function of the second folder took the first folder's (two folders with a struct point each:
# geo's code got img's point). Now a library's code looks a name up in its function's scopes, its own group, then the
# other pages of its own folder that are read, then the other folders in include order; a function or variable with
# linkage (no static mark: cstatic.pl, L1) that two folders define is one, the first include's.
#
# The lazy table (lazy: an entry of 32 bytes, +0 the name node, +8 the file slot, +16 the definition, +24 reached;
# a file slot of 32, +0 the file's leaf, +8 its library, +16 read, +24 its root once read):
#   lazyadd   keeps a name per library: a name there already stays only where it is of the same library, so each
#             folder's index has its own entries; a name's entries follow each other on its probe chain in the order
#             they came in, the include order.
#   lazyfind  looks first for the entry of the library lzcur (its number + 1; 0 the program's), then takes the first.
#   lazydef   finds the entry of its own file's library; lazyrun looks through a definition with lzcur its library
#             (the names it reaches are first that folder's), and a definition reached without the static mark reaches
#             the name's first entry too (an earlier folder's, of the same name: the one it is).
# The lookups (cc): lzpage gives the library of a page (combined's child, the file slots' roots; cached in lzpg),
#   lzent the definition of a library's entry of a name, where its file is read.
#   libfind   (line 37): lib_grp's own group, then lzent of its folder; a definition found in either that is no type
#             (isdef) and not static (stis) gives way to an earlier folder's linked one of the name (lzover).
#   enumconst after lib_grp's enums, its folder's (an entry whose definition is an enum, as lazyfill gives it).
#   asmlib    (line 38) after lib_asm's own group, its folder's.
# With one folder nothing of this changes what ttpc finds but where a name is on its folder's pages and also on a page
# before them (whole includes, the shared page): its folder's is found first.
#
# A static is found only from its own folder (the master's rule of 2026-12-30), by every path: a call, a value, a
# table's index, a function's or a variable's address, a global's item, asm's names. fnvis, on the three ends of find_fn, on
# find_label's and on libfind's, gives a static of another folder way to that folder's own definition of the name,
# else the first linked one in include order (lazypick), else 0; lazyref reaches by lazypick too, which reads a file to
# know whether its definition is static (not while compiling: lzpg + 48). Where nothing else is, die_name says so:
#   ttpc: unknown name: tolower (static in string)
# A lookup ttpc makes for a definition, not for code (an ifunc's resolver: irelbody, ifbody, ifslot; an alias's target:
# aliasaddr, aliasty, cfind; a with's names: withadd) runs after the pages are placed or from any folder, so it is made
# as the definition's own folder (lzpg + 56: dfold's, the folder + 1; fnvis takes it in place of lib_asm and lib_grp):
# two folders' statics of one name each stay their own folder's (the master's objection of 2026-12-30).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

# a comment node with its lines (each under 255 bytes) at indent $i
sub cmt { my ($i, @l) = @_; ' ' x $i . "comment\n" . join '', map { ' ' x ($i + 2) . "$_\n" } @l }
sub cfn { my ($name, $ind, $c, $body) = @_; my $f = fn($name, $body, $ind); my $h = ' ' x $ind . "$name:\n"; $f =~ s/^\Q$h\E/$h . cmt($ind + 2, @$c)/e; $f }

# the data: lzcur (lazyfind's library + 1), lzpg (lzpage's page and library + 1), cleared by lazyreset
once(\$t, "  stset:\n", "  lzcur:\n    reserve\n      8\n  lzpg:\n    reserve\n      64\n  stset:\n", 'stset');
edit(\$t, 'lazyreset', asm(4, "la lazy t0\nsd LZ_nwork zero t0\n") => asm(4, "la lzcur t0\nsd 0 zero t0\nla lzpg t0\nsd 0 zero t0\nsd 8 zero t0\nsd 16 zero t0\nla lazy t0\nsd LZ_nwork zero t0\n"));

# lazyadd: a name stays only where its entry is of the same library
edit(\$t, 'lazyadd', asm(6, "call streq\nbnez A9 a0\naddi 32 s6 s6\nli32 LZ_hmask t0\nand t0 s6 s6\nj A1\n") =>
  asm(6, "call streq\nbeqz A2 a0\nld 8 s8 t0\nld 8 t0 t0\nld 8 s5 t1\nbeq rel:A9 t0 t1\n") . asm(4, "A2:\naddi 32 s6 s6\nli32 LZ_hmask t0\nand t0 s6 s6\nj A1\n"));
edit(\$t, 'lazyadd', "      the name a0 (an entry name: of an index) in the hash, its file the slot a1; a name there already stays\n" =>
  "      the name a0 (an entry name: of an index) in the hash, its file the slot a1; a name there already of the same library stays (libfold.pl)\n");

# lazyfind: lzcur's library first
my ($lf0, $lf1) = find(\$t, 'lazyfind');
substr($t, $lf0, $lf1 - $lf0) = cfn('lazyfind', 2, ['the entry (its slot in the hash) of the name a0 a1 in the libraries, or 0: of the library lzcur (its number + 1) where it has one, else the first (libfold.pl)'], <<'A');
enter8
mv a0 s4
mv a1 s5
call lazyhash
mv a0 s6
la lazy s7
lui LZ_hash t0
add t0 s7 s7
li 0 s9
la lzcur t0
ld 0 t0 s10
F1:
add s6 s7 s8
ld 0 s8 t0
beqz F9 t0
ld NODE_content t0 a2
lbu NODE_content_len t0 a3
addi -1 a3 a3
mv s4 a0
mv s5 a1
call streq
beqz F7 a0
beqz F8 s10
bnez F6 s9
mv s8 s9
F6:
ld 8 s8 t0
ld 8 t0 t0
addi 1 t0 t0
beq rel:F8 t0 s10
F7:
addi 32 s6 s6
li32 LZ_hmask t0
and t0 s6 s6
j F1
F8:
mv s8 a0
leave8
F9:
mv s9 a0
leave8
A

# lazyref: lazypick's entry (a static of another folder is not reached from here)
edit(\$t, 'lazyref', asm(4, "call rtlazy\ncall lazyfind\n") => asm(4, "call rtlazy\ncall lazypick\n"));

# lazydef: its own file's library
edit(\$t, 'lazydef', asm(4, "ld NODE_content a2 a0\nlbu NODE_content_len a2 a1\naddi -1 a1 a1\ncall lazyfind\nbeqz D9 a0\n") =>
  asm(4, "la lzcur t0\nld 0 t0 s6\nld 8 s5 t1\naddi 1 t1 t1\nsd 0 t1 t0\nld NODE_content a2 a0\nlbu NODE_content_len a2 a1\naddi -1 a1 a1\ncall lazyfind\nla lzcur t0\nsd 0 s6 t0\nbeqz D9 a0\n"));

# lazyrun: a definition looked through as its library's; one with linkage reaches the name's first entry too
edit(\$t, 'lazyrun', asm(6, "ld 8 s5 a0\ncall lazyload\nld 16 s5 a0\nbeqz U7 a0\ncall lazyscan\nj U7\n") =>
  asm(6, "ld 8 s5 a0\ncall lazyload\nld 16 s5 a0\nbeqz U7 a0\nld 8 s5 t0\nld 8 t0 t0\naddi 1 t0 t0\nla lzcur t1\nsd 0 t0 t1\ncall lazyscan\nla lzcur t1\nsd 0 zero t1\nld 16 s5 a0\ncall stis\nbnez U7 a0\nld 0 s5 t0\nld NODE_content t0 a0\nlbu NODE_content_len t0 a1\naddi -1 a1 a1\ncall lazyref\nj U7\n"));
edit(\$t, 'lazyrun', "      then the files read go in front of the program, in the order of the index\n" =>
  "      then the files read go in front of the program, in the order of the index\n      a definition is looked through as its library's (lzcur: its names are first that folder's); one without the static mark reaches the first entry of its name too, an earlier folder's linked one is the one (libfold.pl)\n");

# lzpage, lzent: the root's (asmlib's too), in rtlazy's layer
my $r = cfn('lzpage', 4, ['the library of the page a0 (a child of combined): its number + 1 where a0 is a page of a file of a library that was read, else 0; the last page asked kept in lzpg (a0 a1 t0 to t6 only) (libfold.pl)'], <<'A');
beqz P9 a0
la lzpg t0
ld 0 t0 t1
bne rel:P1 t1 a0
ld 8 t0 a0
ret
P1:
la lazy t1
ld LZ_nfiles t1 t2
lui LZ_files t3
add t3 t1 t3
P2:
beqz P8 t2
ld 24 t3 t4
beqz P5 t4
lbu NODE_children_len t4 t5
ld NODE_children t4 t6
P3:
beqz P5 t5
ld 0 t6 a1
beq rel:P4 a1 a0
addi 8 t6 t6
addi -1 t5 t5
j P3
P4:
ld 8 t3 a1
addi 1 a1 a1
j P7
P5:
addi 32 t3 t3
addi -1 t2 t2
j P2
P8:
li 0 a1
P7:
sd 0 a0 t0
sd 8 a1 t0
mv a1 a0
P9:
ret
A
$r .= cfn('lzent', 4, ['the definition the entry of the name a0 a1 of the library a2 (its number + 1) has: of a file that was read; 0 if the library has no entry of the name, or its file is not read (libfold.pl)'], <<'A');
enter5
mv a0 s4
mv a1 s5
mv a2 s6
call lazyhash
mv a0 s7
la lazy s8
lui LZ_hash t0
add t0 s8 s8
E1:
add s7 s8 t1
ld 0 t1 t0
beqz E8 t0
ld 8 t1 t2
ld 8 t2 t2
addi 1 t2 t2
bne rel:E2 t2 s6
ld NODE_content t0 a2
lbu NODE_content_len t0 a3
addi -1 a3 a3
mv s4 a0
mv s5 a1
call streq
bnez E3 a0
E2:
addi 32 s7 s7
li32 LZ_hmask t0
and t0 s7 s7
j E1
E3:
add s7 s8 t1
ld 16 t1 a0
leave5
E8:
li 0 a0
leave5
A
$r .= cfn('lazypick', 4, ['the entry lazyref reaches of the name a0 a1: lazyfind\'s where it is lzcur\'s library\'s; else, in include order, the first entry of another library whose definition',
  'is not static (its file read to know: a static is found only from its own folder); 0 if none, the name and the first one\'s library kept in lzpg + 16 for die_name (dnstatic);',
  'a file not read is read where a later entry of another library could be the one instead (lzlast), and never where lzpg + 48 (fnvis) (libfold.pl)'], <<'A');
enter8
mv a0 s4
mv a1 s5
call lazyfind
beqz K9 a0
mv a0 s6
la lzcur t0
ld 0 t0 s10
ld 8 s6 t0
ld 8 t0 t0
addi 1 t0 t0
beq rel:K9 t0 s10
mv s4 a0
mv s5 a1
call lazyhash
mv a0 s7
la lazy s8
lui LZ_hash t0
add t0 s8 s8
K1:
add s7 s8 s9
ld 0 s9 t0
beqz K8 t0
ld NODE_content t0 a2
lbu NODE_content_len t0 a3
addi -1 a3 a3
mv s4 a0
mv s5 a1
call streq
beqz K2 a0
ld 8 s9 t0
ld 8 t0 t1
addi 1 t1 t1
beq rel:K2 t1 s10
ld 16 t0 t2
bnez K3 t2
la lzpg t3
ld 48 t3 t3
bnez K2 t3
mv t0 s11
addi 32 s7 a0
li32 LZ_hmask t1
and t1 a0 a0
mv s4 a1
mv s5 a2
mv s10 a3
call lzlast
bnez K4 a0
mv s11 a0
call lazyload
K3:
ld 16 s9 a0
beqz K2 a0
call stis
bnez K2 a0
mv s9 a0
leave8
K2:
addi 32 s7 s7
li32 LZ_hmask t0
and t0 s7 s7
j K1
K4:
mv s9 a0
leave8
K8:
la lzpg t0
sd 16 s4 t0
sd 24 s5 t0
ld 8 s6 t1
ld 8 t1 t1
slli 4 t1 t1
addi LZ_libs t1 t1
la lazy t2
add t2 t1 t1
ld 0 t1 t2
sd 32 t2 t0
ld 8 t1 t2
sd 40 t2 t0
li 0 a0
K9:
leave8
A
$r .= cfn('lzlast', 4, ['1 where no entry of the name a1 a2 at or after the hash table\'s offset a0 is of a library other than a3 (lzcur); else 0: lazypick reads a file to know',
  'whether its definition is static only where another library\'s could be taken instead, so a program of one library folder reads its files as before (libfold.pl)'], <<'A');
enter5
mv a0 s4
mv a1 s5
mv a2 s6
mv a3 s7
la lazy s8
lui LZ_hash t0
add t0 s8 s8
Z1:
add s4 s8 t1
ld 0 t1 t0
beqz Z8 t0
ld NODE_content t0 a2
lbu NODE_content_len t0 a3
addi -1 a3 a3
mv s5 a0
mv s6 a1
call streq
beqz Z2 a0
add s4 s8 t1
ld 8 t1 t0
ld 8 t0 t0
addi 1 t0 t0
beq rel:Z2 t0 s7
li 0 a0
leave5
Z2:
addi 32 s4 s4
li32 LZ_hmask t0
and t0 s4 s4
j Z1
Z8:
li 1 a0
leave5
A
$r .= cfn('dfold', 4, ['the folder of the definition a0 (a name: node), + 1 for lzpg + 56: lzlib\'s + 1; 1, the program\'s, where no entry has it (libfold.pl)'], <<'A');
enter1
mv a0 s4
beqz D9 a0
ld NODE_content s4 a1
lbu NODE_content_len s4 a2
addi -1 a2 a2
mv s4 a0
call lzlib
addi 1 a0 a0
leave1
D9:
li 1 a0
leave1
A
$r .= cfn('fnvis', 4, ['find_fn\'s definition a0 of the name a1 a2 as the code looked up from sees it: a static of another library folder than its own (lib_asm\'s while asm is placed, else lib_grp\'s, else the program\'s)',
  'is not found from there: that folder\'s own definition of the name, else the first linked one in include order (lazypick, no file read); else 0 (a static is found only from its own folder);',
  'the folder looked up from is lzpg + 56\'s where it is set (its folder + 1: a lookup for a definition, cfas, withadd) (libfold.pl)'], <<'A');
enter5
mv a0 s4
mv a1 s5
mv a2 s6
beqz V8 a0
call stis
beqz V8 a0
mv s4 a0
mv s5 a1
mv s6 a2
call lzlib
beqz V8 a0
mv a0 s7
la lzpg t0
ld 56 t0 t1
addi -1 t1 a0
bnez V3 t1
li 0 a0
la lib_asm t0
ld 0 t0 t1
bnez V2 t1
la lib_grp t0
ld 0 t0 t1
beqz V3 t1
V2:
mv t1 a0
call lzpage
V3:
beq rel:V8 a0 s7
la lzcur t0
ld 0 t0 s8
sd 0 a0 t0
la lzpg t0
li 1 t1
sd 48 t1 t0
mv s5 a0
mv s6 a1
call lazypick
la lzpg t0
sd 48 zero t0
la lzcur t0
sd 0 s8 t0
beqz V9 a0
ld 16 a0 a0
V9:
leave5
V8:
mv s4 a0
leave5
A
$r .= cfn('dnstatic', 4, ['die_name\'s name s4 s5: where it is the one lazypick found only as another folder\'s static (lzpg + 16), " (static in <folder>)" after it on stderr (libfold.pl)'], <<'A');
enter2
la lzpg t0
ld 16 t0 a0
ld 24 t0 a1
beqz Q9 a0
mv s4 a2
mv s5 a3
call streq
beqz Q9 a0
li STDERR a0
la msg_stin a1
addi 1 a1 a1
li 12 a2
li SYS_write a7
ecall
la lzpg t0
ld 32 t0 a1
ld 40 t0 a2
li STDERR a0
li SYS_write a7
ecall
li STDERR a0
la msg_stin a1
li 1 a2
li SYS_write a7
ecall
Q9:
leave2
A
# msg_stin's 13 bytes stand among the code: align 8 after them keeps lzlib and what follows on 4 bytes, else aarch64's bl
# and arm's b to them cut the offset and riscv64 traps (make aligncheck)
$r .= "    msg_stin:\n      ascii\n        ) (static in\\x20\n    align\n      8\n";
$r .= cfn('lzlib', 4, ['the library (its number + 1) of the entry of the name a1 a2 whose definition is a0; 0 if none has it (the program\'s, the shared page\'s) (libfold.pl)'], <<'A');
enter5
mv a0 s4
mv a1 s5
mv a2 s6
mv s5 a0
mv s6 a1
call lazyhash
mv a0 s7
la lazy s8
lui LZ_hash t0
add t0 s8 s8
B1:
add s7 s8 t1
ld 0 t1 t0
beqz B8 t0
ld 16 t1 t2
bne rel:B2 t2 s4
ld 8 t1 a0
ld 8 a0 a0
addi 1 a0 a0
leave5
B2:
addi 32 s7 s7
li32 LZ_hmask t0
and t0 s7 s7
j B1
B8:
li 0 a0
leave5
A
once(\$t, "    rtlazy:\n", "$r    rtlazy:\n", 'rtlazy');

# libfind: own group, own folder, then find_fn; a linked one found in the folder gives way to an earlier folder's
my ($l0, $l1) = find(\$t, 'cc/libfind');
substr($t, $l0, $l1 - $l0) = cfn('libfind', 6, ['find_fn\'s a0 a1 (a name), looked up first among the definitions of lib_grp (through its layers) when it is not 0, then on the read pages of its library folder (lzent);',
  'one found there that is no type and has linkage gives way to an earlier folder\'s of the name (lzover); else find_fn (libfold.pl)'], <<'A');
enter8
mv a0 s4
mv a1 s5
la lib_grp t0
ld 0 t0 a0
beqz F1 a0
li 0 a1
call libl
mv a0 s6
bnez F5 a0
la lib_grp t0
ld 0 t0 a0
call lzpage
beqz F1 a0
mv a0 a2
mv s4 a0
mv s5 a1
call lzent
beqz F1 a0
mv a0 s6
ld NODE_content s6 a2
lbu NODE_content_len s6 a3
addi -1 a3 a3
mv s4 a0
mv s5 a1
call streq
beqz F1 a0
F5:
la lib_grp t0
ld 0 t0 a0
call lzpage
mv a0 a3
mv s6 a0
mv s4 a1
mv s5 a2
call lzover
leave8
F1:
mv s4 a0
mv s5 a1
call find_fn
mv s4 a1
mv s5 a2
call libover
mv s4 a1
mv s5 a2
call fnvis
leave8
A
my $o = cfn('lzover', 6, ['the definition a0 of the name a1 a2 found in the library a3 (its number + 1), or one of an earlier folder: where a0 is no type (isdef) and not static (stis), the first earlier folder\'s',
  'read definition of the name that is neither (a function or variable with linkage two folders define is one, the first include\'s); else a0 (libfold.pl)'], <<'A');
enter8
mv a0 s4
mv a1 s5
mv a2 s6
mv a3 s7
la lazy t0
ld LZ_nlibs t0 t0
li 2 t1
bltu rel:O9 t1 t0
bltu rel:O9 t1 s7
mv s4 a0
call stis
bnez O9 a0
mv s4 a0
call isdef
bnez O9 a0
mv s5 a0
mv s6 a1
call lazyhash
mv a0 s8
la lazy s9
lui LZ_hash t0
add t0 s9 s9
O1:
add s8 s9 s10
ld 0 s10 t0
beqz O9 t0
ld 8 s10 t1
ld 8 t1 t1
addi 1 t1 t1
bgeu rel:O2 s7 t1
ld 16 s10 s11
beqz O2 s11
ld NODE_content s11 a2
lbu NODE_content_len s11 a3
addi -1 a3 a3
mv s5 a0
mv s6 a1
call streq
beqz O2 a0
mv s11 a0
call stis
bnez O2 a0
mv s11 a0
call isdef
bnez O2 a0
mv s11 a0
leave8
O2:
addi 32 s8 s8
li32 LZ_hmask t0
and t0 s8 s8
j O1
O9:
mv s4 a0
leave8
A
my $cf = cfn('cfas', 6, ['cfind of the name a0 a1 (a2 its node) as the folder of the definition a3 sees it (dfold, lzpg + 56, kept and put back) (libfold.pl)'], <<'A');
enter5
mv a0 s4
mv a1 s5
mv a2 s6
la lzpg t0
ld 56 t0 s7
mv a3 a0
call dfold
la lzpg t0
sd 56 a0 t0
mv s4 a0
mv s5 a1
mv s6 a2
call cfind
la lzpg t0
sd 56 s7 t0
leave5
A
once(\$t, "      libl:\n", "$o$cf      libl:\n", 'libl');

# enumconst: after lib_grp's, its folder's constant (lazyfill's entry of a constant has its enum)
edit(\$t, 'cc/enumconst', asm(10, "call libl\nbnez L6 a0\nj L7\n") =>
  asm(10, "call libl\nbnez L6 a0\nla lib_grp t0\nld 0 t0 a0\ncall lzpage\nbeqz L7 a0\nmv a0 a2\nmv s4 a0\nmv s5 a1\ncall lzent\nbeqz L7 a0\nmv a0 s6\ncall defkw\nli KW_enum t0\nbne rel:LF1 t0 a0\nmv s6 a0\nmv s4 a1\nmv s5 a2\ncall enumfind\nbnez L9 a0\nj L7\n")
  . asm(8, "LF1:\nld NODE_content s6 a2\nlbu NODE_content_len s6 a3\naddi -1 a3 a3\nmv s4 a0\nmv s5 a1\ncall streq\nbnez L6 a0\nj L7\n"));

# asmlib: after lib_asm's own group, its folder's
edit(\$t, 'asmlib', asm(4, "enter2\n") => asm(4, "enter3\n"), asm(6, "leave2\n") => asm(6, "leave3\n"),
  asm(4, "li 1 a2\ncall alfind\n") => asm(4, "li 1 a2\ncall alfind\nbnez A9 a0\nla lib_asm t0\nld 0 t0 a0\ncall lzpage\nbeqz A9 a0\nmv a0 a2\nmv s4 a0\nmv s5 a1\ncall lzent\nbeqz A9 a0\nmv a0 s6\nld NODE_content s6 a2\nlbu NODE_content_len s6 a3\naddi -1 a3 a3\nmv s4 a0\nmv s5 a1\ncall streq\nbeqz A9 a0\nmv s6 a0\n"),
  "      the definition named s4 s5 (find_fn's name) in lib_asm (the library of the asm placed), through its layers, else in its groups; 0 if none, or lib_asm is 0\n" =>
  "      the definition named s4 s5 (find_fn's name) in lib_asm (the library of the asm placed), through its layers, else in its groups, else on the read pages of its library folder (lzent, libfold.pl); 0 if none, or lib_asm is 0\n");
# find_fn: what it finds goes through fnvis where it is a static (stis, t0 to t4 only), at each of its three ends (lookcache's hit, FH's, a new lookup):
# another folder's is not found (every path: a call, a value, an address, an item, asm's names, aarch64's pagerel X and lo12 X)
edit(\$t, 'find_fn',
    asm(6, "ld 56 s6 a0\nleave8\n") . asm(4, "M1:\n") => asm(6, "ld 56 s6 a0\nj VF1\n") . asm(4, "M1:\n"),
    asm(4, "M3:\ncall FS\nleave8\nFQ:\nld 32 t6 a0\nleave8\n") => asm(4, "M3:\ncall FS\nj VF1\nFQ:\nld 32 t6 a0\nVF1:\nbeqz VF2 a0\nmv a0 t5\ncall stis\nbeqz VF3 a0\nmv t5 a0\nmv s4 a1\nmv s5 a2\ncall fnvis\nleave8\nVF3:\nmv t5 a0\nVF2:\nleave8\n"));
# find_label: what it finds in the scopes (the combined pages: an aarch64 macro's target, lo12's value) goes through fnvis too
edit(\$t, 'find_label', asm(4, "L5:\nld 0 sp ra\n") => asm(4, "L5:\nbeqz L5X a0\nmv a0 t5\ncall stis\nbeqz L5Y a0\nmv t5 a0\nmv s4 a1\nmv s5 a2\ncall fnvis\nj L5X\nL5Y:\nmv t5 a0\nL5X:\nld 0 sp ra\n"));
# The lookups for a definition, as its own folder (cfas): an ifunc's resolver (irelbody, after every page is placed;
# ifbody, ttpc's ifinit at a C _start; ifslot, an ifunc's slot), an alias's target (aliasaddr, aliasty, cfind's two
# steps: glibc's __libc_efgcvt_freemem_ptr, an alias of the static fcvt_bufptr), each with the ifunc's or alias's node
{
    my $as = sub { my ($i, $r, $rest) = @_; asm($i, "mv $r a3\ncall cfas\n" . $rest) };
    edit(\$t, 'irelbody', asm(10, "call cfind\nbeqz E2 a0\n") => $as->(10, 's6', "beqz E2 a0\n"), asm(10, "call cfind\nbeqz E4 a0\n") => $as->(10, 's6', "beqz E4 a0\n"));
    edit(\$t, 'ifbody', asm(10, "call cfind\nbeqz L8 a0\n") => $as->(10, 's8', "beqz L8 a0\n"));
    edit(\$t, 'ifslot', asm(8, "call cfind\nbeqz IS1 a0\n") => $as->(8, 's4', "beqz IS1 a0\n"));
    edit(\$t, 'aliasaddr', asm(10, "call cfind\nbeqz B9 a0\n") => $as->(10, 's4', "beqz B9 a0\n"));
    edit(\$t, 'aliasty', asm(8, "call cfind\ncall dtype\n") => $as->(8, 's4', "call dtype\n"));
    edit(\$t, 'cfind', asm(10, "call cfind\nleave1\n") => $as->(10, 's4', "leave1\n"), asm(10, "call cfind\nbeqz LOA9 a0\n") => $as->(10, 's4', "beqz LOA9 a0\n"));
}
# ctplace compiles a global of .init_array, .fini_array or .preinit_array (its bytes between the bounds) after the pages
# are placed: by ccg, as dataplace and secplace do, so that its items are its own folder's (arm glibc's static fp', in
# .preinit_array, is the address of the static setup_aeabi_stdio: by cc, from lib_grp 0, ttpc stopped on it)
edit(\$t, 'ctplace', asm(8, "PG:\nla sec_placing t0\nli 1 t1\nsd 0 t1 t0\nld 0 s8 a0\ncall cc\n") => asm(8, "PG:\nla sec_placing t0\nli 1 t1\nsd 0 t1 t0\nld 0 s8 a0\ncall ccg\n"));
# withadd places the names of a definition's with (csema's for a C static with __attribute__ ((used)), such as glibc's
# __evoke_link_warning_mktemp under __mktemp and _IO_file_open_p under stdout) after the pages are placed: it looks them
# up (libfind, withdef) as that definition's folder (dfold into lzpg + 56, kept and put back)
edit(\$t, 'withadd', asm(8, "enter3\nmv a0 s4\n") => asm(8, "enter3\nmv a0 s4\nla lzpg t0\nld 56 t0 t1\naddi -16 sp sp\nsd 0 t1 sp\ncall dfold\nla lzpg t0\nsd 56 a0 t0\n"),
  asm(8, "WA9:\nleave3\n") => asm(8, "WA9:\nld 0 sp t1\naddi 16 sp sp\nla lzpg t0\nsd 56 t1 t0\nleave3\n"));
# die_name: a name that is only another folder's static (lazypick's, lzpg + 16) says so: ttpc: unknown name: tolower (static in string)
edit(\$t, 'die_name', asm(4, "li SYS_write a7\necall\nla newline a1\nli 1 a2\n") => asm(4, "li SYS_write a7\necall\ncall dnstatic\nla newline a1\nli 1 a2\n"));
save();

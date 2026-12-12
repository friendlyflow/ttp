# wfield.pl: the wide pool sized closer to what a run can need (the
# coordinator's 2(b), 2026-12-12). wgatestmt.pl's witnesses gave a run room
# (16/32 bytes per node) for any mention of a name whose type has a value
# in a temporary anywhere in it. Measured over whole glibc (x86_64): the
# pool reserved 303 KB against a high-water of 21 KB (riscv64 189/13,
# aarch64 189/13, arm 209/24); __vfscanf_internal 1984 bytes and
# printf_positional 1568 used none. The witnesses, logged per run:
#   - wwn's WN2 took a name cfind finds whose type is a struct for "a
#     function's struct result", but cfind finds the function's own locals
#     and parameters: x86_64's and aarch64's va_list ap (a struct) and every
#     record local witnessed each run naming them. A node cfind finds under
#     the function (wwin) is no witness by its type now (wwcol lists the
#     wide locals and parameters).
#   - a record that is wide only through a field (scanf's struct
#     scratch_buffer char_buf, by max_align_t's long double; union
#     printf_arg, args_value) witnessed every mention (wwn's list, and
#     wgate's wname inside a run). Now wwcol keeps each wide name's record
#     (wt_wt, wwrt: its type, through addresses, when a struct or union; 0
#     when its own value is wide, or an array) and a mention x of one
#     witnesses only when (wwn's WNR, and wname's wnrec inside a run:
#     wt_run, set by wwgate):
#       - it stands alone (the whole record: a copy, an argument, *
#         pointer after it), unless & address follows it (wwn takes the
#         run's end in a1, wgate's items wt_nxt: wtnx);
#       - or a leaf of its path names a field, at any depth of the record,
#         that is wide or has a wide field (wwfld 2), or no leaf of its path
#         names a field at all (indexes only: the record or an element of it
#         as a whole) (wwpath).
#   The declaration x: keeps its witness, and a function's own gate (wgate
#   over its body, outside a run) is as before.
# wtemp still stops loudly (msg_wide) when a statement lacks room: a wrong
# estimate never miscompiles. Test: progs/cwidefield (4 targets +-O): field
# paths to the wide field (through an address, a nested record, an array of
# records, a union), a whole record copied, passed by address and by value,
# returned.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my $tr = sub { my ($from) = @_; "
    ld NODE_children $from a0
    lbu NODE_children_len $from t0
    slli 3 t0 t0
    add t0 a0 a1
    la tdefonly t0
    ld 0 t0 t1
    addi 1 t1 t1
    sd 0 t1 t0
    call typerun
    la tdefonly t3
    ld 0 t3 t4
    addi -1 t4 t4
    sd 0 t4 t3
" };

# ---- wwc: each wide name's record (wt_wt)
edit(\$t, 'cc/wwc', asm(8, "
    bltz WW5 a0
    li 1 a1
    call wrec
    beqz WW5 a0
    la wt_nn t0
    ld 0 t0 t1
    li 512 t2
    bgeu rel:WW4 t2 t1
") => asm(8, "
    bltz WW5 a0
    mv a0 s6
    li 1 a1
    call wrec
    beqz WW5 a0
    mv s6 a0
    call wwrt
    mv a0 s6
    la wt_nn t0
    ld 0 t0 t1
    li 512 t2
    bgeu rel:WW4 t2 t1
    la wt_wt t3
    slli 3 t1 t4
    add t4 t3 t3
    sd 0 s6 t3
"));

# ---- wwnm: which name (wt_hit), and whether a mention or the declaration (wt_hitm)
edit(\$t, 'cc/wwnm', asm(10, "
    call streq
    bnez WM8 a0
    ld NODE_content s4 a0
") => asm(10, "
    call streq
    bnez WM7 a0
    ld NODE_content s4 a0
"));
edit(\$t, 'cc/wwnm', asm(8, "
WM8:
    li 1 a0
    leave5
") => asm(8, "
WM7:
    la wt_hitm t0
    sd 0 zero t0
    j WM6
WM8:
    li 1 t1
    la wt_hitm t0
    sd 0 t1 t0
WM6:
    la wt_wn t0
    sub t0 s6 t1
    srli 3 t1 t1
    la wt_hit t0
    sd 0 t1 t0
    li 1 a0
    leave5
"));

# ---- wwgate: wwn gets the run's end
edit(\$t, 'cc/wwgate', asm(10, "
    mv s4 a0
    call wwn
") => asm(10, "
    mv s4 a0
    mv s5 a1
    call wwn
"));

# ---- wwn: a record's mention witnesses only as above
edit(\$t, 'cc/wwn', asm(8, "
    enter5
    mv a0 s4
    ld 0 s4 s5
    mv s5 a0
    call wwnm
    bnez WN8 a0
") => asm(8, "
    enter5
    mv a0 s4
    mv a1 s8
    ld 0 s4 s5
    mv s5 a0
    call wwnm
    bnez WNR a0
"));
edit(\$t, 'cc/wwn', asm(10, "
    mv s7 a0
    call wwn
") => asm(10, "
    slli 3 s6 t0
    add t0 s7 a1
    mv s7 a0
    call wwn
"));
edit(\$t, 'cc/wwn', asm(8, "
WN8:
    li 1 a0
    leave5
") => asm(8, "
WNR:
    la wt_hitm t0
    ld 0 t0 t0
    beqz WN8 t0
    la wt_hit t0
    ld 0 t0 t1
    slli 3 t1 t1
    la wt_wt t2
    add t1 t2 t2
    ld 0 t2 s6
    beqz WN8 s6
    lbu NODE_children_len s5 t0
    bnez WR3 t0
    addi 8 s4 t1
    bgeu rel:WN8 s8 t1
    ld 0 t1 a0
    call kwof
    li KW_address t0
    bne rel:WN8 t0 a0
    j WN5
WR3:
    mv s6 a0
    mv s5 a1
    call wwpath
    bnez WN8 a0
    j WN5
WN8:
    li 1 a0
    leave5
"));

# ---- wwn: a name cfind finds under the function (a local, a parameter) is
# no witness by its type (wwcol listed the wide ones): a local of a struct
# type was taken for "a function's struct result" (x86_64's and aarch64's
# va_list ap, glibc's union printf_arg the_arg)
edit(\$t, 'cc/wwn', asm(10, "
    mv s5 a2
    call cfind
    la tscan_quiet t0
    sd 0 zero t0
    beqz WN5 a0
    mv a0 s6
    call isdef
") => asm(10, "
    mv s5 a2
    call cfind
    la tscan_quiet t0
    sd 0 zero t0
    beqz WN5 a0
    mv a0 s6
    la cc_curfn t0
    ld 0 t0 a0
    mv s6 a1
    call wwin
    bnez WN5 a0
    mv s6 a0
    call isdef
"));

# ---- wgate inside a run (wwgate: wt_run): wname's record mentions as wwn's
# (wnrec); wt_nxt is the item after the one wgate looks at (wtnx)
edit(\$t, 'cc/wwgate', asm(10, "
    ld 0 s4 a0
    call wgate
") => asm(10, "
    mv s4 a0
    mv s5 a1
    call wtnx
    li 1 t1
    la wt_run t0
    sd 0 t1 t0
    ld 0 s4 a0
    call wgate
    la wt_run t0
    sd 0 zero t0
"));
edit(\$t, 'cc/wgate', asm(10, "
    ld 0 s6 a0
    call wgate
") => asm(10, "
    mv s6 a0
    slli 3 s5 t0
    add t0 s6 a1
    call wtnx
    ld 0 s6 a0
    call wgate
"));
edit(\$t, 'cc/wname', asm(8, "
    enter1
    ld NODE_content a0 t0
") => asm(8, "
    enter1
    mv a0 s4
    ld NODE_content a0 t0
"), asm(8, "
    bltz L9 a0
    li 1 a1
    call wrec
    leave1
") => asm(8, "
    bltz L9 a0
    mv s4 a1
    call wnrec
    leave1
"));

{
    my ($from, $to) = find(\$t, 'cc/wwnm');
    substr($t, $to, 0) = fn('wwpath', "
    # a0 a record, a1 a mention of a name of it with a path (children): 1
    # where a leaf child names a wide field of it (wwfld 2) or none names a
    # field at all (indexes only: the whole record or an element of it)
    enter5
    mv a0 s6
    lbu NODE_children_len a1 s4
    ld NODE_children a1 s5
    li 0 s7
P1:
    beqz P8 s4
    ld 0 s5 t0
    lbu NODE_children_len t0 t1
    bnez P5 t1
    mv s6 a0
    ld NODE_content t0 a1
    lbu NODE_content_len t0 a2
    call wwfld
    beqz P5 a0
    li 1 s7
    li 2 t0
    beq rel:P9 t0 a0
P5:
    addi 8 s5 s5
    addi -1 s4 s4
    j P1
P8:
    seqz s7 a0
    leave5
P9:
    li 1 a0
    leave5
", 6) . fn('wtnx', "
    # a0 an item's pointer, a1 its list's end: wt_nxt the item after it, or 0
    addi 8 a0 t1
    li 0 t2
    bgeu rel:X1 a1 t1
    ld 0 t1 t2
X1:
    la wt_nxt t0
    sd 0 t2 t0
    ret
", 6) . fn('wnrec', "
    # wname's: a0 the type of the name of node a1: 1 where it has a value in
    # a temporary (wrec); inside a run (wt_run) a record's (wwrt) mention
    # only as wwn's WNR: alone and not before & address (wt_nxt), or a path
    # not led by a field's name, or one with a wide field's name
    enter3
    mv a0 s4
    mv a1 s5
    li 1 a1
    call wrec
    beqz N0 a0
    la wt_run t0
    ld 0 t0 t0
    beqz N1 t0
    mv s4 a0
    call wwrt
    beqz N1 a0
    mv a0 s6
    lbu NODE_children_len s5 t0
    bnez N3 t0
    la wt_nxt t0
    ld 0 t0 a0
    beqz N1 a0
    call kwof
    li KW_address t0
    beq rel:N0 t0 a0
    j N1
N3:
    mv s6 a0
    mv s5 a1
    call wwpath
    leave3
N0:
    li 0 a0
    leave3
N1:
    li 1 a0
    leave3
", 6) . fn('wwin', "
    # 1 where node a1 is under node a0
    enter3
    mv a0 s4
    mv a1 s5
    beqz I8 s4
    lbu NODE_children_len s4 s6
    ld NODE_children s4 s4
I1:
    beqz I8 s6
    ld 0 s4 a0
    beq rel:I9 s5 a0
    mv s5 a1
    call wwin
    bnez I9 a0
    addi 8 s4 s4
    addi -1 s6 s6
    j I1
I8:
    li 0 a0
    leave3
I9:
    li 1 a0
    leave3
", 6) . fn('wwrt', "
    # a0 a wide name's type: the struct or union it is or points to (wwn
    # follows its fields), else 0 (its own value wide, or an array)
R0:
    lui TY_REC t0
    bltu rel:R9 t0 a0
    ld TY_kind a0 t1
    li TY_ADDRESS t0
    bne rel:R1 t0 t1
    ld TY_base a0 a0
    j R0
R1:
    li TY_STRUCT t0
    bne rel:R9 t0 t1
    ret
R9:
    li 0 a0
    ret
", 6) . fn('wwfld', "
    # a0 a type, a1 a2 a name: 2 where a field of that name, at any depth of
    # the record (through arrays, not addresses), is wide or has a wide
    # field (wrec), 1 where there are only others of the name, 0 none
    enter8
    mv a0 s4
    mv a1 s9
    mv a2 s10
    li 0 s11
F0:
    lui TY_REC t0
    bltu rel:F9 t0 s4
    ld TY_kind s4 t1
    li TY_ARRAY t0
    bne rel:F1 t0 t1
    ld TY_base s4 s4
    j F0
F1:
    li TY_STRUCT t0
    bne rel:F9 t0 t1
    ld TY_base s4 t0
    ld NODE_children t0 s5
    lbu NODE_children_len t0 s6
F2:
    beqz F9 s6
    ld 0 s5 s7
    ld NODE_content s7 t0
    lbu NODE_content_len s7 t1
    beqz F7 t1
    add t1 t0 t2
    lbu -1 t2 t2
    li 58 t3
    bne rel:F7 t3 t2
    lbu NODE_children_len s7 t2
    beqz F7 t2
" . $tr->('s7') . "
    bltz F7 a0
    mv a0 s8
    ld NODE_content s7 a0
    lbu NODE_content_len s7 a1
    addi -1 a1 a1
    mv s9 a2
    mv s10 a3
    call streq
    beqz F5 a0
    mv s8 a0
    li 0 a1
    call wrec
    addi 1 a0 a0
    bgeu rel:F5 a0 s11
    mv a0 s11
F5:
    mv s8 a0
    mv s9 a1
    mv s10 a2
    call wwfld
    bgeu rel:F7 a0 s11
    mv a0 s11
F7:
    addi 8 s5 s5
    addi -1 s6 s6
    j F2
F9:
    mv s11 a0
    leave8
", 6);
}

once(\$t, "  wt_wn:\n    reserve\n      4096\n",
    "  wt_wn:\n    reserve\n      4096\n  wt_wt:\n    reserve\n      4096\n"
    . join('', map { "  $_:\n    reserve\n      8\n" } qw(wt_hit wt_hitm wt_run wt_nxt)), 'wt_wn');
save();

# segments.pl: F-5a, a program the frame lays out is page-aligned runs of
# code and of data, a load (PT_LOAD) each: code R-X, data RW. Until now it
# was one RWX load, so its text literals (in the code, cc/text) were
# writable and glibc's __readonly_area refused a %n format in them
# (tst-fortify: "*** %n in writable segments detected ***").
#
# segto (cc) starts a run of a kind, 1 code or 2 data, where the run so
# far is of the other kind: it pads to the target's page (load_align, 64K
# on aarch64, whose kernels may have 16K or 64K pages) and records the
# run's start and kind in seg_vars (the count, then a start and a kind per
# run; the first run, from the frame's base, is code and not recorded).
# falign (a function, in place of datasep.pl's pagepad after the data) and
# an asm definition with children start code; dataplace (a round of the
# data), secplace (a section), a global placed where it stands, an ifunc's
# word and the TLS image (a C _start of the program's own takes it as its
# thread's, cc_settls, and the TCB after it) start data; the end of the
# library starts the last run, data, which holds the program headers, the
# TLS header and the _end page. An ifunc's word is put off for dataplace as
# a global is (datadefer); it is on ifadd's list at once, for the init
# routine placed before. Inside the TLS image, in compile time's JIT and on
# a page without the frame nothing is recorded.
#
# The frame's program_headers is now the word loads / base / file_end /
# mem_end (code_call: loads_word): a load_header / start / end / mem /
# flags of the target (elf:) per run, R-X (5) or RW (6), the last one's
# memory to mem_end; one RWX (7) load from base where there are no runs.
# e_phnum is load_count / phdrs / phdrs_end, the frame's label after the
# TLS header. -g and the unwinder's room (dbgarea, dbgeh) keep 8 program
# headers or the runs + 3 (the TLS, PT_GNU_EH_FRAME, PT_ARM_EXIDX); dhead
# takes the base from the first load and the sizes to the last one's end;
# dsects's .text sections are only where runs of code are.
#
# loads is also a macro of each target, one RWX load (program_headers):
# what ttpc3, which does not know the word, makes of the frame when it
# compiles the tools in the bootstrap.
#
# Run on ttpc.ff and on macros/<target>.ff.txt of the 4 targets, then make
# refresh.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

if ($tf =~ m{macros/(riscv64|x86_64|aarch64|arm)\.ff\.txt$}) {
    my $tg = $1;
    my $w = $tg eq 'arm' ? 'word' : 'dword';
    my $ph = $tg eq 'arm' ? 32 : 56;
    my $align = $tg eq 'aarch64' ? '0x10000' : '0x1000';
    once(\$t, "  elf_header_tls:\n    entry\n    file_end\n    mem_end\n    phdrs\n",
        "  elf_header_tls:\n    entry\n    file_end\n    mem_end\n    phdrs\n    phdrs_end\n", 'elf_header_tls params');
    once(\$t, "    half\n      $ph\n    half\n      2\n",
        "    half\n      $ph\n    half\n      load_count\n        phdrs\n        phdrs_end\n", 'e_phnum');
    once(\$t, "    elf_header_tls: elf_header whose program headers are at phdrs (program_headers lays them out there), two: the load and the TLS image (PT_TLS, which glibc's static startup reads).\n",
        "    elf_header_tls: elf_header whose program headers are at phdrs, up to phdrs_end (load_count of them): the loads of the program's runs (loads, ttpc's word) and the TLS image (PT_TLS, which glibc's static startup reads).\n", 'elf_header_tls comment');
    once(\$t, "    elf_header_tls\n      _start\n      file_end\n      mem_end\n      phdrs\n",
        "    elf_header_tls\n      _start\n      file_end\n      mem_end\n      phdrs\n      phdrs_end\n", 'frame elf_header_tls');
    once(\$t, "    program_headers\n      file_end\n      mem_end\n    tls_header\n",
        "    loads\n      elf_base\n      file_end\n      mem_end\n    tls_header\n    phdrs_end:\n", 'frame loads');
    my $hdr = $tg eq 'arm'
        ? "    word\n      1\n    word\n      from_base\n        start\n    word\n      start\n    word\n      start\n    word\n      load_bytes\n        start\n        end\n    word\n      load_bytes\n        start\n        mem\n    word\n      flags\n    word\n      load_align\n"
        : "    word\n      1\n    word\n      flags\n    dword\n      from_base\n        start\n    dword\n      start\n    dword\n      start\n    dword\n      load_bytes\n        start\n        end\n    dword\n      load_bytes\n        start\n        mem\n    dword\n      load_align\n";
    my $count = $tg eq 'arm'
        ? "    sub\n      from\n      to\n      a0\n    srli\n      5\n      a0\n      a0\n"
        : "    sub\n      from\n      to\n      a0\n    srli\n      3\n      a0\n      a0\n    addi\n      9363\n      zero\n      t0\n    mul\n      t0\n      a0\n      a0\n    srli\n      16\n      a0\n      a0\n";
    my $what = $tg eq 'arm' ? '32 bytes each' : '56 bytes each, (n / 8) * 9363 >> 16 = n / 56 below 13107 headers';
    my $pg = $tg eq 'aarch64' ? '64K: the largest page an aarch64 kernel may have (4K, 16K, 64K), so that no page holds two runs' : '4K, the page';
    once(\$t, "  comment\n    frame: lays out a program whose page does not (no origin, no elf_header): its children go where program stands.\n",
        "  comment\n    load_header start end mem flags: the program header of a load (PT_LOAD) of the bytes from start to end, its memory to mem, flags 5 (R-X, code), 6 (RW, data) or 7 (RWX); ttpc's word loads lays out one per run of the program (gen/patches/segments.pl).\n"
        . "    load_bytes from to: to - from. load_align: what the runs are aligned to, $pg.\n    load_count from to: the program headers from from to to, $what.\n"
        . "  load_header:\n    start\n    end\n    mem\n    flags\n$hdr"
        . "  load_bytes:\n    from\n    to\n    sub\n      from\n      to\n      a0\n"
        . "  load_align:\n    addi\n      $align\n      zero\n      a0\n"
        . "  load_count:\n    from\n    to\n$count"
        . "  comment\n    loads base file_end mem_end: the frame's program headers, one load_header per run of the program from base: R-X (5) for a run of code, RW (6) for one of data, the last one's memory up to mem_end.\n"
        . "    ttpc takes this call itself (gen/patches/segments.pl); this body, one RWX load of it all (program_headers), is what a ttpc of before makes of it: ttpc3, compiling the tools in the bootstrap.\n"
        . "  loads:\n    base\n    file_end\n    mem_end\n    program_headers\n      file_end\n      mem_end\n"
        . "  comment\n    frame: lays out a program whose page does not (no origin, no elf_header): its children go where program stands.\n"
        . "    Its runs (gen/patches/segments.pl): code from elf_base, R-X, and data, RW, each from a page of its own; the last one, data, holds the program headers (loads, then the TLS header, up to phdrs_end) and the _end page.\n", 'frame comment');
    save();
    exit;
}

# ---- ttpc.ff

# segto, in the cc group beside datadefer
{
    my ($from, $to) = find(\$t, 'cc/datadefer');
    my $msg = "ttpc: more than 1000 runs of code and data in a program\\n";
    my $len = length("ttpc: more than 1000 runs of code and data in a program\n");
    substr($t, $to, 0) = "      segto:\n        comment\n          from here on the program is a run of kind a0, 1 code (R-X), 2 data (RW):\n          where the run so far is the other kind, pads to the target's load_align and records the run in seg_vars (0 the count, then per run its start and kind; the first run, code from the frame's base, is not recorded), \n          which the frame's loads lays out as program headers; nothing in compile time's JIT, without the frame, or in the TLS image (gen/patches/segments.pl)\n          a shared page without load_align (the one of before, which make refresh builds mkff with) pads to 4096\n"
        . asm(8, "
    enter2
    mv a0 s4
    la ccs t0
    ld CC_jit t0 t0
    bnez S9 t0
    call libbase
    ld 8 a0 t0
    beqz S9 t0
    la tls_vars t0
    ld 8 t0 t0
    bnez S9 t0
    la seg_vars s5
    ld 0 s5 t0
    li 1 t1
    beqz S1 t0
    slli 4 t0 t2
    add t2 s5 t2
    ld 0 t2 t1
S1:
    beq rel:S9 s4 t1
    li 1000 t2
    bgeu rel:S8 t2 t0
    la SN a0
    li 10 a1
    call libfind
    li 1 t1
    slli 12 t1 t1
    beqz SA a0
    la SN a0
    call tconst
    mv a0 t1
SA:
    addi -1 t1 t1
    la cur_pc t0
    ld 0 t0 t0
    neg t0 a0
    and t1 a0 a0
    call pad
    la cur_pc t0
    ld 0 t0 t0
    ld 0 s5 t1
    slli 4 t1 t2
    add t2 s5 t2
    sd 8 t0 t2
    sd 16 s4 t2
    addi 1 t1 t1
    sd 0 t1 s5
S9:
    leave2
S8:
    la SM a1
    li $len a2
    j die
") . "        SN:\n          ascii\n            load_align\\x00\n        SM:\n          ascii\n            $msg\n          align\n            4\n";
}

# a function starts code (in place of datasep.pl's pagepad after a round of data)
edit(\$t, 'cc/falign', asm(8, "
    la data_state t0
    ld 8 t0 t1
    beqz F1 t1
    sd 8 zero t0
    call pagepad
") => asm(8, "
    li 1 a0
    call segto
"));

# a round of data starts data
edit(\$t, 'cc/dataplace', asm(10, "
    call pagepad
    call dbgdata0
") => asm(10, "
    li 2 a0
    call segto
    call dbgdata0
"));

# a section starts data, before its __start_
edit(\$t, 'cc/secplace', "          SA2:\n" . asm(10, "
    li 1 t0
    sd 24 t0 s6
") => "          SA2:\n" . asm(10, "
    li 2 a0
    call segto
    li 1 t0
    sd 24 t0 s6
"));

# the TLS image is data: a C _start of the program's own takes it as its
# thread's (cc_settls), the TCB after it too (tlstcb)
edit(\$t, 'cc/tlsplace', "        T6:\n" . asm(10, "
    la irel_words a0
    addi 6 a0 a0
") => "        T6:\n" . asm(10, "
    li 2 a0
    call segto
    la irel_words a0
    addi 6 a0 a0
"));

# the end of the library: the last run, data
edit(\$t, 'cc/cc_library', asm(10, "
    call irelplace
    call dbgarea
") => asm(10, "
    call irelplace
    li 2 a0
    call segto
    call dbgarea
"));

# cc: a global placed where it stands starts data; an ifunc's word is put
# off as a global is (on ifadd's list at once), else it starts data; an
# asm definition with children starts code
edit(\$t, 'cc', asm(6, "
    mv s4 a0
    call datadefer
    bnez L8 a0
    mv s4 a0
    call gdalign
") => asm(6, "
    mv s4 a0
    call datadefer
    bnez L8 a0
    li 2 a0
    call segto
    mv s4 a0
    call gdalign
"), "    L31:\n" . asm(6, "
    call wordbits
    srli 3 a0 a0
") => "    L31:\n" . asm(6, "
    mv s4 a0
    call ifadd
    mv s4 a0
    call datadefer
    bnez L8 a0
    li 2 a0
    call segto
    call wordbits
    srli 3 a0 a0
"), "    LAL:\n" . asm(6, "
    mv s4 a0
    call asmalign
    li 0 a0
    leave2
") => "    LAL:\n" . asm(6, "
    lbu NODE_children_len s4 t0
    beqz LA1 t0
    li 1 a0
    call segto
LA1:
    mv s4 a0
    call asmalign
    li 0 a0
    leave2
"));

# dbgarea: room for 8 program headers, or the runs + 3 (seg_vars's count + 4)
edit(\$t, 'cc/dbgarea', asm(8, "
    li 1 t1
    li 448 s5
    bne rel:A1 t1 t0
    li 256 s5
") => asm(8, "
    la seg_vars t2
    ld 0 t2 t2
    addi 4 t2 t2
    li 8 t3
    bgeu rel:AK t3 t2
    li 8 t2
AK:
    li 56 s5
    mul t2 s5 s5
    li 1 t1
    bne rel:A1 t1 t0
    slli 5 t2 s5
"));
once(\$t, "room for dbgeh (gen/patches/ehframe.pl): 8 program headers, .eh_frame_hdr, .eh_frame, on arm .ARM.exidx, for the n functions dbg_fns\n",
    "room for dbgeh (gen/patches/ehframe.pl): 8 program headers (or the runs + 3, segments.pl),\n          .eh_frame_hdr, .eh_frame, on arm .ARM.exidx, for the n functions dbg_fns\n", 'dbgarea comment');

# dbgeh: as many headers as dbgarea's room takes
edit(\$t, 'dbgeh', asm(4, "
    ld 112 s4 t1
    li 6 t2
    bltu rel:E9 t1 t2
") => asm(4, "
    ld 112 s4 t1
    la seg_vars t2
    ld 0 t2 t2
    addi 4 t2 t2
    li 8 t3
    bgeu rel:EK t3 t2
    li 8 t2
EK:
    addi -2 t2 t2
    bltu rel:E9 t1 t2
"), asm(6, "
    ld 120 s4 t3
    slli 3 t3 t3
    add t3 t2 t2
    sd 168 t2 s4
") => asm(6, "
    ld 120 s4 t3
    la seg_vars t4
    ld 0 t4 t4
    addi 4 t4 t4
    li 8 t5
    bgeu rel:EL t5 t4
    li 8 t4
EL:
    mul t4 t3 t3
    add t3 t2 t2
    sd 168 t2 s4
"));

# dhead: the base from the first load, the sizes to the end of the last one
edit(\$t, 'dhead', asm(6, "
    ld 32 s4 t0
    bnez H2 t0
    mv s7 a0
    li 2 a1
    call dpf
    mv a0 s8
    mv s7 a0
    li 1 a1
    call dpf
    sub a0 s8 s8
    sd 16 s8 s4
    mv s7 a0
    li 4 a1
    call dpf
    sd 24 a0 s4
    mv s7 a0
    li 5 a1
    call dpf
    sd 32 a0 s4
    j H2
") => asm(6, "
    ld 32 s4 t0
    bnez H31 t0
    mv s7 a0
    li 2 a1
    call dpf
    mv a0 s8
    mv s7 a0
    li 1 a1
    call dpf
    sub a0 s8 s8
    sd 16 s8 s4
H31:
    mv s7 a0
    li 2 a1
    call dpf
    ld 16 s4 t0
    sub t0 a0 s8
    mv s7 a0
    li 4 a1
    call dpf
    add s8 a0 a0
    sd 24 a0 s4
    mv s7 a0
    li 5 a1
    call dpf
    add s8 a0 a0
    sd 32 a0 s4
    j H2
"));
once(\$t, "16 the base (PT_LOAD's vaddr - offset), 24 its filesz, 32 its memsz, 40 the code's",
    "16 the base (the first PT_LOAD's vaddr - offset),\n      24 32 the file's and the memory's size from it (to the last PT_LOAD's end, segments.pl), 40 the code's", 'dhead comment');

# dsects: .text only where a run of code is (the gaps between dbg_spec's
# parts clipped to the runs of code, DT)
edit(\$t, 'dsects', asm(6, "
    bgeu rel:M3 s8 s5
    li 1 a0
    li 1 a1
    li 6 a2
    mv s5 a3
    sub s5 s8 a4
    li 1 a5
    call dsec
") => asm(6, "
    bgeu rel:M3 s8 s5
    mv s5 a0
    mv s8 a1
    call DT
"), asm(6, "
    ld 48 s4 s8
    bgeu rel:M6 s8 s5
    li 1 a0
    li 1 a1
    li 6 a2
    mv s5 a3
    sub s5 s8 a4
    li 1 a5
    call dsec
") => asm(6, "
    ld 48 s4 s8
    bgeu rel:M6 s8 s5
    mv s5 a0
    mv s8 a1
    call DT
"));
{
    my ($from, $to) = find(\$t, 'dsects');
    substr($t, $to, 0) = asm(4, "
DT:
    enter5
    mv a0 s4
    mv a1 s5
    la seg_vars s6
    ld 0 s6 s7
    li 0 s8
DT1:
    bltu rel:DT9 s8 s7
    li 0 t0
    li 1 t1
    beqz DT2 s8
    slli 4 s8 t2
    add t2 s6 t2
    ld -8 t2 t0
    ld 0 t2 t1
DT2:
    li -1 t3
    bgeu rel:DT3 s7 s8
    slli 4 s8 t2
    add t2 s6 t2
    ld 8 t2 t3
DT3:
    addi 1 s8 s8
    li 1 t2
    bne rel:DT1 t2 t1
    mv t0 a3
    bltu rel:DT4 s4 t0
    j DT5
DT4:
    mv s4 a3
DT5:
    mv t3 t4
    bltu rel:DT6 t3 s5
    j DT7
DT6:
    mv s5 t4
DT7:
    bgeu rel:DT1 t4 a3
    sub a3 t4 a4
    li 1 a0
    li 1 a1
    li 6 a2
    li 1 a5
    call dsec
    j DT1
DT9:
    leave5
");
}
once(\$t, "the section headers of the program's memory: the null one, .text between dbg_spec's parts and up to the code's end,",
    "the section headers of the program's memory: the null one, .text between dbg_spec's parts and up to the code's end, where a run of code is (DT, segments.pl),", 'dsects comment');

# each pass starts with no runs
edit(\$t, 'compile_page', asm(6, "
    la ct_placed t0
    sd 0 zero t0
") => asm(6, "
    la ct_placed t0
    sd 0 zero t0
    la seg_vars t0
    sd 0 zero t0
"));

# -j's samples keep the runs
once(\$t, "    dword\n      2\n    dword\n      data_vars\n    dword\n      0\n    dword\n      8\n",
    "    dword\n      2\n    dword\n      data_vars\n    dword\n      0\n    dword\n      8\n    dword\n      2\n    dword\n      seg_vars\n    dword\n      0\n    dword\n      16\n", 'par_vars');

# the word loads (code_call), and loads_word beside code_call
{
    edit(\$t, 'code_call', asm(4, "
    mv s4 a0
    la str_bss a1
    li 3 a2
    call is_named
    bnez L7 a0
") => asm(4, "
    mv s4 a0
    la str_bss a1
    li 3 a2
    call is_named
    bnez L7 a0
    mv s4 a0
    la LS a1
    li 5 a2
    call is_named
    bnez L8 a0
"));
    my ($from, $to) = find(\$t, 'code_call');
    substr($t, $to, 0) = asm(4, "
L8:
    call cc_quiet
    bnez L2 a0
    mv s4 a0
    mv s5 a1
    call loads_word
    j L2
LS:
    ascii loads
    align 4
") . "  loads_word:\n    comment\n      loads base file_end mem_end, the frame's (gen/patches/segments.pl): the target's load_header / start / end / mem / flags per run of seg_vars (segto), \n      R-X (5) for code, RW (6) for data, each to the next run's start, the last one to file_end and its memory to mem_end; one RWX (7) load from base to file_end and mem_end where there are none\n"
    . asm(4, "
    enter8
    mv a0 s4
    mv a1 s5
    lbu NODE_children_len s4 t0
    li 3 t1
    bne rel:wrong_args t1 t0
    ld NODE_children s4 s6
    mv s5 a0
    ld 0 s6 a1
    li 0 a2
    call eval_arg
    mv a0 s7
    mv s5 a0
    ld 8 s6 a1
    li 0 a2
    call eval_arg
    mv a0 s8
    mv s5 a0
    ld 16 s6 a1
    li 0 a2
    call eval_arg
    mv a0 s9
    la seg_vars s10
    ld 0 s10 s11
    bnez D1 s11
    mv s7 a0
    mv s8 a1
    mv s9 a2
    li 7 a3
    call LH
    leave8
D1:
    li 0 s6
D2:
    bltu rel:D9 s6 s11
    mv s7 a0
    li 5 a3
    beqz D3 s6
    slli 4 s6 t0
    add t0 s10 t0
    ld -8 t0 a0
    ld 0 t0 t1
    li 1 t2
    beq rel:D3 t2 t1
    li 6 a3
D3:
    mv s8 a1
    mv s9 a2
    bgeu rel:D4 s11 s6
    slli 4 s6 t0
    add t0 s10 t0
    ld 8 t0 a1
    mv a1 a2
D4:
    call LH
    addi 1 s6 s6
    j D2
D9:
    leave8
LH:
    enter3
    mv a1 s4
    mv a2 s5
    mv a3 s6
    la lh_buf t5
    addi 352 t5 a1
    call HX
    mv s4 a0
    la lh_buf t5
    addi 376 t5 a1
    call HX
    mv s5 a0
    la lh_buf t5
    addi 400 t5 a1
    call HX
    mv s6 a0
    la lh_buf t5
    addi 424 t5 a1
    call HX
    la lh_buf t0
    la LN t1
    sd NODE_content t1 t0
    li 11 t1
    sb NODE_content_len t1 t0
    li 4 t1
    sb NODE_children_len t1 t0
    addi 320 t0 t1
    sd NODE_children t1 t0
    li 0 t2
LH1:
    slli 6 t2 t3
    addi 64 t3 t3
    add t0 t3 t3
    slli 3 t2 t4
    add t1 t4 t4
    sd 0 t3 t4
    li 24 t4
    mul t2 t4 t4
    addi 352 t4 t4
    add t0 t4 t4
    sd NODE_content t4 t3
    li 18 t4
    sb NODE_content_len t4 t3
    sb NODE_children_len zero t3
    addi 1 t2 t2
    li 4 t4
    bne rel:LH1 t4 t2
    la lh_buf a0
    li 0 a1
    call code_call
    leave3
HX:
    li 48 t0
    sb 0 t0 a1
    li 120 t0
    sb 1 t0 a1
    addi 17 a1 t1
    li 16 t2
HX1:
    andi 15 a0 t3
    li 10 t4
    bltu rel:HX2 t4 t3
    addi 39 t3 t3
HX2:
    addi 48 t3 t3
    sb 0 t3 t1
    srli 4 a0 a0
    addi -1 t1 t1
    addi -1 t2 t2
    bnez HX1 t2
    ret
LN:
    ascii load_header
    align 4
");
}

# the runs (seg_vars: a count, then 1000 runs of 16 bytes) and loads_word's call
# (lh_buf: a node, its 4 arguments' at 64, their pointers at 320, their texts at 352)
once(\$t, "  wt_big:\n", "  seg_vars:\n    reserve\n      16008\n  lh_buf:\n    reserve\n      448\n  wt_big:\n", 'wt_big');
save();

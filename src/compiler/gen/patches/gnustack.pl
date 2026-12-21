# gnustack.pl: F-22, a program the frame lays out has a PT_GNU_STACK
# program header, as ld writes one: the stack RW, not executable (flags 6,
# p_align 16, the rest 0). Without it the kernel's default (x86_64's
# executable stack, glibc's _dl_make_stack_executable in a static program)
# and glibc's tests that read it (elf's tst-execstack, tst-pt-gnu-stack)
# saw no header. The frame's program headers (segments.pl) end with it: the
# loads, the TLS header, then stack_header (each target's elf: macro, as
# tls_header) before phdrs_end; e_phnum (load_count) counts it, nothing
# after the table moves, the last load's sizes take its bytes. -g's room
# for the program headers again (dbgarea, dbgeh) is 8 or the runs + 4 now
# (seg_vars's count + 5): the program's runs, the TLS, PT_GNU_STACK,
# PT_GNU_EH_FRAME and arm's PT_ARM_EXIDX.
#
# Run on ttpc.ff and on macros/<target>.ff.txt of the 4 targets, then make
# refresh.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

if ($tf =~ m{macros/(riscv64|x86_64|aarch64|arm)\.ff\.txt$}) {
    my $tg = $1;
    my $w = $tg eq 'arm' ? 'word' : 'dword';
    # Elf64_Phdr: type, flags, offset, vaddr, paddr, filesz, memsz, align;
    # Elf32_Phdr: type, offset, vaddr, paddr, filesz, memsz, flags, align
    my @v = $tg eq 'arm'
        ? (['word', '0x6474e551'], map(['word', 0], 1 .. 5), ['word', 6], ['word', 16])
        : (['word', '0x6474e551'], ['word', 6], map(['dword', 0], 1 .. 5), ['dword', 16]);
    my $body = join '', map { "    $_->[0]\n      $_->[1]\n" } @v;
    once(\$t, "  comment\n    load_header start end mem flags:",
        "  comment\n    stack_header: the program header of the stack (PT_GNU_STACK, gen/patches/gnustack.pl): RW (6), not executable, as ld writes it; the frame's last.\n"
        . "  stack_header:\n$body"
        . "  comment\n    load_header start end mem flags:", 'stack_header');
    once(\$t, "    tls_header\n    phdrs_end:\n", "    tls_header\n    stack_header\n    phdrs_end:\n", 'frame stack_header');
    once(\$t, "holds the program headers (loads, then the TLS header, up to phdrs_end)",
        "holds the program headers (loads, the TLS header, then the stack's, up to phdrs_end)", 'frame comment');
    once(\$t, "the loads of the program's runs (loads, ttpc's word) and the TLS image (PT_TLS, which glibc's static startup reads).",
        "the loads of the program's runs (loads, ttpc's word), the TLS image (PT_TLS, which glibc's static startup reads) and the stack (PT_GNU_STACK).",
        'elf_header_tls comment');
    save();
    exit;
}

# ---- ttpc.ff: -g's room for the program headers, the runs + 4
edit(\$t, 'cc/dbgarea', asm(8, "
    la seg_vars t2
    ld 0 t2 t2
    addi 4 t2 t2
") => asm(8, "
    la seg_vars t2
    ld 0 t2 t2
    addi 5 t2 t2
"));
once(\$t, "room for dbgeh (gen/patches/ehframe.pl): 8 program headers (or the runs + 3, segments.pl),\n",
    "room for dbgeh (gen/patches/ehframe.pl): 8 program headers (or the runs + 4, segments.pl, gnustack.pl),\n", 'dbgarea comment');
edit(\$t, 'dbgeh', asm(4, "
    la seg_vars t2
    ld 0 t2 t2
    addi 4 t2 t2
") => asm(4, "
    la seg_vars t2
    ld 0 t2 t2
    addi 5 t2 t2
"), asm(6, "
    la seg_vars t4
    ld 0 t4 t4
    addi 4 t4 t4
") => asm(6, "
    la seg_vars t4
    ld 0 t4 t4
    addi 5 t4 t4
"));
save();

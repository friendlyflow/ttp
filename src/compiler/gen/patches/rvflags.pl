# rvflags.pl: F-23, riscv64's ELF header says what ld says of gcc's
# lp64d code: e_flags 5, EF_RISCV_RVC (1) | EF_RISCV_FLOAT_ABI_DOUBLE (4),
# where it said 0 (soft float, glibc's tests that compare a program's
# header with gcc's). Both of the target's headers, elf_header (a page of
# its own, the stages) and elf_header_tls (the frame's), as arm's say its
# EABI version 5 (0x05000000).
#
# Run on macros/riscv64.ff.txt, then make refresh.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

die "rvflags.pl: macros/riscv64.ff.txt only\n" unless $tf =~ m{macros/riscv64\.ff\.txt$};
once(\$t, "    dword\n      64\n    dword\n      0\n    word\n      0\n    half\n      64\n",
    "    dword\n      64\n    dword\n      0\n    word\n      5\n    half\n      64\n", 'elf_header e_flags');
once(\$t, "    dword\n      from_base\n        phdrs\n    dword\n      0\n    word\n      0\n    half\n      64\n",
    "    dword\n      from_base\n        phdrs\n    dword\n      0\n    word\n      5\n    half\n      64\n", 'elf_header_tls e_flags');
once(\$t, "    The 120 bytes of the header are elf_header's, so the program follows at the same place; its one program header there is no longer read.\n",
    "    The 120 bytes of the header are elf_header's, so the program follows at the same place; its one program header there is no longer read.\n"
    . "    e_flags 5 in both: EF_RISCV_RVC | EF_RISCV_FLOAT_ABI_DOUBLE, lp64d's, as ld writes for gcc's code (gen/patches/rvflags.pl).\n", 'e_flags comment');
save();

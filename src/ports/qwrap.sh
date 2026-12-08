#!/bin/sh
# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# qwrap.sh wrap|unwrap DIR "QEMU [OPTIONS]": a package's test suite on a
# target that is not the machine's, without binfmt_misc (which needs root):
# wrap moves each program of the build (DIR, an ELF executable) to
# NAME.qbin and puts in its place a script that runs it under qemu-user,
# its argv[0] the base of the name it was called by (-0: as PATH gives it
# natively; both runs of a check are wrapped the same; called by a symlink,
# the program the link leads to: coreutils' one program); unwrap puts them
# back. The scripts are newer than the objects: make takes them as made.
# Each script names its program by the path it has here, which a symlink
# to it leads to too: it runs no readlink of its own (coreutils' tests put
# src/ first in PATH, whose readlink is coreutils' and wrapped: on riscv64
# each wrapper's readlink ran another wrapper, 2130 of them, out of memory).
# QWRAP_ARGV0=path: the program's argv[0] is the path it was called by, not
# its base: GNU make re-executes itself by argv[0] (tests/features/temp_stdin
# makes a copy of make it can no longer execute; by the base, the re-exec
# found another make by PATH, the test died with make's command left the
# copy's, and every later test died too, its files left behind in tests/).
set -eu
what=$1 dir=$2 qemu=$3
a0='"${0##*/}"'
test "${QWRAP_ARGV0:-}" = path && a0='"$0"'
# (only the target's programs: an ELF of its machine, e_machine at byte 18;
# not the build machine's helpers a package makes and runs while it builds,
# GMP's gen-fac and gen-sieve, which make check ran again once wrapped)
case $qemu in
    qemu-x86_64*) mach=3e00 ;; qemu-aarch64*) mach=b700 ;; qemu-riscv64*) mach=f300 ;; qemu-arm*) mach=2800 ;; *) mach= ;;
esac
case $what in
wrap)
    find "$dir" -type f -perm -u+x ! -name '*.qbin' ! -name '*.so*' | while IFS= read -r f; do
        test "$(head -c 4 "$f" | od -An -tx1 | tr -d ' ')" = 7f454c46 || continue
        test -z "$mach" || test "$(od -An -tx1 -j 18 -N 2 "$f" | tr -d ' ')" = "$mach" || continue
        mv "$f" "$f.qbin"
        a=$(readlink -f "$f.qbin")
        case $a in *\'*) echo "qwrap.sh: a path with a quote: $a" >&2; exit 1 ;; esac
        printf '#!/bin/sh\nexec %s -0 %s '"'"'%s'"'"' "$@"\n' "$qemu" "$a0" "$a" > "$f"
        chmod +x "$f"
    done ;;
unwrap)
    find "$dir" -type f -name '*.qbin' | while IFS= read -r f; do
        mv "$f" "${f%.qbin}"
        touch "${f%.qbin}"
    done ;;
*) echo "usage: qwrap.sh wrap|unwrap DIR QEMU" >&2; exit 2 ;;
esac

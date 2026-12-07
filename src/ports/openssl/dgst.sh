#!/bin/sh
# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# dgst.sh GCC FF "QEMU" WORK SRC (port.mk's PKG_ROUNDTRIP: GCC and FF are
# the openssl programs, gcc's and ttpc's): openssl dgst of both on NIST's
# SHA test vectors (NIST_SHAVS, `nix develop`'s: CAVP's byte-oriented
# ShortMsg and LongMsg of SHA-1, SHA-224, SHA-256, SHA-384, SHA-512,
# SHA-512/224 and SHA-512/256; not the Monte Carlo ones, 100000 chained
# digests each). Each message a file, one dgst -r of all a .rsp's files by
# each program. "NAME PASS" or "NAME FAIL:what" a vector (NAME: the .rsp's
# and the message's length in bits): what is gcc, its digest not NIST's;
# ff, ttpc's not NIST's; exit, a program's exit status not 0.
set -u
G=$1 F=$2 Q=$3 W=$4
V=${NIST_SHAVS:?dgst.sh: NIST_SHAVS is not set: run this in nix develop}
test -e "$G.gcc" && G=$G.gcc
cd "$W" || exit 1
for r in SHA1 SHA224 SHA256 SHA384 SHA512 SHA512_224 SHA512_256; do
    a=$(echo "$r" | tr A-Z_ a-z-)
    for k in ShortMsg LongMsg; do
        n=$r$k d=$W/$n
        rm -rf "$d"; mkdir -p "$d/m"
        # (the messages, each m/LEN, and the expected digests, md: "LEN DIGEST")
        perl -ne 'BEGIN { ($d) = @ARGV; @ARGV = () } $l = $1 if /^Len = (\d+)/;
            if (/^Msg = ([0-9a-f]+)/) { open my $o, ">", "$d/m/$l" or die; binmode $o; print $o pack("H*", $l ? $1 : ""); close $o }
            if (/^MD = ([0-9a-f]+)/) { print "$l $1\n" }' "$d" < "$V/$n.rsp" > "$d/md" || exit 1
        test -s "$d/md" || { echo "dgst.sh: no vectors in $V/$n.rsp" >&2; exit 1; }
        (cd "$d/m" && $Q "$G" dgst -"$a" -r $(cut -d' ' -f1 ../md)) > "$d/gcc.out"; eg=$?
        (cd "$d/m" && $Q "$F" dgst -"$a" -r $(cut -d' ' -f1 ../md)) > "$d/ff.out"; ef=$?
        while read -r l md; do
            why=
            test "$(sed -n "s/^\([0-9a-f]*\) \*$l\$/\1/p" "$d/gcc.out")" = "$md" || why="$why,gcc"
            test "$(sed -n "s/^\([0-9a-f]*\) \*$l\$/\1/p" "$d/ff.out")" = "$md" || why="$why,ff"
            test $eg = 0 && test $ef = 0 || why="$why,exit$eg/$ef"
            echo "$n-$l $(test -n "$why" && echo "FAIL:${why#,}" || echo PASS)"
        done < "$d/md"
    done
done

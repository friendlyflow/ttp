#!/bin/sh
# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# roundtrip.sh GCC FF "QEMU" WORK SRC (port.mk's PKG_ROUNDTRIP: GCC and FF
# are example, the first program; minigzip is beside each): zlib's round
# trip through minigzip. Inputs in WORK/in: a tar of zlib's source (SRC),
# minigzip itself, an empty file, zeros, random bytes, zlib's C. For each
# input and options (levels 1, 6 and 9, filtered -f, Huffman only -h, RLE
# -r): both minigzips compress it (from stdin) and must make the same bytes,
# each decompresses the other's to the input. "NAME PASS" or "NAME FAIL:what".
set -u
G=$(dirname "$1")/minigzip F=$(dirname "$2")/minigzip Q=$3 W=$4 S=$5
test -e "$G.gcc" && G=$G.gcc
cd "$W" || exit 1
run () { $Q "$@"; }
mkdir -p in
tar -cf in/src.tar -C "$S" --sort=name --mtime=@1000000000 --owner=0 --group=0 --numeric-owner . || exit 1
cp "$G" in/prog
: > in/empty
head -c 1000000 /dev/zero > in/zeros
perl -e 'srand(1); print map { chr int rand 256 } 1 .. 300000' > in/random
cat "$S"/*.c > in/text
for f in in/*; do
    b=${f#in/}
    for no in 1:-1 6:-6 9:-9 f:-6_-f h:-6_-h r:-6_-r; do
        n=${no%%:*} o=$(echo "${no#*:}" | tr _ ' ')
        why=
        run "$G" $o < "$f" > a.g; eg=$?
        run "$F" $o < "$f" > a.f; ef=$?
        test $eg = $ef || why="$why,exit$eg/$ef"
        cmp -s a.g a.f || why="$why,bytes"
        { run "$F" -d < a.g > d.gf && cmp -s d.gf "$f"; } || why="$why,ffreads"
        { run "$G" -d < a.f > d.fg && cmp -s d.fg "$f"; } || why="$why,gccreads"
        echo "$b-$n $(test -n "$why" && echo "FAIL:${why#,}" || echo PASS)"
    done
done

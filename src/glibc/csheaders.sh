#!/bin/sh
# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# csheaders.sh "CSEMA" SHARED CC WORK: csema -l's file headers of a
# program's tree (as port.mk's -p -N -B) where a unit of a folder of the
# build is a file the build made and compiled there, without -g (no second
# line's folder in its .i): curl's tests/libtest/libtests.c, `gcc -c
# libtests.c` in tests/libtest, whose one comment is checksrc's word
# "!checksrc! disable COPYRIGHT all". Its source is that folder's, not the
# build's top ("cannot open build/gen.c"), and that comment is no license
# it cannot name. WORK is made new.
set -eu
cs=$1 shared=$2 cc=$3 w=$4
rm -rf "$w"; mkdir -p "$w/src" "$w/build/sub"
echo "the tree's license" > "$w/src/COPYING"
printf '/* !checksrc! disable COPYRIGHT all */\nint main (void) { return 0; }\n' > "$w/build/sub/gen.c"
(cd "$w/build/sub" && $cc -E gen.c -o gen.i)
if ! $cs -l -t x86_64 -s "$w/src" -S "$shared" -p gen -N csheaders-1 MIT COPYING -B "$w/build" "$w/build/sub/gen.i=sub/gen.i" -- main > "$w/gen.ff.txt" 2> "$w/gen.err"; then
    echo "csheaders-check: csema -l failed: $(tail -1 "$w/gen.err")"; exit 1
fi
grep -q '^    csheaders-1 build/sub/gen.c$' "$w/gen.ff.txt" || { echo "csheaders-check: no header of build/sub/gen.c in $w/gen.ff.txt"; exit 1; }
echo "csheaders-check: a built unit's source in its own folder, checksrc's comment no license"

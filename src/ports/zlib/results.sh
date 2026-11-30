#!/bin/sh
# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# results.sh DIR: zlib's make test (DIR: port.mk's check folder, its
# make.log) as "NAME RESULT" for ../checktable.sh: teststatic and test64,
# each "*** zlib test OK ***" (PASS) or FAILED; one not run, ERROR.
set -u
f=$1/make.log
for t in "static:zlib test" "64:zlib 64-bit test"; do
    n=${t%%:*} m=${t#*:}
    if grep -q "\*\*\* $m OK \*\*\*" "$f" 2>/dev/null; then echo "test$n PASS"
    elif grep -q "\*\*\* $m FAILED \*\*\*" "$f" 2>/dev/null; then echo "test$n FAIL"
    else echo "test$n ERROR"; fi
done

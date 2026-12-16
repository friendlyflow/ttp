#!/bin/sh
# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# results.sh DIR: each test of a run of bash's tests (DIR: port.mk's check
# folder, runtests.sh's tests/results/NAME) as "NAME RESULT", for
# ../checktable.sh: PASS where its output holds no diff's lines (a hunk's
# "NcN", "< ", "> ", "---"), as bash's run-all says any output may be an
# anomaly but its warnings are expected; else FAIL:HASH, of its output with
# the build's folder and every number of 5 digits or more (a pid, a temp
# file's) made one, so that gcc's and ttpc's equal only on the same failure
# (on this machine some fail on both: no /bin/echo, /bin/cat).
set -u
d=$1/tests/results
test -d "$d" || { echo "results ERROR"; exit 0; }
for f in "$d"/run-*; do
    n=${f##*/}
    if grep -q -E '^([0-9]+(,[0-9]+)?[acd][0-9]+(,[0-9]+)?|[<>] .*|[<>]|---)$' "$f"; then
        h=$(sed -E 's|/[^ :]*/ref/|REF/|g; s/[0-9]{5,}/N/g' "$f" | md5sum | cut -c1-8)
        echo "$n FAIL:$h"
    else echo "$n PASS"; fi
done

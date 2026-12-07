#!/bin/sh
# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# results.sh DIR: OpenSSL's make test (DIR: port.mk's check folder, its
# make.log, test/run_tests.pl's TAP::Harness lines) as "NAME RESULT" for
# ../checktable.sh, a line a recipe: "20-test_dgst.t .... ok" PASS,
# "skipped: why" SKIP, anything else (Dubious, Failed n/m subtests, no
# result: on the lines after) FAIL.
set -u
sed -n 's/^\([0-9][0-9]-test_[A-Za-z0-9_-]*\)\.t \.*[ ]*\(.*\)$/\1 \2/p' "$1/make.log" | while read -r n r; do
    case $r in
        ok|"ok "*) echo "$n PASS" ;;
        skipped*) echo "$n SKIP" ;;
        *) echo "$n FAIL" ;;
    esac
done

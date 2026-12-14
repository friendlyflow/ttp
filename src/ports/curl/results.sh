#!/bin/sh
# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# results.sh DIR: curl's runtests.pl -am (DIR: port.mk's check folder, its
# make.log: "PASS: 1 - name", "FAIL: 2 - name", "SKIP: 3 - name") as
# "NAME RESULT" for ../checktable.sh, NAME the test's number.
set -u
sed -n 's/^\(PASS\|FAIL\|SKIP\|XFAIL\|IGNORED\): \([0-9][0-9]*\) .*$/test\2 \1/p' "$1/make.log"

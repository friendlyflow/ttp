#!/bin/sh
# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# results.sh DIR: Nettle's make check (DIR: port.mk's check folder, its
# make.log: run-tests' lines "PASS: name", "FAIL: name", "SKIP: name") as
# "NAME RESULT" for ../checktable.sh.
set -u
sed -n 's/^\(PASS\|FAIL\|SKIP\): \(.*\)$/\2 \1/p' "$1/make.log"

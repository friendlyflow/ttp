#!/bin/sh
# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# check.sh "CTESTS" "NOSTATIC" JOBS MAKEARG...: GnuTLS's make check (port.mk's
# PKG_CHECKRUN, in the build's folder): in tests/, the C tests CTESTS (those
# of ttpc's) and every script test, with every check program built but
# NOSTATIC (tests that put their own gnutls_rnd or time in place of the
# library's: no static link); then tests/cert-tests (certtool's scripts).
# The other C tests are not run (gcc's both times). MAKEARG: make's
# variables (LDFLAGS=...).
set -u
ctests=$1 nostatic=$2 jobs=$3; shift 3
cat > tests/ttp-vars.mk <<'EOT'
include Makefile
ttp-vars:
	@echo "$(check_PROGRAMS)"
	@echo "$(filter %.sh,$(TESTS))"
EOT
vars=$(cd tests && env -u MAKEFLAGS make -s -f ttp-vars.mk ttp-vars) || exit 1
progs= scripts=
progs=$(echo "$vars" | sed -n 1p) scripts=$(echo "$vars" | sed -n 2p)
keep=
for p in $progs; do case " $nostatic " in *" $p "*) ;; *) keep="$keep $p" ;; esac; done
rm -f tests/ttp-vars.mk
st=0
env -u MAKEFLAGS make -j"$jobs" -C tests check SUBDIRS=. TESTS="$ctests $scripts" check_PROGRAMS="$keep" "$@" || st=1
env -u MAKEFLAGS make -j"$jobs" -C tests/cert-tests check "$@" || st=1
exit $st

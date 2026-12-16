#!/bin/sh
# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# locale.sh: `locale` in a port's check (port.mk's PB/locale-bin/locale):
# `locale -a` lists C, POSIX and LOCPATH's locales (the check's, which
# glibc's locale -a does not read); anything else is glibc's locale
# (LOCALE_REAL, nix develop's, the same glibc's as LOCALEDEF).
if test "$*" = -a; then printf '%s\n' C POSIX; test -z "$LOCPATH" || ls "$LOCPATH"; exit 0; fi
exec "$LOCALE_REAL" "$@"

# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# GNU bash 5.3 in ff: upstream's tarball, nixpkgs' bash.src (by its hash,
# GNUBASH_SRC in `nix develop`, which passes no variable named BASH_*),
# built by ../port.mk: bash, its builtins, and the readline, history, glob,
# sh and termcap libraries it carries.
#
#   make GTARGET=x86_64 ref units ff check
#
# Not built: bash's own malloc (glibc's: --without-bash-malloc), the
# translations (NLS), the loadable builtins (a static program loads no
# shared object). Readline on bash's own termcap (no curses in the sysroot).
# The same for gcc's program and ttpc's.
PKG := bash
PKG_VERSION := 5.3
PKG_SRC = $(GNUBASH_SRC)
PKG_LICENSE := GPL-3.0-or-later
PKG_PROGRAM := bash
PKG_CONFIGURE := --disable-nls --without-bash-malloc --without-installed-readline
# (RM=true: builtins/Makefile removes each builtin's .c, made by mkbuiltins
# from its .def, right after compiling it; units needs it for cpp's .i)
PKG_BUILDFLAGS := RM=true
# the test suite: bash's own (tests/run-*, not automake's): each run-* by
# runtests.sh, its output kept in tests/results (results.sh: a test whose
# output holds diff's lines failed)
PKG_CHECKTARGET := tests TESTSCRIPT=$(CURDIR)/runtests.sh
# (GCONV_PATH: the sysroot's gconv-modules, where a static glibc finds that
# a locale asked for as fr_FR.ISO8859-1 or ja_JP.SJIS is its ISO-8859-1,
# SHIFT_JIS: without it setlocale fails, for gcc's bash and ttpc's alike)
PKG_CHECKRUN = env GCONV_PATH=$(firstword $(wildcard $(SYSROOT)/usr/lib*/gconv)) $(SUBMAKE) -j$(JOBS) $(PKG_CHECKTARGET) $(PKG_BUILDFLAGS) $(PKG_CHECKFLAGS)
PKG_CHECKFILES := -path './tests/results/*'
PKG_RESULTS := $(CURDIR)/results.sh
# the locales its tests ask for (intl, glob, unicode1, unicode2)
PKG_LOCALES := en_US:UTF-8:en_US.utf8 de_DE:UTF-8:de_DE.utf8 fr_FR:ISO-8859-1:fr_FR.iso88591 \
	zh_TW:BIG5:zh_TW.big5 ja_JP:SHIFT_JIS:ja_JP.sjis ru_RU:CP1251:ru_RU.cp1251
include ../port.mk

# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# zlib 1.3.2 in ff (wave C2: curl, git and perf link it): upstream's tarball,
# a flake input pinned by its hash (ZLIB_SRC in `nix develop`), built by
# ../port.mk with its own configure (not autoconf's: PKG_CONFIGURE_STYLE
# env), static: its test programs example and minigzip, and their 64-bit
# file offset builds example64 and minigzip64, each a tree and a program
# with the parts of libz.a it links.
#
#   make GTARGET=x86_64 ref units ff check
#
# The test suite is make test's (example's checks of the library and
# minigzip | minigzip -d, each a line OK or FAILED: results.sh); beside it,
# the lane's round trip: minigzip's of each program read by the other.
PKG := zlib
PKG_VERSION := 1.3.2
PKG_SRC = $(ZLIB_SRC)
PKG_LICENSE := Zlib
PKG_COPYING := LICENSE
PKG_CONFIGURE_STYLE := env
PKG_CONFIGURE := --static
PKG_PROGRAMS := example minigzip example64 minigzip64
PKG_CHECKTARGET := test
PKG_CHECKFILES := -name '*.no-such-file'
PKG_RESULTS := $(CURDIR)/results.sh
PKG_ROUNDTRIP := $(CURDIR)/roundtrip.sh
include ../port.mk

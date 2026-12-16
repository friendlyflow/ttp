# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# libtasn1 4.21.0 in ff (wave C2: GnuTLS builds on it): upstream's tarball,
# a flake input pinned by its hash (LIBTASN1_SRC in `nix develop`), built by
# ../port.mk, static: its tools asn1Parser, asn1Coding and asn1Decoding and
# the C tests of tests/ (make check builds them, no TESTS: run nothing),
# each a tree and a program with the parts of libtasn1.a it links.
#
#   make GTARGET=x86_64 ref units ff check
#
# The test suite is make check's (automake's): the C tests and the scripts
# that run the tools.
PKG := libtasn1
PKG_VERSION := 4.21.0
PKG_SRC = $(LIBTASN1_SRC)
PKG_LICENSE := LGPL-2.1-or-later AND GPL-3.0-or-later
PKG_COPYING := COPYING.LESSERv2
PKG_CONFIGURE := --disable-shared --enable-static --disable-doc --disable-valgrind-tests
TASN1_TESTS := Test_parser Test_tree Test_encoding Test_indefinite Test_errors Test_simple Test_overflow \
    Test_strings Test_choice Test_encdec copynode coding-decoding2 strict-der Test_choice_ocsp \
    ocsp-basic-response octet-string coding-long-oid object-id-decoding spc_pe_image_data setof \
    CVE-2018-1000654 reproducers object-id-encoding version
PKG_PROGRAMS := src/asn1Parser src/asn1Coding src/asn1Decoding $(TASN1_TESTS:%=tests/%)
# (libtool links a program with LDFLAGS' -static still dynamic, as xz's:
# -all-static, libtool's word for gcc's -static, at make's time)
PKG_BUILDFLAGS = LDFLAGS='$(PKG_LDFLAGS) -all-static'
PKG_REFMORE = check TESTS= $(PKG_BUILDFLAGS)
include ../port.mk

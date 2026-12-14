# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# curl 8.22.0 in ff (wave C2): upstream's tarball, fetched by nixpkgs' hash
# (CURL_SRC in `nix develop`), built by ../port.mk on the reference builds
# of OpenSSL (TLS) and zlib (PKG_DEPS), static, without nghttp2, libpsl,
# brotli, zstd, libidn2, LDAP or libssh, the same for gcc's build and
# ttpc's: the curl program and the bundle of its C tests (libtests), each a
# tree and a program of ttpc's.
#
#   make GTARGET=x86_64 ref units ff check
#
# The check is its own test suite, runtests.pl with its local servers (its
# servers bundle stays gcc's), run directly (its make test says "cannot run
# the tests when cross-compiling"); results.sh reads its automake-style lines.
# (OpenSSL's stage by --with-openssl, without pkg-config (nix develop has
# none): its archives in lib64 on some targets are port.mk's PKG_LDFLAGS')
PKG := curl
PKG_VERSION := 8.22.0
PKG_SRC = $(CURL_SRC)
PKG_LICENSE := curl
PKG_DEPS := openssl zlib
PKG_CSHEAP := 48
PKG_DEPTREE_openssl := openssl-3.5.8 'Apache-2.0' LICENSE.txt
PKG_DEPTREE_zlib := zlib-1.3.2 'Zlib' LICENSE
DEPST = $(HOME)/.cache/ttp/build/$(WT)/ports/$(1)/$(GTARGET)/stage
PKG_CONFIGURE = --disable-shared --enable-static --with-openssl=$(call DEPST,openssl)/usr/local \
    --with-zlib=$(call DEPST,zlib)/usr/local --without-libpsl --without-nghttp2 --without-brotli \
    --without-zstd --without-libidn2 --without-libssh2 --without-libssh --without-librtmp \
    --without-libgsasl --disable-ldap --disable-ldaps --disable-docs --without-ca-bundle \
    --without-ca-path --disable-threaded-resolver
# (CURL_DISABLE_TYPECHECK, both builds: typecheck-gcc.h's checks of each
# curl_easy_setopt's argument, compile-time only, made the bundle of tests'
# .i 105 MB, past cpp's (ff) memory)
PKG_DEFINES := -DCURL_DISABLE_TYPECHECK
# (the bundle of C tests, libtests, after ttpc's fault F-6: lib557 calls
# curl_msnprintf with 131 arguments, ttpc takes 64 at most; until then
# CURL_LIBTESTS is empty: curl alone, and the tests of a <tool> (libtests'
# 364, the 7 of unit tests' bundles, not built) left out by runtests' !N)
CURL_LIBTESTS ?=
PKG_PROGRAMS := src/curl $(if $(CURL_LIBTESTS),tests/libtest/libtests)
CURL_NOTOOL = $(if $(CURL_LIBTESTS),,$$(cd $(SRCDIR)/tests/data && grep -l "<tool>" test* | sed "s/^test/!/"))
PKG_BUILDFLAGS = LDFLAGS='$(PKG_LDFLAGS) -all-static'
# (the test bundles and servers built, in ffcc's record)
PKG_REFMORE = -C tests/libtest $(PKG_BUILDFLAGS) && $(SUBMAKE) -C tests/server $(PKG_BUILDFLAGS)
# (-n: without valgrind, which nix develop has; its tests stay in the source's tests folder)
# (LC_ALL=C: perl's warnings of a locale nix's glibc has not, written amid
# runtests' result lines, cut one: test1276 missing)
PKG_CHECKRUN = sh -c 'cd tests && LC_ALL=C srcdir=$(SRCDIR)/tests perl $(SRCDIR)/tests/runtests.pl -a -am -n ~flaky ~timing-dependent -j$(JOBS) $(CURL_NOTOOL)'
PKG_CHECKFILES := -name '*.no-such-file'
PKG_RESULTS := $(CURDIR)/results.sh
PKG_CHECKSECS := 14400
include ../port.mk

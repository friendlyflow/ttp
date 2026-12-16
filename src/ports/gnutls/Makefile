# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# GnuTLS 3.8.13 in ff (wave C2: curl's other TLS, on nettle, GMP and
# libtasn1): upstream's tarball, fetched by nixpkgs' hash (GNUTLS_SRC in
# `nix develop`), built by ../port.mk on its PKG_DEPS' reference builds,
# static, with its C alone (no hardware acceleration, no padlock), its own
# copy of libunistring, without p11-kit, idn, TPM, libdane, C++, zlib,
# brotli or zstd, the same for gcc's build and ttpc's: its tools and its C
# tests (GNUTLS_CTESTS), each a tree and a program with the parts of
# libgnutls.a and its dependencies' archives it links.
#
#   make GTARGET=x86_64 ref units ff check
#
# (the dependencies by flags, not pkg-config: their stages' .pc files name
# /usr/local; their -I and -L are port.mk's PKG_CPPFLAGS and PKG_LDFLAGS.
# Its configure wants a pkg-config all the same: nix develop's
# TTP_PKG_CONFIG, which finds nothing (PKG_CONFIG_LIBDIR a folder that is not))
PKG := gnutls
PKG_VERSION := 3.8.13
PKG_SRC = $(GNUTLS_SRC)
PKG_LICENSE := LGPL-2.1-or-later AND GPL-3.0-or-later
PKG_COPYING := COPYING.LESSERv2
PKG_DEPS := gmp nettle libtasn1
PKG_CSHEAP := 48
PKG_DEPTREE_gmp := gmp-6.3.0 '(LGPL-3.0-or-later OR GPL-2.0-or-later)' COPYING.LESSERv3
PKG_DEPTREE_nettle := nettle-3.10.2 '(LGPL-3.0-or-later OR GPL-2.0-or-later)' COPYING.LESSERv3
PKG_DEPTREE_libtasn1 := libtasn1-4.21.0 'LGPL-2.1-or-later' COPYING.LESSERv2
# (mktime: glibc's works; off the machine's own target configure cannot run
# its test, guesses no, and gnulib's mktime.o in src/gl then clashes with
# libc.a's __mktime_internal in the static link, as findutils')
# (CXX=no: libtool's C++ probe skipped, --disable-cxx is not enough: no cross
# g++ for riscv64, aarch64 and arm, "C++ preprocessor /lib/cpp fails sanity check")
DEPFLAG = -I$(HOME)/.cache/ttp/build/$(WT)/ports/$(1)/$(GTARGET)/stage/usr/local/include
PKG_CONFIGURE = --disable-shared --enable-static --with-included-unistring --without-p11-kit --without-idn \
    --without-tpm --without-tpm2 --disable-libdane --disable-hardware-acceleration --disable-padlock \
    --disable-cxx CXX=no gl_cv_func_working_mktime=yes --disable-doc --disable-nls --without-zlib --without-brotli --without-zstd \
    --disable-valgrind-tests PKG_CONFIG=$(TTP_PKG_CONFIG) PKG_CONFIG_LIBDIR=$(PB)/no-pkgconfig \
    NETTLE_CFLAGS=$(call DEPFLAG,nettle) NETTLE_LIBS=-lnettle \
    HOGWEED_CFLAGS=$(call DEPFLAG,nettle) HOGWEED_LIBS='-lhogweed -lgmp' \
    GMP_CFLAGS=$(call DEPFLAG,gmp) GMP_LIBS=-lgmp \
    LIBTASN1_CFLAGS=$(call DEPFLAG,libtasn1) LIBTASN1_LIBS=-ltasn1
# (srptool: GnuTLS builds it only with SRP, off by default)
GNUTLS_TOOLS := certtool gnutls-cli gnutls-serv gnutls-cli-debug psktool ocsptool
# (ctests.txt: the C tests of tests/'s TESTS that link statically, all but
# GNUTLS_NOSTATIC; all of them with GNUTLS_ALLTESTS=1 (x86_64, about 13 hours
# on 2 slots); otherwise, on every target, a sample:
# handshakes (TLS 1.2, 1.3, DTLS, resumption, PSK, anonymous), x509 and its
# requests, lists and signatures, PKCS #7, #8, #12, the record layer,
# ciphers, hashes, key exchange)
GNUTLS_NOSTATIC := rng-no-onload tls13/prf tls13/prf-early tls13-early-data tls13-early-data-neg
GNUTLS_SAMPLE := simple mini-x509 mini-record mini-record-2 tls12-cert-key-exchange tls13-cert-key-exchange \
    tls12-cipher-neg tls13-cipher-neg tls13/key_update tls13/hello_retry_request tls12-resume-x509 \
    tls13-resume-psk mini-dtls-record dtls12-cert-key-exchange record-sizes record-pad pskself anonself \
    x509self chainverify crt_apis crq_apis crl_apis x509sign-verify sign-verify privkey-keygen \
    pkcs12_encode pkcs7 aead-cipher-vec gnutls_hmac_fast base64 hostname-check name-constraints ocsp \
    rsa-encrypt-decrypt key-import-export dh-compute ecdh-compute
GNUTLS_ALLTESTS ?=
GNUTLS_CTESTS ?= $(if $(GNUTLS_ALLTESTS),$(shell cat $(CURDIR)/ctests.txt),$(GNUTLS_SAMPLE))
PKG_PROGRAMS := $(GNUTLS_TOOLS:%=src/%) $(GNUTLS_CTESTS:%=tests/%)
# (tests/prf and tests/tls13/prf: names by path, tls13-prf; the tools src-certtool ...)
PKG_NAMEDROP := tests/
PKG_BUILDFLAGS = LDFLAGS='$(PKG_LDFLAGS) -all-static'
# (the C tests of ttpc's built, not run, in ffcc's record)
PKG_REFMORE = -C tests $(GNUTLS_CTESTS) $(PKG_BUILDFLAGS)
PKG_CHECKRUN = sh $(CURDIR)/check.sh '$(GNUTLS_CTESTS)' '$(GNUTLS_NOSTATIC)' $(JOBS) $(PKG_BUILDFLAGS)
PKG_CHECKSECS := 14400
include ../port.mk

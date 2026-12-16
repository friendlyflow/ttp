# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# Nettle 3.10.2 in ff (wave C2: GnuTLS builds on it): upstream's tarball, a
# flake input pinned by its hash (NETTLE_SRC in `nix develop`), built by
# ../port.mk on GMP (PKG_DEPS: gmp's reference build installed), static,
# with its C alone (--disable-assembler, not fat), the same for gcc's build
# and ttpc's: all 115 C test programs of its testsuite, each a tree and a
# program with the parts of libnettle.a, libhogweed.a and libgmp.a it links,
# and its tools (sexp-conv, nettle-hash, nettle-pbkdf2, nettle-lfib-stream,
# pkcs1-conv), which tools/'s tests run.
#
#   make GTARGET=x86_64 ref units ff check
#
# The test suite is its own (testsuite/run-tests: "PASS: name" lines,
# results.sh), without the side-channel tests (valgrind).
PKG := nettle
PKG_VERSION := 3.10.2
PKG_SRC = $(NETTLE_SRC)
PKG_LICENSE := LGPL-3.0-or-later OR GPL-2.0-or-later
PKG_COPYING := COPYING.LESSERv3
PKG_DEPS := gmp
PKG_CSHEAP := 24
PKG_DEPTREE_gmp := gmp-6.3.0 '(LGPL-3.0-or-later OR GPL-2.0-or-later)' COPYING.LESSERv3
# (CC_FOR_BUILD: the machine's own gcc for eccdata, a helper the build runs:
# on x86_64 it took CC, the target's, whose link lacked the sysroot's flags;
# CXX=false: no C++ test (cxx-test), as a C++ compiler of the target there is not)
PKG_CONFIGURE := --disable-shared --disable-assembler --disable-fat --disable-openssl --disable-documentation \
    CC_FOR_BUILD=gcc CXX=false
NETTLE_TESTS := aes-test aes-keywrap-test arcfour-test arctwo-test balloon-test blowfish-test bcrypt-test \
    cast128-test base16-test base64-test camellia-test chacha-test cnd-memcpy-test des-test des3-test md2-test \
    md4-test md5-test md5-compat-test memeql-test memxor-test gosthash94-test ripemd160-test hkdf-test \
    salsa20-test sha1-test sha224-test sha256-test sha384-test sha512-test sha512-224-test sha512-256-test \
    sha3-permute-test sha3-224-test sha3-256-test sha3-384-test sha3-512-test shake128-test shake256-test \
    streebog-test sm3-test sm4-test serpent-test twofish-test version-test knuth-lfib-test cbc-test cfb-test \
    ctr-test gcm-test eax-test ccm-test cmac-test ocb-test siv-cmac-test siv-gcm-test poly1305-test \
    chacha-poly1305-test hmac-test umac-test meta-hash-test meta-cipher-test meta-aead-test meta-armor-test \
    meta-mac-test buffer-test yarrow-test xts-test pbkdf2-test x86-ibt-test drbg-ctr-aes256-test sexp-test \
    sexp-format-test rsa2sexp-test sexp2rsa-test bignum-test random-prime-test pkcs1-test \
    pkcs1-sec-decrypt-test pss-test rsa-sign-tr-test pss-mgf1-test rsa-pss-sign-tr-test rsa-test \
    rsa-encrypt-test rsa-keygen-test rsa-oaep-encrypt-test rsa-sec-decrypt-test rsa-compute-root-test dsa-test \
    dsa-keygen-test curve25519-dh-test curve448-dh-test ecc-mod-arith-test ecc-mod-test ecc-modinv-test \
    ecc-redc-test ecc-sqrt-test ecc-dup-test ecc-add-test ecc-mul-g-test ecc-mul-a-test ecdsa-sign-test \
    ecdsa-verify-test ecdsa-keygen-test ecdh-test eddsa-compress-test eddsa-sign-test eddsa-verify-test \
    ed25519-test ed448-test gostdsa-sign-test gostdsa-verify-test gostdsa-keygen-test gostdsa-vko-test
PKG_PROGRAMS := $(NETTLE_TESTS:%=testsuite/%) tools/sexp-conv tools/nettle-hash tools/nettle-pbkdf2 tools/nettle-lfib-stream tools/pkcs1-conv
# (CFLAGS at make's time without configure's -ggdb3, whose gcc -E writes every
# macro's #define into the .i, which cpp (ff) has no form for; the same for
# both builds)
PKG_BUILDFLAGS = CFLAGS='-g -O2 -Wall'
PKG_REFMORE = -C testsuite $(NETTLE_TESTS) $(PKG_BUILDFLAGS)
PKG_CHECKTARGET := check
PKG_CHECKFILES := -name '*.no-such-file'
PKG_RESULTS := $(CURDIR)/results.sh
include ../port.mk

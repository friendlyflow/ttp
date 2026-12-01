# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# OpenSSL 3.5.8 in ff (wave C2): upstream's tarball, a flake input pinned by
# its hash (OPENSSL_SRC in `nix develop`), built by ../port.mk with its own
# Configure (perl: PKG_CONFIGURE_STYLE openssl), static: the openssl
# program, a tree and a program with the parts of libssl.a and libcrypto.a
# it links.
#
#   make GTARGET=x86_64 ref units ff check
#
# Configured as upstream's linux target of each (ttp.conf: less -pthread on
# the compiles), static (no-shared; no-module: the legacy provider in
# libcrypto; no-dso: no dlopen in a static program), no-asm: the C of every
# algorithm, not the perlasm (s2ff's); without the AF_ALG engine (the
# kernel's crypto) and the docs. The same for gcc's program and ttpc's.
PKG := openssl
PKG_VERSION := 3.5.8
PKG_SRC = $(OPENSSL_SRC)
PKG_LICENSE := Apache-2.0
PKG_COPYING := LICENSE.txt
PKG_CONFIGURE_STYLE := openssl
OSSL_TARGET_x86_64 := linux-x86_64
OSSL_TARGET_riscv64 := linux64-riscv64
OSSL_TARGET_aarch64 := linux-aarch64
OSSL_TARGET_arm := linux-armv4
PKG_CONFIGURE = --config=$(CURDIR)/ttp.conf ttp-$(OSSL_TARGET_$(GTARGET)) \
    no-shared no-module no-dso no-asm no-afalgeng no-docs
PKG_PROGRAMS := apps/openssl
PKG_CSHEAP := 24
PKG_TTPCSECS := 14400
# the test suite: make test of the recipes that run the openssl program
# (test/recipes' with an app(): 98 of 347; the others run test programs of
# their own, each gcc's in both runs), four at once
OSSL_TESTS := test_fipsmodule_cnf test_fipsinstall prep_fipsmodule_cnf test_encoder_decoder \
    test_gendsa test_asn1_parse test_gendh test_errstr test_rsaoaep test_genrsa test_dhparam \
    test_legacy_okay test_provider test_dsaparam test_pkcs7 test_spkac test_genpkey test_gensm2 \
    test_evp test_rsax931 test_x509 test_rehash test_pem_reading test_ml_kem_codecs test_kdf \
    test_ecparam test_rand test_app_s_client test_eai_data test_mp_rsa test_cli_fips test_mac \
    test_ml_dsa_codecs test_cli_list test_genec test_npn test_passwd test_pkcs8 test_sslrecords \
    test_rsa test_rusext test_pkeyutl test_app test_sslcertstatus test_enc test_ec test_tls13alerts \
    test_out_option test_bio_readbuffer test_dgst test_rand_config test_ocsp test_verify_store \
    test_certtypeext test_sslmessages test_sslsessiontick test_store_cases test_tls13downgrade \
    test_tls13hrr test_renegotiation test_sslskewith0p test_gendhparam test_cmp_http \
    test_sslsignature test_tls13psk test_pkey test_comp test_tls13cookie test_dhparam_check \
    test_http test_tls13messages test_speed test_enc_more test_crl test_verify test_cms \
    test_policy_tree test_tsa test_req test_sslversions test_ssl_old test_x509_store test_cmp_cli \
    test_sslcbcpadding test_key_share test_sslvertol test_sslextension test_sslsigalgs \
    test_tls13certcomp test_tls13kexmodes test_ca test_tlsextms test_pkcs12 test_pkey_check \
    test_store test_nocache test_rsapss test_windows_registry
PKG_CHECKTARGET := test
PKG_CHECKFLAGS = TESTS='$(OSSL_TESTS)' HARNESS_JOBS=$(JOBS)
PKG_CHECKSECS := 14400
PKG_CHECKFILES := -name '*.no-such-file'
PKG_RESULTS := $(CURDIR)/results.sh
# beside it: openssl dgst on NIST's SHA vectors, gcc's program and ttpc's
PKG_ROUNDTRIP := $(CURDIR)/dgst.sh
include ../port.mk

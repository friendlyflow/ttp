# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# GMP 6.3.0 in ff (wave C2: nettle and GnuTLS build on it): upstream's
# tarball, a flake input pinned by its hash (GMP_SRC in `nix develop`),
# built by ../port.mk, static, with its C alone (--disable-assembly, and
# NO_ASM for longlong.h's inline asm), the same for gcc's build and ttpc's.
#
#   make GTARGET=x86_64 ref units ff check
#
# Its test suite is make check's (tests/ and its folders, automake's): all
# its 178 test programs, each a tree and a program of ttpc's, named by its
# path less tests/ (PKG_NAMEDROP: mpz-t-cmp, mpq-t-cmp; t-bswap), each with
# the parts of libgmp.a it links. They are built after the library by make
# check with no TESTS.
PKG := gmp
PKG_VERSION := 6.3.0
PKG_SRC = $(GMP_SRC)
PKG_LICENSE := LGPL-3.0-or-later OR GPL-2.0-or-later
PKG_COPYING := COPYING.LESSERv3
# (NM: the target's, whose symbols configure reads to define its words; it
# found another target's nm first in nix develop's PATH)
# (CXXCPP: the C one on C, for configure's check of a C++ preprocessor,
# which it makes though no C++ is built: a cross gcc of no C++ failed it)
PKG_CONFIGURE = --disable-assembly --disable-shared --enable-static NM=$(XPRE)nm CXXCPP="$(GCC) -E -x c"
# (-std=gnu17: GMP 6.3.0's configure tests and C predate C23, gcc 16's
# default, where void g () {} takes no arguments: "long long reliability
# test 1" failed and configure found no working compiler)
# (-g: each .i then names the folder it was made in, which csema reads its
# sources from: GMP compiles in each folder, mpn/add.c a link there)
PKG_DEFINES := -DNO_ASM -std=gnu17 -g
# (its configure's compiler tests link with CFLAGS alone: the sysroot's
# startup files and libc.a added by ffcc to each link)
PKG_FFCC_LINKFLAGS = $(PKG_LDFLAGS)
GMP_TESTS := tests/t-bswap tests/t-constants tests/t-count_zeros tests/t-hightomask tests/t-modlinv \
    tests/t-popc tests/t-parity tests/t-sub tests/mpz/reuse tests/mpz/t-addsub tests/mpz/t-cmp tests/mpz/t-mul \
    tests/mpz/t-mul_i tests/mpz/t-tdiv tests/mpz/t-tdiv_ui tests/mpz/t-fdiv tests/mpz/t-fdiv_ui \
    tests/mpz/t-cdiv_ui tests/mpz/t-gcd tests/mpz/t-gcd_ui tests/mpz/t-lcm tests/mpz/t-invert tests/mpz/dive \
    tests/mpz/dive_ui tests/mpz/t-sqrtrem tests/mpz/convert tests/mpz/io tests/mpz/t-inp_str tests/mpz/logic \
    tests/mpz/t-bit tests/mpz/t-powm tests/mpz/t-powm_ui tests/mpz/t-pow tests/mpz/t-div_2exp tests/mpz/t-root \
    tests/mpz/t-perfsqr tests/mpz/t-perfpow tests/mpz/t-jac tests/mpz/t-bin tests/mpz/t-get_d \
    tests/mpz/t-get_d_2exp tests/mpz/t-get_si tests/mpz/t-set_d tests/mpz/t-set_si tests/mpz/t-lucm \
    tests/mpz/t-fac_ui tests/mpz/t-mfac_uiui tests/mpz/t-primorial_ui tests/mpz/t-fib_ui tests/mpz/t-lucnum_ui \
    tests/mpz/t-scan tests/mpz/t-fits tests/mpz/t-divis tests/mpz/t-divis_2exp tests/mpz/t-cong \
    tests/mpz/t-cong_2exp tests/mpz/t-sizeinbase tests/mpz/t-set_str tests/mpz/t-aorsmul tests/mpz/t-cmp_d \
    tests/mpz/t-cmp_si tests/mpz/t-hamdist tests/mpz/t-oddeven tests/mpz/t-popcount tests/mpz/t-set_f \
    tests/mpz/t-io_raw tests/mpz/t-import tests/mpz/t-export tests/mpz/t-pprime_p tests/mpz/t-nextprime \
    tests/mpz/t-remove tests/mpz/t-limbs tests/mpn/t-asmtype tests/mpn/t-aors_1 tests/mpn/t-divrem_1 \
    tests/mpn/t-mod_1 tests/mpn/t-fat tests/mpn/t-get_d tests/mpn/t-instrument tests/mpn/t-iord_u \
    tests/mpn/t-mp_bases tests/mpn/t-perfsqr tests/mpn/t-scan tests/mpn/logic tests/mpn/t-toom22 \
    tests/mpn/t-toom32 tests/mpn/t-toom33 tests/mpn/t-toom42 tests/mpn/t-toom43 tests/mpn/t-toom44 \
    tests/mpn/t-toom52 tests/mpn/t-toom53 tests/mpn/t-toom54 tests/mpn/t-toom62 tests/mpn/t-toom63 \
    tests/mpn/t-toom6h tests/mpn/t-toom8h tests/mpn/t-toom2-sqr tests/mpn/t-toom3-sqr tests/mpn/t-toom4-sqr \
    tests/mpn/t-toom6-sqr tests/mpn/t-toom8-sqr tests/mpn/t-div tests/mpn/t-mul tests/mpn/t-mullo \
    tests/mpn/t-sqrlo tests/mpn/t-mulmod_bnm1 tests/mpn/t-sqrmod_bnm1 tests/mpn/t-mulmid \
    tests/mpn/t-mulmod_bknp1 tests/mpn/t-sqrmod_bknp1 tests/mpn/t-addaddmul tests/mpn/t-hgcd \
    tests/mpn/t-hgcd_appr tests/mpn/t-matrix22 tests/mpn/t-invert tests/mpn/t-bdiv tests/mpn/t-fib2m \
    tests/mpn/t-broot tests/mpn/t-brootinv tests/mpn/t-minvert tests/mpn/t-sizeinbase tests/mpn/t-gcd_11 \
    tests/mpn/t-gcd_22 tests/mpn/t-gcdext_1 tests/mpq/t-aors tests/mpq/t-cmp tests/mpq/t-cmp_ui \
    tests/mpq/t-cmp_si tests/mpq/t-equal tests/mpq/t-get_d tests/mpq/t-get_str tests/mpq/t-inp_str \
    tests/mpq/t-inv tests/mpq/t-md_2exp tests/mpq/t-set_f tests/mpq/t-set_str tests/mpq/io tests/mpq/reuse \
    tests/mpq/t-cmp_z tests/mpf/t-dm2exp tests/mpf/t-conv tests/mpf/t-add tests/mpf/t-sub tests/mpf/t-sqrt \
    tests/mpf/t-sqrt_ui tests/mpf/t-muldiv tests/mpf/reuse tests/mpf/t-cmp_d tests/mpf/t-cmp_si \
    tests/mpf/t-div tests/mpf/t-fits tests/mpf/t-get_d tests/mpf/t-get_d_2exp tests/mpf/t-get_si \
    tests/mpf/t-get_ui tests/mpf/t-gsprec tests/mpf/t-inp_str tests/mpf/t-int_p tests/mpf/t-mul_ui \
    tests/mpf/t-set tests/mpf/t-set_q tests/mpf/t-set_si tests/mpf/t-set_ui tests/mpf/t-trunc \
    tests/mpf/t-ui_div tests/mpf/t-eq tests/mpf/t-pow_ui tests/rand/t-iset tests/rand/t-lc2exp tests/rand/t-mt \
    tests/rand/t-rand tests/rand/t-urbui tests/rand/t-urmui tests/rand/t-urndmm tests/misc/t-printf \
    tests/misc/t-scanf tests/misc/t-locale
PKG_PROGRAMS := $(GMP_TESTS)
PKG_NAMEDROP := tests/
PKG_REFMORE = check TESTS=
PKG_CHECKTARGET := check
PKG_CHECKSECS := 7200
include ../port.mk

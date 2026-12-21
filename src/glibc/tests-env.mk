# tests-env.mk (for tests-ref: read beside a glibc subdir's Makefile, by
# its own make, run-built-tests=yes). ttp-print-env: glibc's environment
# of each test of the area, its <test>-ENV or <test>-ENV-only, as make
# check gives it, as a make line of the tests build's: TENVG_<test> :=
# VAR=value ... (ttp-print-tests: below)
#
#   make -s -C GLIBC_SRC/AREA ..=../ subdir=AREA objdir=TOBJ run-built-tests=yes \
#       -f Makefile -f tests-env.mk TTP_LOCDIR=... TTP_TZDATA=... ttp-print-env
#
# It prints, and makes nothing. Paths of glibc's make check that the tests
# build has elsewhere are mapped onto its: objdir/localedata/ (the locales
# make check generates) onto TTP_LOCDIR/localedata/, objdir/timezone/testdata
# onto TTP_TZDATA. MALLOC_TRACE and LD_PRELOAD are left out: both builds'
# programs are static, with no libc_malloc_debug.so to preload, and mtrace's
# check of the trace is a script of make check's (tests-special), not a test.
# A $ in a value is written $$, for make.

ttp-env-tests = $(sort $(tests) $(tests-internal) $(tests-static) $(tests-container) $(test-srcs) $(xtests))
ttp-env-of = $(filter-out MALLOC_TRACE=% LD_PRELOAD=%,$(strip $($(1)-ENV) $($(1)-ENV-only)))
ttp-env-map = $(subst $$,$$$$,$(subst $(common-objpfx)timezone/testdata,$(TTP_TZDATA),$(subst $(common-objpfx)localedata/,$(TTP_LOCDIR)/localedata/,$(1))))

ttp-print-env:
	@$(foreach t,$(ttp-env-tests),$(if $(call ttp-env-of,$(t)),printf '%s\n' 'TENVG_$(t) := $(call ttp-env-map,$(call ttp-env-of,$(t)))';))

# ttp-print-tests: the names of the area's test programs, modules and test
# objects, one a line, which the tests build removes from its objdir before
# the area's make check: a make that finds one up to date logs no command
# of it, and the log is where tests-ref learns how each test is made
ttp-print-tests:
	@printf '%s\n' $(sort $(ttp-env-tests) $(modules-names) $(test-extras) $(basename $(extra-test-objs)))

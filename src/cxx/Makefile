# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# src/cxx: C++ in ff (lane A-cxx, the user's route (a) of 2026-12-03: a C++
# front end of our own in csema). g++ 16.2 is the outside reference only:
# each test program (tests/mN/NAME.cc) is built by g++ -std=gnu++17,
# statically, against the target's glibc as a program sees it (a ports
# sysroot: GLIBC_FROM, only read) and run under qemu; what it prints and
# its exit status are tests/mN/NAME.expect (the first line exit N), or
# NAME.<target>.expect where the target's differs. Each step for GTARGET
# (riscv64 x86_64 aarch64 arm):
#
#   make ref-check     every test's g++ program, its output and exit status
#                      against its expect
#   make expect T=mN/NAME   writes the test's expect from its g++ program
#                      (when it is new: read it before committing)
#   make all-ref-check ref-check on the four targets
#
# gnu++17, not g++ 16's default gnu++20: gdb asks for C++17 only, and the
# libstdc++ headers of gnu++17 have no concepts, requires or <=>.
# The cross g++ is the one of glibc's gcc (GLIBC_CC*: the same gcc 16.2
# derivations, which src/glibc's gcroots keep), so run it in `nix develop`
# (arm's ld is only there); outside it, ~/.cache/ttp/gcroots' links.
# Heavy steps (g++, qemu) run through ../compiler/gen/slot.sh with -v and -t.

GTARGET ?= riscv64
TARGETS := riscv64 x86_64 aarch64 arm
TOP := $(abspath ../..)
WT := $(notdir $(TOP))
BUILD ?= $(HOME)/.cache/ttp/build/$(WT)/cxx
B := $(BUILD)/$(GTARGET)
GLIBC_FROM ?= $(HOME)/.cache/ttp/build/progs/glibc
GBF := $(GLIBC_FROM)$(if $(filter-out riscv64,$(GTARGET)),/$(GTARGET))
SYSROOT := $(GBF)/sysroot
SYSLIB = $(patsubst %/,%,$(dir $(firstword $(wildcard $(SYSROOT)/usr/lib*/libc.a $(SYSROOT)/usr/lib*/*/libc.a))))

ROOTS := $(HOME)/.cache/ttp/gcroots
SFX := $(if $(filter-out riscv64,$(GTARGET)),_$(GTARGET))
GCC = $(or $(GLIBC_CC$(SFX)),$(realpath $(ROOTS)/GLIBC_CC$(SFX))/bin/$(TRIPLE)-gcc)
KHEADERS = $(or $(GLIBC_HEADERS$(SFX)),$(realpath $(ROOTS)/GLIBC_HEADERS$(SFX))/include)
TRIPLE_arm := armv7l-unknown-linux-gnueabihf
TRIPLE := $(or $(TRIPLE_$(GTARGET)),$(GTARGET)-unknown-linux-gnu)
GXX = $(dir $(GCC))$(TRIPLE)-g++
# g++'s own include directories (libstdc++'s, gcc's), then the sysroot's and the kernel's
GXXDIRS = $(shell $(GXX) -std=gnu++17 -x c++ -v -E /dev/null -o /dev/null 2>&1 | sed -n '/<\.\.\.> search starts/,/End of search/{/^ /p}' | grep -v sys-include)
CXXINC = -nostdinc $(GXXDIRS:%=-isystem %) -isystem $(SYSROOT)/usr/include -isystem $(KHEADERS)
CXXFLAGS := -std=gnu++17 -O2

SLOT := sh $(TOP)/src/compiler/gen/slot.sh
CAPKB_arm := 8000000
CAPKB := $(or $(CAPKB_$(GTARGET)),4000000)
RUN := $(SLOT) -v $(CAPKB)

TESTS := $(patsubst tests/%.cc,%,$(sort $(wildcard tests/*/*.cc)))
expect = $(firstword $(wildcard tests/$(1).$(GTARGET).expect) tests/$(1).expect)

all: ref-check
.NOTINTERMEDIATE: $(B)/%.ref $(B)/%.ref.out
.PHONY: all ref-check all-ref-check expect

$(B)/%.ref: tests/%.cc
	@test -d "$(SYSROOT)/usr/include" || { echo "cxx: no sysroot $(SYSROOT): set GLIBC_FROM to a ports glibc build"; exit 1; }
	@mkdir -p $(dir $@)
	$(RUN) -t 300 $(GXX) $(CXXFLAGS) $(CXXINC) -static -B$(SYSLIB)/ -L$(SYSLIB) $< -o $@

# a test's g++ program run: its output and exit status (the last line, exit N)
$(B)/%.ref.out: $(B)/%.ref
	@s=0; $(RUN) -t 60 qemu-$(GTARGET) $< > $@.tmp || s=$$?; echo "exit $$s" >> $@.tmp; mv $@.tmp $@

# expect's order: exit N first, then the output
ref-check: $(TESTS:%=$(B)/%.ref.out)
	@bad=0; for t in $(TESTS); do \
	    e=$$(ls tests/$$t.$(GTARGET).expect 2> /dev/null || echo tests/$$t.expect); \
	    { tail -n 1 $(B)/$$t.ref.out; sed '$$d' $(B)/$$t.ref.out; } > $(B)/$$t.ref.got; \
	    if ! test -e $$e; then echo "ref-check: $$t has no expect (make expect T=$$t)"; bad=1; \
	    elif cmp -s $(B)/$$t.ref.got $$e; then echo "ref-check: $$t ($(GTARGET)): g++ as $$e"; \
	    else echo "ref-check: $$t ($(GTARGET)): g++ is not $$e"; diff $(B)/$$t.ref.got $$e | head; bad=1; fi; \
	done; exit $$bad

expect: $(B)/$(T).ref.out
	@test -n "$(T)" || { echo "expect: T=mN/NAME"; exit 1; }
	{ tail -n 1 $<; sed '$$d' $<; } > tests/$(T).expect; cat tests/$(T).expect

all-ref-check:
	@for t in $(TARGETS); do $(MAKE) --no-print-directory GTARGET=$$t ref-check || exit 1; done

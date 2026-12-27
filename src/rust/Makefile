# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# src/rust: Rust in ff (lane A-rust, the user's choices of 2026-12-22: THIR
# from a pinned rustc, lowered to the C layer). ffrx (ffrx/) is a rustc
# driver of rustc 1.99.1, the flake's RUST_FFRX (nix develop): it keeps each
# body's THIR and writes the program's instances as an ff tree. rustc itself
# is the outside reference: each test (tests/mN/NAME.rs, #![no_core] in M0,
# with tests/mini/core.rs for the language items) is built by rustc into an
# object, linked statically against the target's glibc as a program sees it
# (a ports sysroot: GLIBC_FROM, or GLIBC_BUILD's obj, only read), and run
# under qemu; what it prints and its exit status are tests/mN/NAME.expect
# (the first line exit
# N), or NAME.<target>.expect where the target's differs. For GTARGET
# (riscv64 x86_64 aarch64 arm):
#
#   make ffrx          builds ffrx (in a slot: rustc_private links LLVM)
#   make ref-check     every test's rustc program against its expect
#   make expect T=mN/NAME   writes the test's expect from its rustc program
#   make ff-check      every test through ff: ffrx's tree, ttpc (glibc in ff,
#                      GLIBC_FROM's or GLIBC_BUILD's), qemu: as its expect
#   make tree-check    ffrx's tree of each test that has tests/mN/NAME.tree
#                      (riscv64): the forms the user chose, as ffrx writes them
#   make all-ref-check, all-ff-check   on the four targets
#
# The top Makefile's rust-m0 is ref-check, tree-check and ff-check of M0.
# Heavy steps (rustc, ffrx, ttpc, qemu) run through ../compiler/gen/slot.sh
# with -v and -t.

GTARGET ?= riscv64
TARGETS := riscv64 x86_64 aarch64 arm
TOP := $(abspath ../..)
WT := $(notdir $(TOP))
BUILD ?= $(HOME)/.cache/ttp/build/$(WT)/rust
B := $(BUILD)/$(GTARGET)
GLIBC_FROM ?= $(HOME)/.cache/ttp/build/progs/glibc
GBF := $(GLIBC_FROM)$(if $(filter-out riscv64,$(GTARGET)),/$(GTARGET))
SYSROOT := $(GBF)/sysroot
# GLIBC_BUILD=<a glibc BUILD of src/glibc> (ports-check's GBUILD, only
# read): glibc in ff from its ff/ (its reachall-check makes ff/glibc) and the
# C library rustc's programs link from its obj/ (csu/crt1.o, libc.a), in
# place of GLIBC_FROM's
GLIBC_BUILD ?=
GBB := $(GLIBC_BUILD)$(if $(filter-out riscv64,$(GTARGET)),/$(GTARGET))
GFF = $(if $(GLIBC_BUILD),$(GBB),$(GBF))/ff
SYSLIB = $(patsubst %/,%,$(dir $(firstword $(wildcard $(SYSROOT)/usr/lib*/libc.a $(SYSROOT)/usr/lib*/*/libc.a))))
LINKDIRS = $(if $(GLIBC_BUILD),-B$(GBB)/obj/csu/ -L$(GBB)/obj,-B$(SYSLIB)/ -L$(SYSLIB))

ROOTS := $(HOME)/.cache/ttp/gcroots
SFX := $(if $(filter-out riscv64,$(GTARGET)),_$(GTARGET))
TRIPLE_arm := armv7l-unknown-linux-gnueabihf
TRIPLE := $(or $(TRIPLE_$(GTARGET)),$(GTARGET)-unknown-linux-gnu)
GCC = $(or $(GLIBC_CC$(SFX)),$(realpath $(ROOTS)/GLIBC_CC$(SFX))/bin/$(TRIPLE)-gcc)
# rustc's names of the targets
RTRIPLE_riscv64 := riscv64gc-unknown-linux-gnu
RTRIPLE_arm := armv7-unknown-linux-gnueabihf
RTRIPLE := $(or $(RTRIPLE_$(GTARGET)),$(GTARGET)-unknown-linux-gnu)
RUSTC = $(RUST_FFRX)/bin/rustc
# panic=abort, no overflow checks: rg's release profile (q6); the checks
# ffrx writes are bounds and division
RFLAGS := --edition 2024 --crate-type bin -Cpanic=abort -Coverflow-checks=off
REFFLAGS := $(RFLAGS) -Copt-level=2 -Crelocation-model=static

SLOT := sh $(TOP)/src/compiler/gen/slot.sh
CAPKB_arm := 8000000
CAPKB := $(or $(CAPKB_$(GTARGET)),4000000)
RUN := $(SLOT) -v $(CAPKB)

FFRX ?= $(BUILD)/ffrx/ffrx
# ttpc: boot's stage2 (riscv64's, under qemu on another machine), or
# TTPC=<a ttpc> TTPC_HOST=<the machine it runs on>: ports-check's step takes
# bootstrap's x86_64/cross, which runs natively (the same bytes: m0/closure
# in 26 s, against 310 s for stage2 under qemu)
TTPC ?= $(TOP)/build/compiler/boot/stage2
TTPC_HOST ?= riscv64
TTPCJ ?= 4
TTPC_RUN = $(if $(filter $(TTPC_HOST),$(shell uname -m)),,qemu-$(TTPC_HOST)) $(TTPC) -j$(TTPCJ) --target $(GTARGET)
SHARED := $(TOP)/src/compiler/shared.ff $(if $(filter x86_64,$(GTARGET)),$(TOP)/src/compiler/x86_64gnu.ff)

# libraries (tests/lib/NAME.rs, a test takes one as `extern crate NAME;`):
# each compiled by ffrx as rustc compiles it, into an rlib that rustc's
# programs link, and its THIR store beside it, read by ffrx's programs
# core from the pinned toolchain's source (the rustc-1.99.1-src tarball of
# the flake's rustc, unpacked, only read) and an empty compiler_builtins
# (tests/corelib) come first, for the #![no_std] tests
RUST_LIBSRC ?= $(HOME)/.cache/ttp/build/rust/rustsrc/rustc-1.99.1-src/library
LIBS := $(patsubst tests/lib/%.rs,%,$(sort $(wildcard tests/lib/*.rs)))
LIBDIR = $(B)/lib
CORELIBS = $(LIBDIR)/libcore.rlib $(LIBDIR)/libcompiler_builtins.rlib
# and alloc, from the same source, after them
ALLOCLIBS = $(LIBDIR)/liballoc.rlib $(CORELIBS)
# M1c's tests (tests/m1c) take core, M2's (tests/m2) alloc and core; the
# others the libs of tests/lib
RLIBS = $(if $(filter m1c,$(M)),$(CORELIBS),$(if $(filter m2,$(M)),$(ALLOCLIBS),$(LIBS:%=$(LIBDIR)/lib%.rlib)))
# and only those: the flake's rustc has x86_64's own core in its sysroot,
# a second candidate beside LIBDIR's (E0464): an empty sysroot for them
NOSYSROOT := $(BUILD)/nosysroot
SYSFLAGS = $(if $(filter m1c m2,$(M)),--sysroot $(NOSYSROOT))
# rustc's programs with alloc: the allocator shim rustc writes only when it
# links (it does not here: gcc does), as C, its names from liballoc's
SHIM = $(if $(filter m2,$(M)),$(B)/shim/allocshim.o)
LIBFLAGS := --edition 2024 --crate-type rlib -Cpanic=abort -Coverflow-checks=off -Copt-level=2 -Crelocation-model=static

TESTS := $(filter-out mini/% lib/%,$(patsubst tests/%.rs,%,$(sort $(wildcard tests/*/*.rs))))
M := m0
MTESTS = $(filter $(M)/%,$(TESTS))
# tests that wait for a fix in ports, out of ff-check until then (their
# rustc programs stay in ref-check): m2/arrays and m2/nums divide u128s;
# since F-35 ttpc looks __udivti3, __divti3, __umodti3 and __modti3 up in
# glibc's index, but glibc in ff's libgcc.ff has none of them yet ("ttpc:
# no definition of the runtime function __udivti3"); take these two back
# in when it has
FF_WAITING := m2/arrays m2/nums
FFTESTS = $(filter-out $(FF_WAITING),$(MTESTS))

all: ref-check
.NOTINTERMEDIATE: $(B)/%.ref $(B)/%.ref.o $(B)/%.ref.out $(B)/%.ff $(B)/%.prog $(B)/%.prog.out
.PHONY: all ffrx ref-check all-ref-check expect ff-check all-ff-check tree-check

ffrx: $(FFRX)
$(FFRX): ffrx/main.rs ffrx/lower.rs ffrx/consts.rs ffrx/types.rs ffrx/tree.rs ffrx/store.rs ffrx/build.sh
	@test -n "$(RUST_FFRX)" || { echo "ffrx: RUST_FFRX is not set: run it in nix develop"; exit 1; }
	@mkdir -p $(dir $@)
	$(SLOT) -v 6000000 -t 900 sh ffrx/build.sh $@

$(LIBDIR)/libcore.rlib: $(FFRX)
	@test -n "$(RUST_FFRX)" || { echo "libs: RUST_FFRX is not set: run it in nix develop"; exit 1; }
	@mkdir -p $(dir $@)
	RUSTC_BOOTSTRAP=1 FFRX_STORE_DIR=$(LIBDIR) $(SLOT) -v 8000000 -t 1800 $(FFRX) --target $(RTRIPLE) $(LIBFLAGS) \
	    --crate-name core $(RUST_LIBSRC)/core/src/lib.rs -o $@ 2> $@.err || { tail -5 $@.err; exit 1; }
$(LIBDIR)/liballoc.rlib: $(CORELIBS) $(FFRX)
	@test -n "$(RUST_FFRX)" || { echo "libs: RUST_FFRX is not set: run it in nix develop"; exit 1; }
	@mkdir -p $(dir $@) $(NOSYSROOT)
	RUSTC_BOOTSTRAP=1 FFRX_STORE_DIR=$(LIBDIR) $(SLOT) -v 8000000 -t 1800 $(FFRX) --target $(RTRIPLE) $(LIBFLAGS) \
	    --sysroot $(NOSYSROOT) --crate-name alloc -L $(LIBDIR) $(RUST_LIBSRC)/alloc/src/lib.rs -o $@ 2> $@.err || { tail -5 $@.err; exit 1; }
$(LIBDIR)/libcompiler_builtins.rlib: tests/corelib/compiler_builtins.rs $(FFRX)
	@mkdir -p $(dir $@)
	RUSTC_BOOTSTRAP=1 FFRX_STORE_DIR=$(LIBDIR) $(RUN) -t 300 $(FFRX) --target $(RTRIPLE) $(LIBFLAGS) \
	    --crate-name compiler_builtins $< -o $@ 2> $@.err || { tail -5 $@.err; exit 1; }
$(LIBDIR)/lib%.rlib: tests/lib/%.rs tests/mini/core.rs $(FFRX)
	@test -n "$(RUST_FFRX)" || { echo "libs: RUST_FFRX is not set: run it in nix develop"; exit 1; }
	@mkdir -p $(dir $@)
	RUSTC_BOOTSTRAP=1 FFRX_STORE_DIR=$(LIBDIR) $(RUN) -t 900 $(FFRX) --target $(RTRIPLE) $(LIBFLAGS) \
	    --crate-name $* -L $(LIBDIR) $< -o $@ 2> $@.err || { tail -5 $@.err; exit 1; }

# rustc's program: an object, linked as a C program is (glibc's start calls
# main), with the libraries' rlibs
$(B)/%.ref.o: tests/%.rs tests/mini/core.rs $(RLIBS)
	@test -n "$(RUST_FFRX)" || { echo "ref-check: RUST_FFRX is not set: run it in nix develop"; exit 1; }
	@mkdir -p $(dir $@)
	@mkdir -p $(NOSYSROOT)
	RUSTC_BOOTSTRAP=1 $(RUN) -t 300 $(RUSTC) --target $(RTRIPLE) $(REFFLAGS) $(SYSFLAGS) -L $(LIBDIR) --emit=obj $< -o $@
$(B)/shim/allocshim.o: $(LIBDIR)/liballoc.rlib
	@mkdir -p $(dir $@)
	@p=$$($(GCC)-nm $< 2> /dev/null | sed -n 's/.* T \(_R.*\)25___rdl_alloc_error_handler$$/\1/p' | head -1); \
	test -n "$$p" || { echo "shim: no __rdl_alloc_error_handler in $<"; exit 1; }; \
	{ echo "/* rustc's allocator shim, from $(notdir $<)'s names (make) */"; \
	  echo "void $${p}35___rust_no_alloc_shim_is_unstable_v2(void) {}"; \
	  echo "void $${p}25___rdl_alloc_error_handler(unsigned long, unsigned long);"; \
	  echo "void $${p}26___rust_alloc_error_handler(unsigned long s, unsigned long a) { $${p}25___rdl_alloc_error_handler(s, a); }"; \
	} > $(@:.o=.c)
	$(RUN) -t 300 $(GCC) -O2 -c $(@:.o=.c) -o $@
$(B)/%.ref: $(B)/%.ref.o $(SHIM)
	$(RUN) -t 300 $(GCC) -static $(LINKDIRS) $< $(SHIM) $(RLIBS) -o $@
$(B)/%.ref.out: $(B)/%.ref
	@s=0; $(RUN) -t 60 qemu-$(GTARGET) $< > $@.tmp || s=$$?; echo "exit $$s" >> $@.tmp; mv $@.tmp $@
ref-check: $(MTESTS:%=$(B)/%.ref.out)
	@bad=0; for t in $(MTESTS); do \
	    e=$$(ls tests/$$t.$(GTARGET).expect 2> /dev/null || echo tests/$$t.expect); \
	    { tail -n 1 $(B)/$$t.ref.out; sed '$$d' $(B)/$$t.ref.out; } > $(B)/$$t.ref.got; \
	    if ! test -f $$e; then echo "ref-check: $$t: no $$e (make expect T=$$t)"; bad=1; \
	    elif cmp -s $(B)/$$t.ref.got $$e; then echo "ref-check: $$t ($(GTARGET)): rustc as $$e"; \
	    else echo "ref-check: $$t ($(GTARGET)): rustc is not $$e"; diff $(B)/$$t.ref.got $$e | head; bad=1; fi; \
	done; exit $$bad
expect: $(B)/$(T).ref.out
	@{ tail -n 1 $<; sed '$$d' $<; } > tests/$(T).expect; echo "expect: tests/$(T).expect"; cat tests/$(T).expect
all-ref-check:
	@for t in $(TARGETS); do $(MAKE) --no-print-directory GTARGET=$$t ref-check || exit 1; done

# the route: ffrx's tree (glibc in ff, GLIBC_FROM's, only read: its folder
# linked as glibc beside the tree), ttpc, qemu: as its expect
# a tree is remade when ffrx, the libraries' stores, shared.ff (whose
# declarations ffrx reads) or fftext.pl change; a program when its tree,
# ttpc, shared.ff (x86_64gnu.ff) or the glibc in ff it takes change (once
# the tests ran 0 s after a merge of ports' ttpc.ff and shared.ff: nothing
# was remade)
FFTEXT := $(TOP)/src/compiler/gen/fftext.pl
$(B)/%.ff: tests/%.rs tests/mini/core.rs $(FFRX) $(RLIBS) $(TOP)/src/compiler/shared.ff $(FFTEXT)
	@test -n "$(RUST_FFRX)" || { echo "ff-check: RUST_FFRX is not set: run it in nix develop"; exit 1; }
	@mkdir -p $(dir $@) $(NOSYSROOT)
	@test -e $(GFF)/glibc/index.ff || { echo "ff-check: no glibc in ff in $(GFF)"; exit 1; }
	ln -sfn $(GFF)/glibc $(dir $@)glibc
	RUSTC_BOOTSTRAP=1 FFRX_OUT=$@.txt FFRX_SHARED=$(B)/shared.ff.txt FFRX_INCLUDE=glibc FFRX_STORES=$(LIBDIR) \
	    $(RUN) -t 300 sh -c 'perl $(TOP)/src/compiler/gen/fftext.pl txt $(TOP)/src/compiler/shared.ff > $(B)/shared.ff.txt && \
	    exec $(FFRX) --target $(RTRIPLE) $(RFLAGS) $(SYSFLAGS) -Copt-level=0 -L $(LIBDIR) $< -o /dev/null' 2> $@.err || { tail -5 $@.err; exit 1; }
	perl $(TOP)/src/compiler/gen/fftext.pl ff $@.txt > $@
$(B)/%.prog: $(B)/%.ff $(SHARED) $(wildcard $(TTPC)) $(wildcard $(GFF)/glibc/index.ff)
	@test -x $(TTPC) || { echo "ff-check: no ttpc $(TTPC)"; exit 1; }
	$(RUN) -v 8000000 -t 1800 $(TTPC_RUN) $(SHARED) $< $@ > $@.lst
$(B)/%.prog.out: $(B)/%.prog
	@s=0; $(RUN) -t 60 qemu-$(GTARGET) $< > $@.tmp || s=$$?; echo "exit $$s" >> $@.tmp; mv $@.tmp $@
ff-check: $(FFTESTS:%=$(B)/%.prog.out)
	@for t in $(filter $(FF_WAITING),$(MTESTS)); do echo "ff-check: $$t ($(GTARGET)): not run, it waits for a fix in ports (FF_WAITING)"; done
	@bad=0; for t in $(FFTESTS); do \
	    e=$$(ls tests/$$t.$(GTARGET).expect 2> /dev/null || echo tests/$$t.expect); \
	    { tail -n 1 $(B)/$$t.prog.out; sed '$$d' $(B)/$$t.prog.out; } > $(B)/$$t.prog.got; \
	    if cmp -s $(B)/$$t.prog.got $$e; then echo "ff-check: $$t ($(GTARGET)): ttpc's program as rustc's, $$e"; \
	    else echo "ff-check: $$t ($(GTARGET)): ttpc's program is not $$e"; diff $(B)/$$t.prog.got $$e | head; bad=1; fi; \
	done; exit $$bad
all-ff-check:
	@for t in $(TARGETS); do $(MAKE) --no-print-directory GTARGET=$$t ff-check || exit 1; done

# ffrx's tree of a test (tests/mN/NAME.tree, riscv64's): the forms the user chose
TREES := $(patsubst tests/%.tree,%,$(sort $(wildcard tests/*/*.tree)))
tree-check:
	@$(MAKE) --no-print-directory GTARGET=riscv64 $(TREES:%=$(BUILD)/riscv64/%.ff)
	@bad=0; for t in $(TREES); do \
	    if cmp -s $(BUILD)/riscv64/$$t.ff.txt tests/$$t.tree; then echo "tree-check: $$t: ffrx's tree as tests/$$t.tree"; \
	    else echo "tree-check: $$t: ffrx's tree is not tests/$$t.tree"; diff $(BUILD)/riscv64/$$t.ff.txt tests/$$t.tree | head; bad=1; fi; \
	done; exit $$bad

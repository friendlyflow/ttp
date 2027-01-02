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
#   make break-check   ffrx's check of its own tree stops on a wrong node of
#                      each kind (FFRX_BREAK, which ff-check refuses)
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
# std (M3) and its crates, from the same source and its library/vendor, as
# cargo -Zbuild-std=std,panic_abort with no std features builds them
# (backtrace off: no addr2line, gimli, object, miniz_oxide); std first, the
# order gcc links the rustc programs' archives in
STDCRATES := std panic_abort unwind std_detect hashbrown rustc_demangle cfg_if libc rustc_std_workspace_alloc rustc_std_workspace_core
STDLIBS = $(STDCRATES:%=$(LIBDIR)/lib%.rlib) $(ALLOCLIBS)
# M3's own libraries (tests/lib3/NAME.rs, a test takes one as `extern
# crate NAME;`), on std: stored as std's crates are, linked before them
LIBS3 := $(patsubst tests/lib3/%.rs,%,$(sort $(wildcard tests/lib3/*.rs)))
M3LIBS = $(LIBS3:%=$(LIBDIR)/lib%.rlib) $(STDLIBS)
RLIBS = $(if $(filter m1c,$(M)),$(CORELIBS),$(if $(filter m2,$(M)),$(ALLOCLIBS),$(if $(filter m3,$(M)),$(M3LIBS),$(LIBS:%=$(LIBDIR)/lib%.rlib))))
# and only those: the flake's rustc has x86_64's own core in its sysroot,
# a second candidate beside LIBDIR's (E0464): an empty sysroot for them
NOSYSROOT := $(BUILD)/nosysroot
SYSFLAGS = $(if $(filter m1c m2 m3,$(M)),--sysroot $(NOSYSROOT))
# rustc's programs with alloc: the allocator shim rustc writes only when it
# links (it does not here: gcc does), as C, its names from liballoc's
SHIM = $(if $(filter m2,$(M)),$(B)/shim/allocshim.o,$(if $(filter m3,$(M)),$(B)/shim/stdshim.o))
LIBFLAGS := --edition 2024 --crate-type rlib -Cpanic=abort -Coverflow-checks=off -Copt-level=2 -Crelocation-model=static

TESTS := $(filter-out mini/% lib/% lib3/%,$(patsubst tests/%.rs,%,$(sort $(wildcard tests/*/*.rs))))
M := m0
MTESTS = $(filter $(M)/%,$(TESTS))
# tests that wait for a fix in ports, out of ff-check until then (their
# rustc programs stay in ref-check): none now. m2/arrays and m2/nums, which
# divide u128s, waited on the 64-bit targets for libgcc's TI runtime
# (__udivti3 ...) in glibc in ff: F-35b put it there
FF_WAITING :=
FFTESTS = $(filter-out $(FF_WAITING),$(MTESTS))

all: ref-check
.NOTINTERMEDIATE: $(B)/%.ref $(B)/%.ref.o $(B)/%.ref.out $(B)/%.ff $(B)/%.prog $(B)/%.prog.out
.PHONY: all ffrx ref-check all-ref-check expect ff-check all-ff-check tree-check

ffrx: $(FFRX)
$(FFRX): ffrx/main.rs ffrx/lower.rs ffrx/check.rs ffrx/consts.rs ffrx/types.rs ffrx/tree.rs ffrx/store.rs ffrx/pair.rs ffrx/build.sh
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
# a crate of std's: name, source (under RUST_LIBSRC), edition, cfgs, and
# its --extern NAME=CRATE (cargo's, from its -v); std's build script also
# sets STD_ENV_ARCH, the target's arch (GTARGET's name)
STDFLAGS = --crate-type rlib -Cpanic=abort -Coverflow-checks=off -Copt-level=2 -Crelocation-model=static \
    -Zforce-unstable-if-unmarked --sysroot $(NOSYSROOT) -L $(LIBDIR)
stdext = $(foreach e,$(1),--extern $(firstword $(subst =, ,$(e)))=$(LIBDIR)/lib$(lastword $(subst =, ,$(e))).rlib)
define stdcrate
$(LIBDIR)/lib$(1).rlib: $(FFRX) $(foreach e,$(5),$(LIBDIR)/lib$(lastword $(subst =, ,$(e))).rlib)
	@test -n "$(RUST_FFRX)" || { echo "libs: RUST_FFRX is not set: run it in nix develop"; exit 1; }
	@mkdir -p $$(dir $$@) $(NOSYSROOT)
	RUSTC_BOOTSTRAP=1 STD_ENV_ARCH=$(GTARGET) FFRX_STORE_DIR=$(LIBDIR) $(SLOT) -v 8000000 -t 1800 $(FFRX) --target $(RTRIPLE) --edition $(3) $(STDFLAGS) \
	    --crate-name $(1) $(4) $$(call stdext,$(5)) $(RUST_LIBSRC)/$(2) -o $$@ 2> $$@.err || { tail -5 $$@.err; exit 1; }
endef
V := vendor
$(eval $(call stdcrate,rustc_std_workspace_core,rustc-std-workspace-core/lib.rs,2024,,compiler_builtins=compiler_builtins core=core))
$(eval $(call stdcrate,rustc_std_workspace_alloc,rustc-std-workspace-alloc/lib.rs,2024,,alloc=alloc))
$(eval $(call stdcrate,libc,$(V)/libc-0.2.189/src/lib.rs,2021,--cfg 'feature="align"' --cfg 'feature="rustc-dep-of-std"' --cfg 'feature="rustc-std-workspace-core"' --cfg freebsd12,rustc_std_workspace_core=rustc_std_workspace_core))
$(eval $(call stdcrate,cfg_if,$(V)/cfg-if-1.0.4/src/lib.rs,2018,--cfg 'feature="core"' --cfg 'feature="rustc-dep-of-std"',core=rustc_std_workspace_core))
$(eval $(call stdcrate,rustc_demangle,$(V)/rustc-demangle-0.1.28/src/lib.rs,2015,--cfg 'feature="core"' --cfg 'feature="rustc-dep-of-std"',core=rustc_std_workspace_core))
$(eval $(call stdcrate,hashbrown,$(V)/hashbrown-0.17.1/src/lib.rs,2024,--cfg 'feature="alloc"' --cfg 'feature="core"' --cfg 'feature="nightly"' --cfg 'feature="rustc-dep-of-std"' --cfg 'feature="rustc-internal-api"',alloc=rustc_std_workspace_alloc core=rustc_std_workspace_core))
$(eval $(call stdcrate,std_detect,std_detect/src/lib.rs,2024,,libc=libc alloc=rustc_std_workspace_alloc core=rustc_std_workspace_core))
$(eval $(call stdcrate,unwind,unwind/src/lib.rs,2024,,libc=libc core=rustc_std_workspace_core))
$(eval $(call stdcrate,panic_abort,panic_abort/src/lib.rs,2024,,core=rustc_std_workspace_core))
$(eval $(call stdcrate,std,std/src/lib.rs,2024,--cfg backtrace_in_libstd,alloc=alloc cfg_if=cfg_if core=core hashbrown=hashbrown libc=libc panic_abort=panic_abort rustc_demangle=rustc_demangle std_detect=std_detect unwind=unwind))
$(LIBDIR)/libcompiler_builtins.rlib: tests/corelib/compiler_builtins.rs $(FFRX)
	@mkdir -p $(dir $@)
	RUSTC_BOOTSTRAP=1 FFRX_STORE_DIR=$(LIBDIR) $(RUN) -t 300 $(FFRX) --target $(RTRIPLE) $(LIBFLAGS) \
	    --crate-name compiler_builtins $< -o $@ 2> $@.err || { tail -5 $@.err; exit 1; }
$(LIBDIR)/lib%.rlib: tests/lib/%.rs tests/mini/core.rs $(FFRX)
	@test -n "$(RUST_FFRX)" || { echo "libs: RUST_FFRX is not set: run it in nix develop"; exit 1; }
	@mkdir -p $(dir $@)
	RUSTC_BOOTSTRAP=1 FFRX_STORE_DIR=$(LIBDIR) $(RUN) -t 900 $(FFRX) --target $(RTRIPLE) $(LIBFLAGS) \
	    --crate-name $* -L $(LIBDIR) $< -o $@ 2> $@.err || { tail -5 $@.err; exit 1; }
$(LIBDIR)/lib%.rlib: tests/lib3/%.rs $(STDLIBS) $(FFRX)
	@test -n "$(RUST_FFRX)" || { echo "libs: RUST_FFRX is not set: run it in nix develop"; exit 1; }
	@mkdir -p $(dir $@) $(NOSYSROOT)
	RUSTC_BOOTSTRAP=1 FFRX_STORE_DIR=$(LIBDIR) $(RUN) -t 900 $(FFRX) --target $(RTRIPLE) $(LIBFLAGS) \
	    --sysroot $(NOSYSROOT) --crate-name $* -L $(LIBDIR) $< -o $@ 2> $@.err || { tail -5 $@.err; exit 1; }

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
# and with std (M3), no #[global_allocator]: std's __rdl_ functions under
# alloc's names, from libstd.rlib's (std has its own error handler); and
# compiler_builtins' __rust_enable_lse, which aarch64's std calls at start
# (tests/corelib's compiler_builtins is empty: no LSE, the plain atomics)
$(B)/shim/stdshim.o: $(LIBDIR)/libstd.rlib
	@mkdir -p $(dir $@)
	@p=$$($(GCC)-nm $< 2> /dev/null | sed -n 's/.* T \(_R.*\)11___rdl_alloc$$/\1/p' | head -1); \
	test -n "$$p" || { echo "shim: no __rdl_alloc in $<"; exit 1; }; \
	{ echo "/* rustc's allocator shim, from $(notdir $<)'s names (make) */"; \
	  echo "typedef unsigned long u; void *$${p}11___rdl_alloc(u, u); void $${p}13___rdl_dealloc(void *, u, u);"; \
	  echo "void *$${p}13___rdl_realloc(void *, u, u, u); void *$${p}18___rdl_alloc_zeroed(u, u);"; \
	  echo "void $${p}35___rust_no_alloc_shim_is_unstable_v2(void) {}"; \
	  echo "void __rust_enable_lse(void) {}"; \
	  echo "void *$${p}12___rust_alloc(u s, u a) { return $${p}11___rdl_alloc(s, a); }"; \
	  echo "void $${p}14___rust_dealloc(void *p, u s, u a) { $${p}13___rdl_dealloc(p, s, a); }"; \
	  echo "void *$${p}14___rust_realloc(void *p, u o, u a, u n) { return $${p}13___rdl_realloc(p, o, a, n); }"; \
	  echo "void *$${p}19___rust_alloc_zeroed(u s, u a) { return $${p}18___rdl_alloc_zeroed(s, a); }"; \
	} > $(@:.o=.c)
	$(RUN) -t 300 $(GCC) -O2 -c $(@:.o=.c) -o $@
$(B)/%.ref: $(B)/%.ref.o $(SHIM)
	$(RUN) -t 300 $(GCC) -static $(LINKDIRS) $< $(SHIM) $(RLIBS) -o $@
# (TMPDIR the test's build folder: m3/fs's files go there, not to /tmp)
$(B)/%.ref.out: $(B)/%.ref
	@s=0; ulimit -c 0; TMPDIR=$(abspath $(dir $@)) $(RUN) -t 60 qemu-$(GTARGET) $< > $@.tmp || s=$$?; echo "exit $$s" >> $@.tmp; mv $@.tmp $@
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

# (ulimit -c 0: m3/panic's abort, no qemu core in the folder; TMPDIR as
# for rustc's)
# the route: ffrx's tree (glibc in ff, GLIBC_FROM's, only read: its folder
# linked as glibc beside the tree), ttpc, qemu: as its expect
# a tree is remade when ffrx, the libraries' stores, shared.ff and x86_64's
# x86_64gnu.ff (whose names no local takes), glibc's index (ffrx calls
# pause' as glibc's translation names it, not the instruction pause: ttpc:
# cannot execute: byte) or fftext.pl change; a program when its tree,
# ttpc, shared.ff (x86_64gnu.ff) or the glibc in ff it takes change (once
# the tests ran 0 s after a merge of ports' ttpc.ff and shared.ff: nothing
# was remade)
FFTEXT := $(TOP)/src/compiler/gen/fftext.pl
# the shared page's text and glibc's index, which ffrx reads: each made
# once, whole (a .tmp, then mv), before the trees (make -j3: each tree's
# rule wrote them, and another tree's ffrx read them half written)
$(B)/shared.ff.txt: $(SHARED) $(FFTEXT)
	@mkdir -p $(dir $@)
	for f in $(SHARED); do perl $(FFTEXT) txt $$f || exit 1; done > $@.tmp && mv $@.tmp $@
$(B)/glibc-index.ff.txt: $(wildcard $(GFF)/glibc/index.ff) $(FFTEXT)
	@mkdir -p $(dir $@)
	@test -e $(GFF)/glibc/index.ff || { echo "ff-check: no glibc in ff in $(GFF)"; exit 1; }
	perl $(FFTEXT) txt $(GFF)/glibc/index.ff > $@.tmp && mv $@.tmp $@
# the glibc in ff beside each folder of trees (ttpc takes glibc/ from the
# tree's folder): a link made once, before the trees, order-only (its time
# is not the glibc's; ln -sfn again beside make -j3's ttpc of another tree
# removed it first)
GLINKS := $(addsuffix glibc,$(sort $(dir $(TESTS:%=$(B)/%))))
$(GLINKS):
	@mkdir -p $(dir $@)
	ln -sfn $(GFF)/glibc $@
$(B)/%.ff: tests/%.rs tests/mini/core.rs $(FFRX) $(RLIBS) $(B)/shared.ff.txt $(B)/glibc-index.ff.txt $(FFTEXT) | $(GLINKS)
	@test -n "$(RUST_FFRX)" || { echo "ff-check: RUST_FFRX is not set: run it in nix develop"; exit 1; }
	@test -z "$(FFRX_STUBS)" || { echo "ff-check: FFRX_STUBS is set: stubs are a development tool, never a check's"; exit 1; }
	@test -z "$(FFRX_BREAK)" || { echo "ff-check: FFRX_BREAK is set: it breaks the tree on purpose, for break-check only"; exit 1; }
	@mkdir -p $(dir $@) $(NOSYSROOT)
	@test -e $(GFF)/glibc/index.ff || { echo "ff-check: no glibc in ff in $(GFF)"; exit 1; }
	RUSTC_BOOTSTRAP=1 FFRX_OUT=$@.txt FFRX_SHARED=$(B)/shared.ff.txt FFRX_INCLUDE=glibc FFRX_STORES=$(LIBDIR) \
	    FFRX_INDEX=$(B)/glibc-index.ff.txt \
	    $(RUN) -t 300 $(FFRX) --target $(RTRIPLE) $(RFLAGS) $(SYSFLAGS) -Copt-level=0 -L $(LIBDIR) $< -o /dev/null 2> $@.err || { tail -5 $@.err; exit 1; }
	perl $(TOP)/src/compiler/gen/fftext.pl ff $@.txt > $@
$(B)/%.prog: $(B)/%.ff $(SHARED) $(wildcard $(TTPC)) $(wildcard $(GFF)/glibc/index.ff)
	@test -x $(TTPC) || { echo "ff-check: no ttpc $(TTPC)"; exit 1; }
	$(RUN) -v 8000000 -t 1800 $(TTPC_RUN) $(SHARED) $< $@ > $@.lst
$(B)/%.prog.out: $(B)/%.prog
	@s=0; ulimit -c 0; TMPDIR=$(abspath $(dir $@)) $(RUN) -t 60 qemu-$(GTARGET) $< > $@.tmp || s=$$?; echo "exit $$s" >> $@.tmp; mv $@.tmp $@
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

# ffrx's check of its own tree (ffrx/check.rs) against one wrong node of each
# kind, which FFRX_BREAK writes into m0/hello's main: ffrx must stop with
# the function's name ("main: ffrx's tree check: ...") and write no tree
BREAKS := op call array asm
break-check:
	@$(MAKE) --no-print-directory GTARGET=riscv64 M=m0 break-run
break-run: $(B)/m0/hello.ff
	@bad=0; d=$(B)/break; mkdir -p $$d; for k in $(BREAKS); do rm -f $$d/$$k.ff.txt; \
	    if RUSTC_BOOTSTRAP=1 FFRX_BREAK=$$k FFRX_OUT=$$d/$$k.ff.txt FFRX_SHARED=$(B)/shared.ff.txt FFRX_INCLUDE=glibc FFRX_STORES=$(LIBDIR) \
	        FFRX_INDEX=$(B)/glibc-index.ff.txt $(RUN) -t 300 $(FFRX) --target $(RTRIPLE) $(RFLAGS) $(SYSFLAGS) -Copt-level=0 -L $(LIBDIR) \
	        tests/m0/hello.rs -o /dev/null 2> $$d/$$k.err; then echo "break-check: $$k: ffrx did not stop"; bad=1; \
	    elif grep -q "^ffrx: main: ffrx's tree check: " $$d/$$k.err && test ! -e $$d/$$k.ff.txt; then echo "break-check: $$k: $$(grep -m1 "tree check" $$d/$$k.err)"; \
	    else echo "break-check: $$k: ffrx stopped, but not by the tree check"; tail -3 $$d/$$k.err; bad=1; fi; \
	done; exit $$bad

# ffrx's tree of a test (tests/mN/NAME.tree, riscv64's): the forms the user chose
TREES := $(patsubst tests/%.tree,%,$(sort $(wildcard tests/*/*.tree)))
tree-check:
	@$(MAKE) --no-print-directory GTARGET=riscv64 $(TREES:%=$(BUILD)/riscv64/%.ff)
	@bad=0; for t in $(TREES); do \
	    if cmp -s $(BUILD)/riscv64/$$t.ff.txt tests/$$t.tree; then echo "tree-check: $$t: ffrx's tree as tests/$$t.tree"; \
	    else echo "tree-check: $$t: ffrx's tree is not tests/$$t.tree"; diff $(BUILD)/riscv64/$$t.ff.txt tests/$$t.tree | head; bad=1; fi; \
	done; exit $$bad

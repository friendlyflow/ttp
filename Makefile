# Root Makefile — calls the compiler and os sub-Makefiles, collecting their
# artifacts under ./build.
#
#   make            build everything (compiler + os)
#   make os         build the bare-metal RISC-V OS     -> build/os/os.elf
#   make compiler   build the RISC-V asm compiler      -> build/compiler/ttpc
#   make os-test    boot the OS in a qemu-system-riscv64 window
#   make os-console boot the OS with its serial console in this terminal
#   make compiler-test  print the tree of src/compiler/ttpc.ff with ttpc
#   make compiler-check assemble the programs in src/compiler/progs, compare
#                       them with GNU as and run them, for riscv64, x86_64,
#                       aarch64 and arm; every tree has its
#                       license (license / SPDX / notice, make licenses)
#   make bootstrap  ttpc assembles itself from ff: ttpc1 == ttpc1(ttpc1.ff),
#                   stage1 == stage2; and so on x86_64, aarch64 and arm from
#                   their own seeds (hosts/<host>/ttpc.s), without riscv64
#   make gcroots    keep glibc's source and toolchains (GLIBC_SRC, GLIBC_CC*,
#                   GLIBC_HEADERS*, C2FF_CLANG, LIBGCC_HEADERS) alive in nix gc, as
#                   ~/.cache/ttp/gcroots/<name>
#   make git-setup  register the ff diff and merge drivers (.gitattributes)
#                   in this repository's git config
#   make lane NAME=x  a worktree for a lane of work, ~/.cache/ttp/wt/x on a
#                   new branch ff/x from the current one, set up as above
#   make patch P=gen/patches/x.pl [T=ttpc.ff]  run a patch script on a
#                   tree of src/compiler (see src/compiler/gen/patchlib.pl)
#   make ports-check  every check of the ports branch, the independent ones
#                   at once: PASS or FAIL and the time of each
#   make crosschecks  after a ports-check, before ports goes into main: the
#                     Perl that s2ff, mki, cpp, fftext, ffsplit, headers and ff2c in ff
#                     replaced, against them
#   make c2ff-crosscheck  after a ports-check, before ports goes into main:
#                   the frozen gen/c2ff.pl and csema -l, the translator, give
#                   the same pages on each target's milestones
#   make datacheck  before ports goes into main: the bytes of every global
#                   of glibc in ff as ttpc emits them, against gcc's libc.a
#   make ports-sed  GNU sed in ff (src/ports/sed, port.mk) on each target:
#                   gcc's build, cpp's .i against gcc's, csema -l and ttpc
#                   against all of glibc in ff, sed's test suite with both
#                   programs (PORT_TARGETS; an hour a target the first time)
#   make ports-grep, ports-bc, ports-gawk, ports-findutils, ports-coreutils,
#   ports-diffutils, ports-gzip, ports-tar, ports-xz, ports-make, ports-bash
#                   the same for each of those (src/ports/<name>; gzip, tar
#                   and xz also their round trip, <name>-<target>.roundtrip)
#   make rust-m0    Rust in ff, M0 (src/rust, lane A-rust): ffrx, a driver of the
#                   flake's rustc 1.99.1 (RUST_FFRX), writes the THIR of each
#                   #![no_core] test of src/rust/tests/m0 as the C layer; ttpc
#                   with glibc in ff (GLIBC_FROM's) builds it, qemu runs it, as
#                   rustc's own program (RUST_TARGETS); and tree-check, the
#                   forms the user chose (tests/m0/*.tree)
#   make rust-m1    the same of src/rust/tests/m1 (M1: labeled breaks, let
#                   else, unions, consts, libraries and their THIR stores,
#                   ...), after M0's
#   make rust-m1c   the same of src/rust/tests/m1c: #![no_std] programs on
#                   core, compiled from the pinned source by ffrx (its rlib
#                   and THIR store first, per target)
#   make rust-m2    the same of src/rust/tests/m2: programs on alloc (Vec,
#                   String, format!, ...) and core, alloc compiled by ffrx too
#   make rust-m3    the same of src/rust/tests/m3: programs on std (rustc's
#                   main, println!, env::args, a panic's abort), std and its
#                   crates compiled by ffrx from the pinned source
#     RUST_FLAGS="..." to src/rust's make of each: BUILD=<folder>,
#                   GLIBC_FROM=<a ports sysroot and glibc in ff> or
#                   GLIBC_BUILD=<a glibc BUILD> (ports-check's rust step:
#                   its own folder and glibc)
#   make clean      remove ./build

BUILD := $(CURDIR)/build

.PHONY: all os compiler os-test os-console compiler-test compiler-check bootstrap gcroots git-setup lane patch ports-check clean

all: os compiler

# Each sub-Makefile takes a BUILD override so its artifacts land in the root
# build folder instead of its own src/<x>/build.
os:
	$(MAKE) -C src/os BUILD=$(BUILD)/os

compiler:
	$(MAKE) -C src/compiler BUILD=$(BUILD)/compiler

os-test:
	$(MAKE) -C src/os BUILD=$(BUILD)/os test

os-console:
	$(MAKE) -C src/os BUILD=$(BUILD)/os console

# Run ttpc (a Linux riscv64 binary) under qemu-riscv64 on an ff file.
compiler-test: compiler
	$(MAKE) -C src/compiler BUILD=$(BUILD)/compiler test

# Assemble the programs, check them against GNU as and run them; build and
# run the C programs (and with -O, check-O); the seeds of the other hosts
# agree with ttpc.s; the hex seed is its texts and binutils' seed (hex);
# ttp's own tools in ff (src/compiler/tools) agree with their Perl versions;
# shared.ff and x86_64gnu.ff are what make refresh makes of their sources.
# (CC_TOOLS: ports-check's step compiler-check leaves out tools-check-<t>,
# each a step of its own there)
CC_TOOLS := tools-check
compiler-check: compiler
	$(MAKE) -C src/compiler BUILD=$(BUILD)/compiler check licenses rvv simd run ctest check-O ctime cfwalk cws targets seeds hex abi debug $(CC_TOOLS) refresh-check copies-check

# ttpc.s (stage0) assembles ttpc in ff into stage1, stage1 assembles it into
# stage2: they must be the same. So too from the seed of each other host
# (natively on this one, under qemu-<host> on the others), whose stage1 must
# be what the riscv64 chain makes for it; then its C programs run. The
# x86_64, riscv64 and aarch64 seeds are built from hex0: hex0, hex2, M1 and
# asm assemble ttpc.s (SEED=hex: hex2 from ttpc.hex2; SEED=gnu: binutils
# from ttpc.s); so is arm's.
bootstrap:
	$(MAKE) -C src/compiler BUILD=$(BUILD)/compiler bootstraps

# The store paths of glibc's source and the toolchains src/glibc builds and
# reads it with,
# as `nix develop` sets them: glibc's build.log names its compiler and the
# kernel's headers by store path, and mki.pl runs those commands again, so
# a nix gc must not take them while the reference build is there. Each is
# a gc root, ~/.cache/ttp/gcroots/<name>, which `make gcroots` points at
# what the flake names now.
GCROOTS := $(HOME)/.cache/ttp/gcroots
GCROOT_VARS := GLIBC_SRC GLIBC_CC GLIBC_CC_aarch64 GLIBC_CC_x86_64 GLIBC_HEADERS GLIBC_HEADERS_aarch64 GLIBC_HEADERS_x86_64 GLIBC_CC_arm GLIBC_HEADERS_arm GXX GXX_aarch64 GXX_x86_64 GXX_arm C2FF_CLANG LIBGCC_HEADERS LIBGCC_HEADERS_aarch64 LIBGCC_HEADERS_x86_64 LIBGCC_HEADERS_arm SED_SRC GREP_SRC BC_SRC GAWK_SRC FINDUTILS_SRC COREUTILS_SRC DIFFUTILS_SRC GZIP_SRC TAR_SRC XZ_SRC MAKE_SRC ZLIB_SRC OPENSSL_SRC NIST_SHAVS GMP_SRC LIBTASN1_SRC NETTLE_SRC GNUTLS_SRC CURL_SRC RUST_FFRX
gcroots:
	@mkdir -p $(GCROOTS)
	@for v in $(GCROOT_VARS); do \
	    p=$$(printenv $$v) || { echo "gcroots: $$v is not set: run this in \`nix develop\`"; exit 1; }; \
	    s=$$(echo "$$p" | cut -d/ -f1-4); \
	    nix build --out-link $(GCROOTS)/$$v "$$s" || exit 1; \
	    echo "gcroots: $(GCROOTS)/$$v -> $$s"; \
	done

# ff trees are binary; git diffs them as text (fftext.pl, as textconv) and
# merges them as text (ffmerge.sh), the drivers .gitattributes names. The
# commands run from the top of the worktree, each worktree its own copy.
# src/compiler/tools/ffmerge.ff, built by stage2, does what ffmerge.sh does
# (tools-check compares them); it can be the driver by hand once built:
#   git config merge.ff.driver "build/compiler/tools/x86_64/ffmerge %O %A %B %P"
# git-setup keeps ffmerge.sh, since a fresh worktree has no stage2 yet.
git-setup:
	git config diff.ff.textconv "perl src/compiler/gen/fftext.pl txt"
	git config merge.ff.name "ff trees, merged as their text (src/compiler/gen/ffmerge.sh)"
	git config merge.ff.driver "sh src/compiler/gen/ffmerge.sh %O %A %B %P"

# A lane: a worktree of its own outside Dropbox (which renames files whose
# names differ only in case, and would sync every build), on a new branch
# from the current one.
LANES := $(HOME)/.cache/ttp/wt
lane:
	@test -n "$(NAME)" || { echo "usage: make lane NAME=x"; exit 1; }
	git worktree add $(LANES)/$(NAME) -b ff/$(NAME)
	$(MAKE) -C $(LANES)/$(NAME) git-setup
	@echo "lane: $(LANES)/$(NAME) on ff/$(NAME)"

# A patch script on a tree of src/compiler (P and T relative to it).
patch:
	$(MAKE) -C src/compiler BUILD=$(BUILD)/compiler patch P=$(P) $(if $(T),T=$(T))

# Every check of the ports branch, as one command for the master and the
# lanes: bootstrap first (nothing runs without its ttpc); then at once
# compiler-check (less tools-check), the tools of this machine (tools-host)
# and after them each target's tools-check-<t>, riscv64's glibc
# (units-ready, then each milestone's check followed by its round trip,
# and the generic program's), aarch64's (the same for its milestones,
# LINKED_aarch64, and its asm check) and x86_64's (units-ready, its
# milestones of LINKED_x86_64 as aarch64's, then the
# generic program's; its asm check; libgcc's tree's licenses and asm check,
# as each target's) and arm's (units-ready, LINKED_arm's
# milestones, its asm check), each asm check with the frames' (asmcfi-check,
# libgcc-asmcfi-check), and on each the stdbit program's check and textcount's check and round trip. Each step
# prints PASS or FAIL and its time as it ends, its output in
# CHECKLOG/<step>.log, and at the end all of them in order; make fails if
# one did. Each heavy command takes a slot of its own
# (src/compiler/gen/slot.sh), so PCJOBS steps (6) wait for at most the
# machine's three slots.
#   GBUILD   riscv64's glibc BUILD (the others' are GBUILD/<target>): by
#            default the worktree's own, ~/.cache/ttp/build/<worktree>/glibc,
#            never the shared ~/.cache/ttp/glibc-gcc16 another check may be
#            reading. Made where it is not there yet: obj/ a link to the
#            shared reference build's (read only), riscv64's i/ a copy of the
#            shared one's (make then makes again what is older than its
#            sources).
#   PC_STEPS some of the steps only (with what they need first), e.g.
#            make ports-check PC_STEPS="compiler-check floats-roundtrip"
#   PC_NOCACHE=1  every step runs, none taken from the cache (below)
# The cache of results (src/compiler/gen/pccache.sh, PCCACHE): a step of
# PC_CACHED whose inputs are byte for byte those of one that passed (in any
# worktree) is not run again: "PASS <step> cached (<key>)". Its key is
# sha256 over exactly its inputs, which src/glibc/pccache.mk lists for each
# (src/compiler/pccache.mk for the steps tools-check-<t>, cached inside
# their makes, and for check-Ol); only a PASS is kept, and no build
# output. The round trips (ff2c.pl, clang, roundtrip.pl on a page and its
# units' .i: never ttpc), asm-check (s2ff and ttpc on the asm parts;
# riscv64's and aarch64's before units-<target>, whose units-ready and
# milestone checks need its .asmok, which a hit writes again) and check-Ol
# (the same ttpc.ff, programs and check scripts). make pc-keys: each cached
# step's key now, HIT or MISS, nothing run but what its inputs are made of.
CHECKLOG ?= $(HOME)/.cache/ttp/check/$(notdir $(CURDIR))
PCJOBS ?= 3
GBUILD ?= $(HOME)/.cache/ttp/build/$(notdir $(CURDIR))/glibc
GLIBC_REF := $(HOME)/.cache/ttp/glibc-gcc16
PC_SLOT := sh src/compiler/gen/slot.sh -v 8000000 -t 3600
# (compiler-check a cap of its own, 14400 s: it was at 3132 s before T5 and
# grows with the tools: x86gnu's 30,911 forms, each target's s2ff on
# x86_64's samples with the 30 MB gnu tree, under qemu 5-7 s a run; 5400 s
# until 2026-11-26, which load alone took it past in three checks: 4811 to
# 7495 s measured with other lanes running, while the cache shortens it
# only when the tools and trees are unchanged; 9000 s until 2026-12-24,
# which load took it past in 706ece7f's check, S5's needing 8847 s)
PC_SLOT_CC := sh src/compiler/gen/slot.sh -v 8000000 -t 14400
PC_MS := $(shell sed -n 's/^MILESTONES := //p' src/glibc/Makefile)
PC_TT := riscv64 aarch64 x86_64 arm
# (src/glibc runs the tools the tools step made, this BUILD's: mki, cpp, s2ff,
# csema; every step that runs src/glibc waits for that step, through
# pc-units-<target> or itself: a fresh BUILD's asm steps ran before mki was
# made, 2026-11-13)
PC_GLIBC = $(MAKE) --no-print-directory -C src/glibc BUILD=$(GBUILD)$(if $(1),/$(1)) $(if $(1),GTARGET=$(1)) CPTOOLS=$(BUILD)/compiler/tools/$(PC_HOST) CSHEAPLOCK=$(CHECKLOG)/csheap.lock
PC_A64 := $(shell sed -n 's/^LINKED_aarch64 := //p' src/glibc/Makefile)
PC_X64 := $(shell sed -n 's/^LINKED_x86_64 := //p' src/glibc/Makefile)
PC_ARM := $(shell sed -n 's/^LINKED_arm := //p' src/glibc/Makefile)
PC_STEPS := bootstrap tools tools-host compiler-check $(PC_TT:%=tools-check-%) check-Ol check-O2 asm-riscv64 units-riscv64 $(foreach m,$(PC_MS),$(m)-check $(m)-roundtrip) generic-riscv64 libgcc-riscv64 cparse-riscv64 csema-riscv64 \
	asm-aarch64 units-aarch64 $(foreach m,$(PC_A64),$(m)-aarch64 $(m)-roundtrip-aarch64) generic-aarch64 libgcc-aarch64 csema-aarch64 \
	units-x86_64 $(foreach m,$(PC_X64),$(m)-x86_64 $(m)-roundtrip-x86_64) generic-x86_64 asm-x86_64 libgcc-x86_64 csema-x86_64 \
	units-arm $(foreach m,$(PC_ARM),$(m)-arm $(m)-roundtrip-arm) asm-arm libgcc-arm csema-arm \
	check-O-riscv64 check-O-aarch64 check-O-x86_64 check-O-arm \
	$(foreach t,riscv64 aarch64 x86_64 arm,stdbit-$(t) textcount-$(t) roundnames-$(t) cpp-$(t) textnames-$(t)) \
	whole-riscv64 whole-aarch64 whole-x86_64 whole-arm \
	rust-m0-riscv64
# $(call pc_step,name,command): the step, PASS or FAIL in CHECKLOG/name.result,
# with its time and how much of it its commands waited for a slot
pc_step = @s=$$(date +%s); if TTP_SLOTLOG=$(CHECKLOG)/$(1).slots $(2) > $(CHECKLOG)/$(1).log 2>&1; then r=PASS; else r=FAIL; fi; \
	w=$$(awk '{ w += $$1 } END { print w + 0 }' $(CHECKLOG)/$(1).slots 2> /dev/null || echo 0); \
	echo "$$r $(1) $$(( $$(date +%s) - s )) s ($$w s in slot queues)$$(test $$r = PASS || echo " log $(CHECKLOG)/$(1).log")" | tee $(CHECKLOG)/$(1).result
# The steps taken from the cache when they can be, and the cache
PC_CACHED := $(PC_MS:%=%-roundtrip) check-Ol $(PC_A64:%=%-roundtrip-aarch64) $(PC_X64:%=%-roundtrip-x86_64) $(PC_ARM:%=%-roundtrip-arm) \
	asm-riscv64 asm-aarch64 asm-x86_64 asm-arm
PCCACHE ?= $(HOME)/.cache/ttp/check-cache
# $(call pc_cstep,name,target,goal): pc_step of src/glibc's goal on target
# (riscv64 if none) through the cache, its key from src/glibc's pckey-goal;
# pc_kstep only its key (make pc-keys)
pc_cstep = @sh src/compiler/gen/pccache.sh $(1) $(CHECKLOG) '$(call PC_GLIBC,$(2)) pckey-$(3)' $(call PC_GLIBC,$(2)) $(3)
pc_kstep = @sh src/compiler/gen/pccache.sh -n $(1) $(CHECKLOG)-keys '$(call PC_GLIBC,$(2)) pckey-$(3)' true

# One ports-check at a time on this machine (lanes share the 3 slots: three
# checks at once took 2 hours each instead of 15 minutes); the time it prints
# includes the wait for the lock.
PCLOCK ?= $(HOME)/.cache/ttp/ports-check.lock
# Once it holds the lock, the branch must contain origin/ports as it is then
# (fetched), so that a green check of a lane is a green check of ports
# with it: ports takes it by fast-forward, no second check (2026-11-20; a
# lane whose base had moved cost one more 3-hour check each time).
# PC_ANYBASE=1 checks a branch as it is. Its steps get the slot no lane
# takes, slot.pc (TTP_PCSLOT, gen/slot.sh).
PC_BASE = test -n "$(PC_ANYBASE)" || { git fetch -q origin ports 2> /dev/null; \
	git merge-base --is-ancestor origin/ports HEAD || { echo "ports-check: this branch lacks origin/ports $$(git rev-parse --short origin/ports): merge it, then run the check again"; exit 3; }; }
ports-check:
	@rm -rf $(CHECKLOG) && mkdir -p $(CHECKLOG)
	@flock -n $(PCLOCK) true || echo "ports-check: another ports-check runs (lock $(PCLOCK)), waiting for it"
	@s=$$(date +%s); flock $(PCLOCK) sh -c '$(PC_BASE) && TTP_PCSLOT=1 $(if $(PC_NOCACHE),,TTP_PCCACHE=$(PCCACHE)) exec $(MAKE) --no-print-directory -j$(PCJOBS) $(PC_STEPS:%=pc-%)' || test $$? -ne 3 || exit 1; \
	echo "ports-check: $$(( $$(date +%s) - s )) s, logs in $(CHECKLOG)"; \
	ok=1; for t in $(PC_STEPS); do cat $(CHECKLOG)/$$t.result 2> /dev/null || echo "SKIP $$t"; grep -qs '^PASS' $(CHECKLOG)/$$t.result || ok=; done; \
	test -n "$$ok"

pc-bootstrap:
	$(call pc_step,bootstrap,$(PC_SLOT) $(MAKE) -j1 bootstrap)
	@grep -q '^PASS' $(CHECKLOG)/bootstrap.result
# Rust in ff, M0 on riscv64 (src/rust, lane A-rust): ffrx (the flake's
# rustc 1.99.1, RUST_FFRX: the check runs in nix develop), rustc's programs
# and ttpc's of tests/m0, and tree-check. ttpc: bootstrap's own build of it
# for this machine (x86_64/cross, which bootstrap compares with x86_64's
# stage1; on riscv64 boot's stage2), run natively: no ttpc there, the step
# fails. The step takes one slot for all its commands (-j1): on 2026-12-24
# its commands, each in a slot of its own, waited 5850 s of its 7949 s for
# slots, and stage2 under qemu took 2071 s. All of it built afresh in a folder of the check's
# own, PC_RUST (emptied first: ffrx, the libraries, every test), with this
# check's glibc (GBUILD's: glibc in ff from whole-riscv64's reachall-check,
# the C library of rustc's programs from its obj), only read
PC_RUST := $(BUILD)/pc-rust
PC_RUST_TTPC = $(BUILD)/compiler/$(if $(filter x86_64,$(PC_HOST)),x86_64/cross,boot/stage2)
PC_SLOT_RUST := sh src/compiler/gen/slot.sh -v 8000000 -t 5400
pc-rust-m0-riscv64: pc-bootstrap pc-whole-riscv64
	@rm -rf $(PC_RUST)
	$(call pc_step,rust-m0-riscv64,$(PC_SLOT_RUST) $(MAKE) -j1 --no-print-directory rust-m0 RUST_TARGETS=riscv64 RUST_FLAGS="BUILD=$(PC_RUST) GLIBC_BUILD=$(GBUILD) TTPC=$(PC_RUST_TTPC) TTPC_HOST=$(PC_HOST)")
# (compiler-check less tools-check-<t>, 14208 s of its 14400 in C++'s check
# of 2027-01-01 with them: each is a step of its own, beside it, below)
pc-compiler-check: pc-bootstrap pc-tools pc-tools-host
	$(call pc_step,compiler-check,$(PC_SLOT_CC) $(MAKE) -j1 compiler-check CC_TOOLS="tools-dev-check tools-dev-valgrind")
# this machine's build of every tool of src/compiler (tools: those of the
# tools step and the rest, cparse, cprint and ffopt among them) and what
# each tools-check-<t> reads of them (NIST's vectors, the C units): made
# once, first, so that the steps beside each other make none of it twice
PC_SLOT_TH := sh src/compiler/gen/slot.sh -v 8000000 -t 7200
pc-tools-host: pc-bootstrap pc-tools
	$(call pc_step,tools-host,$(PC_SLOT_TH) $(PC_COMPILER) tools tools-inputs)
# each target's tools-check (src/compiler's tools-check-<t>: its tools, built
# for it by stage2, against their Perl), through the cache (its key
# src/compiler's pckey-tools-check-<t>, pccache.mk, as before), each with a
# time limit of its own; the refs of the C parser and csema against clang
# the first one that needs them makes, under a lock (src/compiler's tools-refs)
PC_SLOT_TC := sh src/compiler/gen/slot.sh -v 8000000 -t 14400
define pc_toolscheck
pc-tools-check-$(1): pc-tools-host
	$$(call pc_step,tools-check-$(1),$$(PC_SLOT_TC) $$(PC_COMPILER) $$(if $$(TTP_PCCACHE),pc-)tools-check-$(1))
endef
$(foreach t,$(PC_TT),$(eval $(call pc_toolscheck,$(t))))
# -O's check build (src/compiler's check-Ol): every C program of check-O
# built with -O by a copy of ttpc that stops where L or X is read after a
# fused primitive, byte for byte stage2 -O's. It needs stage2 (made by
# bootstrap) and no glibc: one slot, beside the glibc steps (about 4
# minutes to build the check ttpc, then 30-35 on one slot), through the
# cache (its key src/compiler's pckey-check-Ol, pccache.mk). It was no step
# before: ports 78a16fd broke it (a data layer past 255 children) unseen.
PC_COMPILER = $(MAKE) --no-print-directory -C src/compiler BUILD=$(BUILD)/compiler
PC_SLOT_OL := sh src/compiler/gen/slot.sh -v 8000000 -t 7200
pc-check-Ol: pc-bootstrap
	@sh src/compiler/gen/pccache.sh check-Ol $(CHECKLOG) '$(PC_COMPILER) pckey-check-Ol' $(PC_SLOT_OL) $(PC_COMPILER) check-Ol
pck-check-Ol:
	@sh src/compiler/gen/pccache.sh -n check-Ol $(CHECKLOG)-keys '$(PC_COMPILER) pckey-check-Ol' true
# -O2's check (src/compiler's check-O2, lane S5): ffopt as ffopt-id gives
# the plain build's bytes for every C program of check-O on riscv64 and each
# target with -j4, -j0 and -g, and as ffopt-check (its IR and registers
# verified) every C program of ctest and ctest-<target> built with -O2 runs
# as its .expect says, -j4, -j0 and -g; ttpc -O2's messages where the
# optimiser is missing, cannot start or fails. It needs stage2 and the
# host's ffopt (made by tools-host) and no glibc: one slot.
PC_SLOT_O2 := sh src/compiler/gen/slot.sh -v 8000000 -t 21600
pc-check-O2: pc-tools-host
	$(call pc_step,check-O2,$(PC_SLOT_O2) $(PC_COMPILER) check-O2)
# the translator, csema -l (src/compiler/tools, this machine's build): every
# page of glibc and libgcc is its, so it is made first, alone (compiler-check
# makes it too, later); and the C preprocessor in ff, cpp, for the cpp steps,
# mki, s2ff, fftext, licenses, ffsplit, headers and ff2c for src/glibc
PC_HOST := $(if $(filter x86_64,$(shell uname -m)),x86_64,riscv64)
pc-tools: pc-bootstrap
	$(call pc_step,tools,$(PC_SLOT) $(MAKE) -C src/compiler BUILD=$(BUILD)/compiler $(BUILD)/compiler/tools/$(PC_HOST)/csema $(BUILD)/compiler/tools/$(PC_HOST)/cpp $(BUILD)/compiler/tools/$(PC_HOST)/mki $(BUILD)/compiler/tools/$(PC_HOST)/s2ff $(BUILD)/compiler/tools/$(PC_HOST)/fftext $(BUILD)/compiler/tools/$(PC_HOST)/licenses $(BUILD)/compiler/tools/$(PC_HOST)/ffsplit $(BUILD)/compiler/tools/$(PC_HOST)/headers $(BUILD)/compiler/tools/$(PC_HOST)/ff2c $(BUILD)/compiler/tools/$(PC_HOST)/roundtrip $(BUILD)/compiler/tools/$(PC_HOST)/tests)
	@grep -q '^PASS' $(CHECKLOG)/tools.result
# the BUILDs, where they are not there yet
pc-gbuild:
	@test "$(abspath $(GBUILD))" != "$(abspath $(GLIBC_REF))" || { echo "ports-check: GBUILD is the shared $(GLIBC_REF): give it a folder of its own"; exit 1; }
	@for t in riscv64 aarch64 x86_64 arm; do \
	    d=$(GBUILD)$$(test $$t = riscv64 || echo /$$t); s=$(GLIBC_REF)$$(test $$t = riscv64 || echo /$$t); \
	    test -e $$d/obj && continue; \
	    mkdir -p $$d && ln -sfn $$(readlink -f $$s/obj) $$d/obj || exit 1; \
	    echo "ports-check: $$d, obj from $$s"; \
	done
pc-asm-riscv64: pc-bootstrap pc-tools pc-gbuild
	$(call pc_cstep,asm-riscv64,,asm-check)
pc-units-riscv64: pc-bootstrap pc-tools pc-gbuild pc-asm-riscv64
	$(call pc_step,units-riscv64,$(call PC_GLIBC) units-ready)
define pc_milestone
pc-$(1)-check: pc-units-riscv64
	$$(call pc_step,$(1)-check,$$(call PC_GLIBC) $(1)-check)
pc-$(1)-roundtrip: pc-$(1)-check
	$$(call pc_cstep,$(1)-roundtrip,,$(1)-roundtrip)
pck-$(1)-roundtrip:
	$$(call pc_kstep,$(1)-roundtrip,,$(1)-roundtrip)
endef
$(foreach m,$(PC_MS),$(eval $(call pc_milestone,$(m))))
pc-generic-riscv64: pc-units-riscv64
	$(call pc_step,generic-riscv64,$(call PC_GLIBC) generic-check generic-roundtrip)
# libgcc in ff (src/libgcc): its tree's licenses (its functions are the
# milestones gccrt's and unwind's, their round trip gccrt's)
pc-libgcc-riscv64: pc-units-riscv64
	$(call pc_step,libgcc-riscv64,$(call PC_GLIBC) libgcc-licenses libgcc-asmcfi-check)
# the C parser in ff (T3a) on every unit and milestone program's .i
pc-cparse-riscv64: pc-tools-host $(PC_MS:%=pc-%-check)
	$(call pc_step,cparse-riscv64,$(call PC_GLIBC) cparse-check)
# the types and semantics of C in ff (T3b) against clang on the same units
# (after tools-host: this build's tools, not the tools of before)
pc-csema-riscv64: pc-tools-host $(PC_MS:%=pc-%-check)
	$(call pc_step,csema-riscv64,$(call PC_GLIBC) csema-check)
# (the C layer is csema's now, the translator's: c2ff.pl against it is
# c2ff-crosscheck, below, not a step of ports-check)
# (csema on the other targets' units, a minute or two each)
pc-csema-aarch64: pc-tools-host $(PC_A64:%=pc-%-aarch64)
	$(call pc_step,csema-aarch64,$(call PC_GLIBC,aarch64) csema-check)
pc-csema-x86_64: pc-tools-host $(PC_X64:%=pc-%-x86_64)
	$(call pc_step,csema-x86_64,$(call PC_GLIBC,x86_64) csema-check)
pc-csema-arm: pc-tools-host $(PC_ARM:%=pc-%-arm)
	$(call pc_step,csema-arm,$(call PC_GLIBC,arm) csema-check)
pc-asm-aarch64: pc-bootstrap pc-tools pc-gbuild
	$(call pc_cstep,asm-aarch64,aarch64,asmcfi-check)
pc-units-aarch64: pc-bootstrap pc-tools pc-gbuild pc-asm-aarch64
	$(call pc_step,units-aarch64,$(call PC_GLIBC,aarch64) units-ready)
define pc_a64
pc-$(1)-aarch64: pc-units-aarch64
	$$(call pc_step,$(1)-aarch64,$$(call PC_GLIBC,aarch64) $(1)-check)
pc-$(1)-roundtrip-aarch64: pc-$(1)-aarch64
	$$(call pc_cstep,$(1)-roundtrip-aarch64,aarch64,$(1)-roundtrip)
pck-$(1)-roundtrip-aarch64:
	$$(call pc_kstep,$(1)-roundtrip-aarch64,aarch64,$(1)-roundtrip)
endef
$(foreach m,$(PC_A64),$(eval $(call pc_a64,$(m))))
pc-libgcc-aarch64: pc-units-aarch64
	$(call pc_step,libgcc-aarch64,$(call PC_GLIBC,aarch64) libgcc-licenses libgcc-asmcfi-check)
pc-generic-aarch64: pc-units-aarch64
	$(call pc_step,generic-aarch64,$(call PC_GLIBC,aarch64) generic-check generic-roundtrip)
pc-units-x86_64: pc-bootstrap pc-tools pc-gbuild
	$(call pc_step,units-x86_64,$(call PC_GLIBC,x86_64) units-ready)
define pc_x64
pc-$(1)-x86_64: pc-units-x86_64
	$$(call pc_step,$(1)-x86_64,$$(call PC_GLIBC,x86_64) $(1)-check)
pc-$(1)-roundtrip-x86_64: pc-$(1)-x86_64
	$$(call pc_cstep,$(1)-roundtrip-x86_64,x86_64,$(1)-roundtrip)
pck-$(1)-roundtrip-x86_64:
	$$(call pc_kstep,$(1)-roundtrip-x86_64,x86_64,$(1)-roundtrip)
endef
$(foreach m,$(PC_X64),$(eval $(call pc_x64,$(m))))
pc-generic-x86_64: pc-units-x86_64
	$(call pc_step,generic-x86_64,$(call PC_GLIBC,x86_64) generic-check generic-roundtrip)
pc-asm-x86_64: pc-bootstrap pc-tools pc-gbuild
	$(call pc_cstep,asm-x86_64,x86_64,asmcfi-check)
pc-libgcc-x86_64: pc-units-x86_64
	$(call pc_step,libgcc-x86_64,$(call PC_GLIBC,x86_64) libgcc-licenses libgcc-asmcfi-check)
# arm: its milestones of LINKED_arm, as x86_64's, and its asm check (no
# generic program: progs/generic.c takes a long for 64 bits)
pc-units-arm: pc-bootstrap pc-tools pc-gbuild
	$(call pc_step,units-arm,$(call PC_GLIBC,arm) units-ready)
define pc_arm
pc-$(1)-arm: pc-units-arm
	$$(call pc_step,$(1)-arm,$$(call PC_GLIBC,arm) $(1)-check)
pc-$(1)-roundtrip-arm: pc-$(1)-arm
	$$(call pc_cstep,$(1)-roundtrip-arm,arm,$(1)-roundtrip)
pck-$(1)-roundtrip-arm:
	$$(call pc_kstep,$(1)-roundtrip-arm,arm,$(1)-roundtrip)
endef
$(foreach m,$(PC_ARM),$(eval $(call pc_arm,$(m))))
pc-libgcc-arm: pc-units-arm
	$(call pc_step,libgcc-arm,$(call PC_GLIBC,arm) libgcc-licenses libgcc-asmcfi-check)
pc-asm-arm: pc-bootstrap pc-tools pc-gbuild
	$(call pc_cstep,asm-arm,arm,asmcfi-check)
# all of glibc in ff (glibc.ff, its index), on each target: the csema
# programs of ALLPROGS (src/glibc's PC_CSPROGS) against gcc's output, and
# reachall-check, a program that takes the address of every root, so ttpc
# compiles every function and global of it: the milestones translate only
# what their roots reach, and csema's typelocal gap (a call through a
# renamed parameter, tsearch's) passed two ports-checks while every program
# of the whole tree stopped. Always, on all four targets (each translates
# all of its glibc first: riscv64's reach program 14 MB, x86_64's 19 MB,
# aarch64's 12 MB, arm's 13 MB, within bl's 128 and 32 MiB; riscv64's jal
# to another function is tail or call, fault 62). folds-check: two folders'
# statics of the same names beside glibc, each its own folder's (F-34).
PC_CSPROGS := $(shell sed -n 's/^PC_CSPROGS := //p' src/glibc/Makefile)
define pc_whole
pc-whole-$(1): pc-tools-host pc-units-$(1)
	$$(call pc_step,whole-$(1),$$(call PC_GLIBC,$(filter-out riscv64,$(1))) reachall-check folds-check $$(PC_CSPROGS:%=%-check))
endef
$(foreach t,riscv64 aarch64 x86_64 arm,$(eval $(call pc_whole,$(t))))
# -O (ttpc's peephole): each target's milestones built with -O, after
# their checks (src/glibc's check-O)
pc-check-O-riscv64: $(PC_MS:%=pc-%-check)
	$(call pc_step,check-O-riscv64,$(call PC_GLIBC) check-O)
pc-check-O-aarch64: $(PC_A64:%=pc-%-aarch64)
	$(call pc_step,check-O-aarch64,$(call PC_GLIBC,aarch64) check-O)
pc-check-O-x86_64: $(PC_X64:%=pc-%-x86_64)
	$(call pc_step,check-O-x86_64,$(call PC_GLIBC,x86_64) check-O)
pc-check-O-arm: $(PC_ARM:%=pc-%-arm)
	$(call pc_step,check-O-arm,$(call PC_GLIBC,arm) check-O)
# the text items of byte arrays that are names too (src/glibc's
# textnames-check), each target's milestones' trees, seconds each
pc-textnames-riscv64: $(PC_MS:%=pc-%-check)
	$(call pc_step,textnames-riscv64,$(call PC_GLIBC) textnames-check)
pc-textnames-aarch64: $(PC_A64:%=pc-%-aarch64)
	$(call pc_step,textnames-aarch64,$(call PC_GLIBC,aarch64) textnames-check)
pc-textnames-x86_64: $(PC_X64:%=pc-%-x86_64)
	$(call pc_step,textnames-x86_64,$(call PC_GLIBC,x86_64) textnames-check)
pc-textnames-arm: $(PC_ARM:%=pc-%-arm)
	$(call pc_step,textnames-arm,$(call PC_GLIBC,arm) textnames-check)
# C23's bit functions (progs/stdbit.c) on each target
define pc_stdbit
pc-stdbit-$(1): pc-units-$(1)
	$$(call pc_step,stdbit-$(1),$$(call PC_GLIBC,$(filter-out riscv64,$(1))) stdbit-check)
endef
$(foreach t,riscv64 aarch64 x86_64 arm,$(eval $(call pc_stdbit,$(t))))
# what c2ff reads from clang's text (progs/textcount.c) on each target, its round trip too
define pc_textcount
pc-textcount-$(1): pc-units-$(1)
	$$(call pc_step,textcount-$(1),$$(call PC_GLIBC,$(filter-out riscv64,$(1))) textcount-check textcount-roundtrip)
endef
$(foreach t,riscv64 aarch64 x86_64 arm,$(eval $(call pc_textcount,$(t))))
# where one name or one place stands for two things (progs/roundnames.c, progs/units-a.c and -b.c) on each target,
# and a global of sizeof (progs/globsize.c)
define pc_roundnames
pc-roundnames-$(1): pc-units-$(1) pc-tools-host
	$$(call pc_step,roundnames-$(1),$$(call PC_GLIBC,$(filter-out riscv64,$(1))) roundnames-check roundnames-roundtrip units-check globsize-check)
endef
$(foreach t,riscv64 aarch64 x86_64 arm,$(eval $(call pc_roundnames,$(t))))
# the C preprocessor in ff (cpp, made by the tools step) against gcc -E on
# each target's milestone units (src/glibc's cpp-check)
define pc_cpp
pc-cpp-$(1): pc-units-$(1)
	$$(call pc_step,cpp-$(1),$$(call PC_GLIBC,$(filter-out riscv64,$(1))) cpp-check)
endef
$(foreach t,riscv64 aarch64 x86_64 arm,$(eval $(call pc_cpp,$(t))))
.PHONY: $(PC_STEPS:%=pc-%) pc-gbuild
# (the asm steps' keys)
$(foreach t,riscv64 aarch64 x86_64 arm,$(eval pck-asm-$(t): ; $$(call pc_kstep,asm-$(t),$(filter-out riscv64,$(t)),$(if $(filter riscv64,$(t)),asm-check,asmcfi-check))))
# Each cached step's key, HIT or MISS: what its inputs are made of is made
# (a page, a part's .dump), nothing else runs: each command of src/glibc
# in a slot of its own, as in ports-check (not all in one: csema -l's cap is
# above a slot's 8 GB). Then compiler-check's tools-check-<t>
# (src/compiler's pc-keys, which builds the tools: in a slot, as
# compiler-check). Run it after make bootstrap and the tools step.
pc-keys:
	@mkdir -p $(CHECKLOG)-keys
	@$(MAKE) --no-print-directory -k $(PC_CACHED:%=pck-%)
	@$(PC_SLOT_CC) $(MAKE) -C src/compiler --no-print-directory BUILD=$(BUILD)/compiler PCKEYDIR=$(CHECKLOG)-keys pc-keys
.PHONY: pc-keys $(PC_CACHED:%=pck-%)

# The cross-check of the frozen c2ff.pl (src/glibc's c2ff-crosscheck) on the
# BUILDs of the last ports-check, each target in turn: run it before ports
# goes into main, not on every change. Its output in CHECKLOG/c2ff-<target>.log.
c2ff-crosscheck:
	@mkdir -p $(CHECKLOG); ok=1; for t in riscv64 aarch64 x86_64 arm; do \
	    if $(MAKE) --no-print-directory -C src/glibc BUILD=$(GBUILD)$$(test $$t = riscv64 || echo /$$t) GTARGET=$$t c2ff-crosscheck > $(CHECKLOG)/c2ff-$$t.log 2>&1; \
	    then echo "PASS c2ff-crosscheck $$t"; else echo "FAIL c2ff-crosscheck $$t, log $(CHECKLOG)/c2ff-$$t.log"; ok=; fi; \
	done; test -n "$$ok"
.PHONY: c2ff-crosscheck

# The cross-checks of the Perl the tools in ff replaced (src/glibc's
# s2ff-, mki-, cpp-, cpp-tests-, fftext-, ffsplit-, headers-, ff2c-, roundtrip- and tests-crosscheck) on the BUILDs of the
# last ports-check, each target in turn, as c2ff-crosscheck: before ports
# goes into main (cpp-tests- and tests-crosscheck need their tests builds, GBUILD/tests
# and GBUILD/<target>/tests: make tests-ref AREA=x, or obj a link to another
# tests build's). Their output in CHECKLOG/<check>-<target>.log.
# (csema-crosscheck: gcc's build of csema's dev C against the ttpc-built one on
# all of glibc's page, byte for byte: some 25 minutes a target)
XCHECKS ?= s2ff-crosscheck mki-crosscheck cpp-crosscheck cpp-tests-crosscheck fftext-crosscheck ffsplit-crosscheck headers-crosscheck ff2c-crosscheck roundtrip-crosscheck tests-crosscheck csema-crosscheck
crosschecks:
	@mkdir -p $(CHECKLOG); ok=1; for c in $(XCHECKS); do for t in riscv64 aarch64 x86_64 arm; do \
	    if $(MAKE) --no-print-directory -C src/glibc BUILD=$(GBUILD)$$(test $$t = riscv64 || echo /$$t) GTARGET=$$t $$c > $(CHECKLOG)/$$c-$$t.log 2>&1; \
	    then echo "PASS $$c $$t: $$(grep -h 'crosscheck' $(CHECKLOG)/$$c-$$t.log | tail -2 | tr '\n' ' ')"; else echo "FAIL $$c $$t, log $(CHECKLOG)/$$c-$$t.log"; ok=; fi; \
	done; done; test -n "$$ok"
.PHONY: crosschecks

# The data of all of glibc (src/glibc's datacheck): the bytes ttpc emits for
# each global and static of glibc in ff against gcc's libc.a objects, each
# target in turn, on the BUILDs of all of glibc (GBUILD's FF, or DCFF_<target>:
# another build's FF, read only). Not a step of ports-check: it needs all of
# glibc in ff (hours the first time); some 3 minutes a target once that is
# made. Run it before ports goes into main. Its output in CHECKLOG/datacheck-<target>.log.
DC_TARGETS ?= x86_64 riscv64 aarch64 arm
datacheck:
	@mkdir -p $(CHECKLOG); ok=1; for t in $(DC_TARGETS); do \
	    d=$(GBUILD)$$(test $$t = riscv64 || echo /$$t); ff=$$(eval echo \$${DCFF_$$t:-$$d/ff}); \
	    if $(MAKE) --no-print-directory -C src/glibc BUILD=$$d GTARGET=$$t DCFF=$$ff datacheck > $(CHECKLOG)/datacheck-$$t.log 2>&1; \
	    then echo "PASS datacheck $$t:$$(grep "^datacheck ($$t): [0-9]* compared" $(CHECKLOG)/datacheck-$$t.log | cut -d: -f2-)"; \
	    else echo "FAIL datacheck $$t, log $(CHECKLOG)/datacheck-$$t.log"; ok=; fi; \
	done; test -n "$$ok"
.PHONY: datacheck

# A program of the outside world in ff (src/ports/<name>: sed, grep, ...):
# each target's steps in turn, after bootstrap and the tools (csema, cpp);
# the table of each in CHECKLOG/<name>-<target>.table, which fails where a
# test's result differs between gcc's program and ttpc's. PORT_FLAGS goes
# to each port's make (GLIBC_FROM=..., see src/ports/port.mk).
PORTS := sed grep bc gawk findutils coreutils diffutils gzip tar xz make zlib openssl gmp libtasn1 nettle bash
PORT_TARGETS ?= x86_64 riscv64 aarch64 arm
PORT_FLAGS ?=
.PHONY: $(PORTS:%=ports-%)
$(PORTS:%=ports-%): ports-%:
	@mkdir -p $(CHECKLOG); ok=1; for t in $(PORT_TARGETS); do \
	    if $(MAKE) --no-print-directory -C src/ports/$* GTARGET=$$t $(PORT_FLAGS) ref units ff licenses check > $(CHECKLOG)/$*-$$t.log 2>&1; \
	    then cp $(HOME)/.cache/ttp/build/$(notdir $(CURDIR))/ports/$*/$$t/check.table $(CHECKLOG)/$*-$$t.table; echo "$* $$t: $$(head -1 $(CHECKLOG)/$*-$$t.table)"; \
	        grep -q "differ 0, missing 0" $(CHECKLOG)/$*-$$t.table || ok=; \
	        r=$(HOME)/.cache/ttp/build/$(notdir $(CURDIR))/ports/$*/$$t/roundtrip.table; if test -e $$r; then \
	            cp $$r $(CHECKLOG)/$*-$$t.roundtrip; echo "$* $$t: $$(head -1 $$r)"; grep -q "differ 0, missing 0" $$r || ok=; fi; \
	    else echo "FAIL $* $$t, log $(CHECKLOG)/$*-$$t.log"; ok=; fi; \
	done; test -n "$$ok"
RUST_TARGETS ?= riscv64 x86_64 aarch64 arm
# RUST_FLAGS: to src/rust's make (BUILD=..., GLIBC_FROM=..., GLIBC_BUILD=...)
RUST_FLAGS ?=
.PHONY: rust-m0
rust-m0:
	@for t in $(RUST_TARGETS); do $(MAKE) --no-print-directory -C src/rust $(RUST_FLAGS) GTARGET=$$t M=m0 ref-check ff-check || exit 1; done
	@$(MAKE) --no-print-directory -C src/rust $(RUST_FLAGS) tree-check
.PHONY: rust-m1
rust-m1:
	@for t in $(RUST_TARGETS); do $(MAKE) --no-print-directory -C src/rust $(RUST_FLAGS) GTARGET=$$t M=m1 ref-check ff-check || exit 1; done
	@$(MAKE) --no-print-directory -C src/rust $(RUST_FLAGS) tree-check
.PHONY: rust-m1c
rust-m1c:
	@for t in $(RUST_TARGETS); do $(MAKE) --no-print-directory -C src/rust $(RUST_FLAGS) GTARGET=$$t M=m1c ref-check ff-check || exit 1; done
.PHONY: rust-m2
rust-m2:
	@for t in $(RUST_TARGETS); do $(MAKE) --no-print-directory -C src/rust $(RUST_FLAGS) GTARGET=$$t M=m2 ref-check ff-check || exit 1; done
.PHONY: rust-m3
rust-m3:
	@for t in $(RUST_TARGETS); do $(MAKE) --no-print-directory -C src/rust $(RUST_FLAGS) GTARGET=$$t M=m3 ref-check ff-check || exit 1; done
clean:
	$(MAKE) -C src/os BUILD=$(BUILD)/os clean
	$(MAKE) -C src/compiler BUILD=$(BUILD)/compiler clean
	rm -rf $(BUILD)

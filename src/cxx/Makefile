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
#   make tree-check    csema -l's tree of each test that has a tests/mN/NAME.tree
#                      (riscv64): the C++ forms as the user chose them
#   make ff-check      every test through ff: cpp, csema -l, ttpc (with glibc in
#                      ff, GLIBC_FROM's), qemu: as its expect (all-ff-check: 4);
#                      O=1 the same with ttpc -O (NAME.oprog); GLIBC_FF=DIR reads a
#                      snapshot of the glibc pages (make glibc-ff-snapshot)
#                      tests/known/NAME.cc is a known difference, a fault not closed
#                      yet (its first line names it): out of TESTS and the green
#                      count; by hand make ff-check TESTS=known/NAME fails until it is
#   make cpp-check     cpp's C++ mode (-x c++, ../compiler/tools/dev/pp) on
#                      every test and tests/pp/*.cc (the libstdc++ headers,
#                      the lexer's C++): its .ii must be g++ -E's, byte for byte
#   make lex-check     cparse -x c++ -t (the C parser's lexer in C++) on
#                      tests/lex/*.ii: its tokens are tests/lex/NAME.expect
#   make stop-check    tests/stop/NAME.cc, C++ that g++ rejects: csema must stop
#                      on it with the message its first line names (// stops: TEXT);
#                      a limit (// stops, not yet: TEXT) is C++ g++ takes, csema stops
#   make abi-check     tests/abi: g++'s and csema's halves of one program call each
#                      other with classes by value: as g++'s whole program (all-abi-check: 4)
#   make parse-check   cparse -x c++ -p on tests/parse/*.ii (M0's C-like C++:
#                      extern "C", a tag as a type, a condition's declaration,
#                      f (), noexcept): the C it prints is tests/parse/NAME.expect
#   make hdr-check     M3's count: each of the std headers gdb includes
#                      (tests/hdr/NAME.cc, the header alone) through csema -T,
#                      each declaration at a namespace's scope ok or stop by its
#                      place; as tests/hdr/count.expect (make hdr-expect writes it)
#   make predef        predef-GTARGET.txt again: g++'s predefined macros of
#                      the set -x c++ CXXFLAGS, its include directories and
#                      its answers to what cpp --collect of those units asks
#                      (../glibc/predef.pl), until nothing is new
#
# gnu++17, not g++ 16's default gnu++20: gdb asks for C++17 only, and the
# libstdc++ headers of gnu++17 have no concepts, requires or <=>.
# The cross g++ is the flake's GXX* (nix develop): g++ of glibc's gcc 16.2
# derivations (GLIBC_CC*), with libstdc++, which the top `make gcroots` keeps;
# run it in `nix develop` (arm's ld is only there).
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
# glibc in ff that the route reads: GLIBC_FF, a snapshot (make glibc-ff-snapshot copies
# GLIBC_FROM's pages of the 4 targets there; to refresh it, move the old one away first), else GLIBC_FROM's own
GLIBC_FF ?=
GFF = $(if $(GLIBC_FF),$(GLIBC_FF)/$(GTARGET),$(GBF)/ff)
SYSLIB = $(patsubst %/,%,$(dir $(firstword $(wildcard $(SYSROOT)/usr/lib*/libc.a $(SYSROOT)/usr/lib*/*/libc.a))))

ROOTS := $(HOME)/.cache/ttp/gcroots
SFX := $(if $(filter-out riscv64,$(GTARGET)),_$(GTARGET))
GCC = $(or $(GLIBC_CC$(SFX)),$(realpath $(ROOTS)/GLIBC_CC$(SFX))/bin/$(TRIPLE)-gcc)
KHEADERS = $(or $(GLIBC_HEADERS$(SFX)),$(realpath $(ROOTS)/GLIBC_HEADERS$(SFX))/include)
TRIPLE_arm := armv7l-unknown-linux-gnueabihf
TRIPLE := $(or $(TRIPLE_$(GTARGET)),$(GTARGET)-unknown-linux-gnu)
GPP = $(or $(GXX$(SFX)),$(dir $(GCC))$(TRIPLE)-g++)
# g++'s own include directories (libstdc++'s, gcc's), then the sysroot's and the kernel's
GXXDIRS = $(shell $(GPP) -std=gnu++17 -x c++ -v -E /dev/null -o /dev/null 2>&1 | sed -n '/<\.\.\.> search starts/,/End of search/{/^ /p}' | grep -v sys-include)
CXXINC = -nostdinc $(GXXDIRS:%=-isystem %) -isystem $(SYSROOT)/usr/include -isystem $(KHEADERS)
CXXFLAGS := -std=gnu++17 -O2

SLOT := sh $(TOP)/src/compiler/gen/slot.sh
CAPKB_arm := 8000000
CAPKB := $(or $(CAPKB_$(GTARGET)),4000000)
RUN := $(SLOT) -v $(CAPKB)

CPRUN := $(if $(filter x86_64,$(shell uname -m)),,qemu-riscv64)
FFCPP ?= $(TOP)/build/compiler/tools/$(if $(CPRUN),riscv64,x86_64)/cpp
CPARSE ?= $(TOP)/build/compiler/tools/$(if $(CPRUN),riscv64,x86_64)/cparse
PREDEF := predef-$(GTARGET).txt
PPUNITS = $(TESTS) $(patsubst tests/%.cc,%,$(sort $(wildcard tests/pp/*.cc) $(wildcard tests/hdr/*.cc)))

TESTS := $(filter-out pp/% stop/% abi/% known/% hdr/%,$(patsubst tests/%.cc,%,$(sort $(wildcard tests/*/*.cc))))
expect = $(firstword $(wildcard tests/$(1).$(GTARGET).expect) tests/$(1).expect)

CSEMA ?= $(TOP)/build/compiler/tools/$(if $(CPRUN),riscv64,x86_64)/csema
# ttpc: boot's stage2 (riscv64's, under qemu on another machine), as tools are built
TTPC ?= $(TOP)/build/compiler/boot/stage2
TTPCJ ?= 4
TTPC_RUN = $(if $(filter riscv64,$(shell uname -m)),,qemu-riscv64) $(TTPC) -j$(TTPCJ) --target $(GTARGET)
SHARED := $(TOP)/src/compiler/shared.ff $(if $(filter x86_64,$(GTARGET)),$(TOP)/src/compiler/x86_64gnu.ff)
# what each output is made with, so that a new tool makes it again (a check is never green on old outputs): cpp for
# the .ii, csema and the pages it reads for the .ff, ttpc (the first file TTPC_RUN names, as given) and its pages for
# the programs
CPP_DEP = $(wildcard $(FFCPP))
CSEMA_DEP = $(wildcard $(CSEMA) $(TOP)/src/compiler/shared.ff $(GFF)/glibc/index.ff $(GFF)/glibc.statics)
TTPC_DEP = $(firstword $(wildcard $(TTPC_RUN))) $(SHARED)

all: ref-check
.NOTINTERMEDIATE: $(B)/%.ref $(B)/%.ref.out $(B)/%.ii $(B)/%.ff $(B)/%.prog $(B)/%.prog.out $(B)/%.oprog $(B)/%.oprog.out
.PHONY: glibc-ff-snapshot
# (a copy of GLIBC_FROM's glibc pages, so that another lane's rebuild of them never runs under a check;
# it stops where the snapshot of a target is there already)
glibc-ff-snapshot:
	@test -n "$(GLIBC_FF)" || { echo "glibc-ff-snapshot: set GLIBC_FF, the snapshot's folder"; exit 1; }
	@for t in $(TARGETS); do f=$(GLIBC_FROM)$$(test $$t = riscv64 || echo /$$t)/ff; \
	    test ! -e $(GLIBC_FF)/$$t || { echo "glibc-ff-snapshot: $(GLIBC_FF)/$$t is there: move it away to refresh it"; exit 1; }; \
	    test -f $$f/glibc/index.ff -a -f $$f/glibc.statics || { echo "glibc-ff-snapshot: no pages in $$f"; exit 1; }; \
	    mkdir -p $(GLIBC_FF)/$$t && cp -a $$f/glibc $$f/glibc.statics $(GLIBC_FF)/$$t/ && echo "glibc-ff-snapshot: $$t from $$f"; done
.PHONY: hdr-check hdr-expect
.PHONY: all ref-check all-ref-check expect cpp-check predef lex-check parse-check ff-check all-ff-check tree-check

# the route: cpp's .ii, csema -l (a .ii is C++) with glibc in ff (GLIBC_FROM's, only read: its
# folder linked as glibc beside the tree), ttpc, qemu: as its expect, as g++'s program is
$(B)/%.ii: tests/%.cc $(PREDEF) $(CPP_DEP)
	@mkdir -p $(dir $@)
	$(RUN) -t 300 $(CPRUN) $(FFCPP) --predef=$(PREDEF) $(CXXFLAGS) $(CXXINC) -E $< -o $@
# csema's roots: main, and for abi/main.ff the callees g++'s side calls (its asm names them, csema does not see it)
CSROOTS = main
$(B)/abi/main.ff: CSROOTS = main t_take t_keep t_give t_small t_sv t_pt t_many t_dval t_fder t_mkf t_nder
# a test of several units (the multi-unit tests of batch 4's item 1): tests/mN/NAME.cc the first, tests/mN/NAME/*.cc the
# others, in their order after it: csema reads them all into one page, g++ links them all
.SECONDEXPANSION:
XUNITS = $(sort $(wildcard tests/$(1)/*.cc))
# (their .ii through a variable: a % written in a pattern rule's prerequisites is the stem, also inside a patsubst)
XUNITII = $(patsubst tests/%.cc,$(B)/%.ii,$(call XUNITS,$(1)))
# the C++ runtime's RTTI (Q23c, rt/rtti-rt.cc, M4 reads libsupc++'s in its place): a unit of its own, which csema -R reads
# after the program's only where the program has a dynamic_cast or a typeid
$(B)/rtti-rt.ii: rt/rtti-rt.cc rt/dyncast.inc $(PREDEF) $(CPP_DEP)
	@mkdir -p $(dir $@)
	$(RUN) -t 300 $(CPRUN) $(FFCPP) --predef=$(PREDEF) $(CXXFLAGS) $(CXXINC) -E $< -o $@
$(B)/%.ff: $(B)/%.ii $$(call XUNITII,$$*) $(B)/rtti-rt.ii $(CSEMA_DEP)
	@test -n "$(GLIBC_SRC)" || { echo "ff-check: GLIBC_SRC is not set: run it in nix develop"; exit 1; }
	ln -sfn $(GFF)/glibc $(dir $@)glibc
	$(RUN) -v 9000000 -t 600 $(CPRUN) $(CSEMA) -l -t $(GTARGET) -s "$(GLIBC_SRC)" -S $(TOP)/src/compiler/shared.ff -P glibc \
	    -I $(GFF)/glibc/index.ff -J $(GFF)/glibc.statics -R $(B)/rtti-rt.ii $<=$(notdir $<) \
	    $(foreach u,$(call XUNITS,$*),$(patsubst tests/%.cc,$(B)/%.ii,$(u))=$(notdir $*).$(notdir $(u:.cc=.ii))) -- $(CSROOTS) > $@.txt 2> $@.err || { tail -5 $@.err; exit 1; }
	perl $(TOP)/src/compiler/gen/fftext.pl ff $@.txt > $@
$(B)/%.prog: $(B)/%.ff $(TTPC_DEP)
	$(RUN) -v 8000000 -t 1800 $(TTPC_RUN) $(SHARED) $< $@ > $@.lst
$(B)/%.oprog: $(B)/%.ff $(TTPC_DEP)
	$(RUN) -v 8000000 -t 1800 $(TTPC_RUN) -O $(SHARED) $< $@ > $@.lst
$(B)/%.prog.out: $(B)/%.prog
	@s=0; $(RUN) -t 60 qemu-$(GTARGET) $< > $@.tmp || s=$$?; echo "exit $$s" >> $@.tmp; mv $@.tmp $@
$(B)/%.oprog.out: $(B)/%.oprog
	@s=0; $(RUN) -t 60 qemu-$(GTARGET) $< > $@.tmp || s=$$?; echo "exit $$s" >> $@.tmp; mv $@.tmp $@
# (every test: M0's and M1's)
FFTESTS := $(TESTS)
# O=1: ttpc -O's programs
PS := $(if $(O),oprog,prog)
ff-check: $(FFTESTS:%=$(B)/%.$(PS).out)
	@bad=0; for t in $(FFTESTS); do \
	    e=$$(ls tests/$$t.$(GTARGET).expect 2> /dev/null || echo tests/$$t.expect); \
	    { tail -n 1 $(B)/$$t.$(PS).out; sed '$$d' $(B)/$$t.$(PS).out; } > $(B)/$$t.$(PS).got; \
	    if cmp -s $(B)/$$t.$(PS).got $$e; then echo "ff-check: $$t ($(GTARGET)$(if $(O), -O)): ttpc's program as g++'s, $$e"; \
	    else echo "ff-check: $$t ($(GTARGET)$(if $(O), -O)): ttpc's program is not $$e"; diff $(B)/$$t.$(PS).got $$e | head; bad=1; fi; \
	done; exit $$bad
# csema's tree of a test (tests/mN/NAME.tree, riscv64's): the C++ forms the user chose, as csema writes them
TREES := $(patsubst tests/%.tree,%,$(sort $(wildcard tests/*/*.tree)))
tree-check: $(TREES:%=$(B)/%.ff)
	@bad=0; for t in $(TREES); do \
	    if cmp -s $(B)/$$t.ff.txt tests/$$t.tree; then echo "tree-check: $$t: csema's tree as tests/$$t.tree"; \
	    else echo "tree-check: $$t: csema's tree is not tests/$$t.tree"; diff $(B)/$$t.ff.txt tests/$$t.tree | head; bad=1; fi; \
	done; exit $$bad
all-ff-check:
	@for t in $(TARGETS); do $(MAKE) --no-print-directory GTARGET=$$t ff-check || exit 1; done

parse-check:
	@mkdir -p $(BUILD)/parse; bad=0; for f in tests/parse/*.ii; do n=$$(basename $$f .ii); \
	    $(RUN) -t 60 $(CPRUN) $(CPARSE) -x c++ -p $$f > $(BUILD)/parse/$$n.c || bad=1; \
	    if cmp -s $(BUILD)/parse/$$n.c tests/parse/$$n.expect; then echo "parse-check: $$n: as $$n.expect"; \
	    else echo "parse-check: $$n: not its expect"; diff $(BUILD)/parse/$$n.c tests/parse/$$n.expect | head; bad=1; fi; \
	done; exit $$bad

lex-check:
	@mkdir -p $(BUILD)/lex; bad=0; for f in tests/lex/*.ii; do n=$$(basename $$f .ii); \
	    $(RUN) -t 60 $(CPRUN) $(CPARSE) -x c++ -t $$f > $(BUILD)/lex/$$n.tokens || bad=1; \
	    if cmp -s $(BUILD)/lex/$$n.tokens tests/lex/$$n.expect; then echo "lex-check: $$n: its tokens as $$n.expect"; \
	    else echo "lex-check: $$n: not its expect"; diff $(BUILD)/lex/$$n.tokens tests/lex/$$n.expect | head; bad=1; fi; \
	done; exit $$bad

$(B)/%.ref: tests/%.cc $$(call XUNITS,$$*)
	@test -d "$(SYSROOT)/usr/include" || { echo "cxx: no sysroot $(SYSROOT): set GLIBC_FROM to a ports glibc build"; exit 1; }
	@mkdir -p $(dir $@)
	$(RUN) -t 300 $(GPP) $(CXXFLAGS) $(CXXINC) -static -B$(SYSLIB)/ -L$(SYSLIB) $< $(call XUNITS,$*) -o $@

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

# cpp against g++ -E, the same options (each unit from here: the same names in the line markers)
cpp-check:
	@test -e $(PREDEF) || { echo "cpp-check: no $(PREDEF): make predef"; exit 1; }
	@mkdir -p $(B)/cpp; bad=0; for u in $(PPUNITS); do mkdir -p $(B)/cpp/$$(dirname $$u); \
	    $(RUN) -t 120 $(GPP) $(CXXFLAGS) $(CXXINC) -E tests/$$u.cc -o $(B)/cpp/$$u.gxx.ii || exit 1; \
	    $(RUN) -t 300 $(CPRUN) $(FFCPP) --predef=$(PREDEF) $(CXXFLAGS) $(CXXINC) -E tests/$$u.cc -o $(B)/cpp/$$u.ii.new 2> $(B)/cpp/$$u.err && mv $(B)/cpp/$$u.ii.new $(B)/cpp/$$u.ii || { echo "cpp-check: $$u: cpp stops"; head -3 $(B)/cpp/$$u.err; exit 1; }; \
	    if cmp -s $(B)/cpp/$$u.ii $(B)/cpp/$$u.gxx.ii; then echo "cpp-check: $$u ($(GTARGET)): g++ -E's"; \
	    else echo "cpp-check: $$u ($(GTARGET)): not g++ -E's"; head -3 $(B)/cpp/$$u.err; diff $(B)/cpp/$$u.ii $(B)/cpp/$$u.gxx.ii | head -8; bad=1; fi; \
	done; exit $$bad

predef:
	@set -e; d=$(B)/predef; rm -rf $$d; mkdir -p $$d; touch $$d/queries; \
	if test -e $(PREDEF); then sed -n 's/^has //p' $(PREDEF) | sed 's/ [0-9]*$$//' | sort -u > $$d/queries; fi; \
	for pass in 1 2 3 4 5; do \
	    perl ../glibc/predef.pl $(GPP) --queries $$d/queries --key "-x c++ $(CXXFLAGS)" > $$d/predef.txt; \
	    for u in $(PPUNITS); do $(RUN) -t 300 $(CPRUN) $(FFCPP) --collect --predef=$$d/predef.txt $(CXXFLAGS) $(CXXINC) -E tests/$$u.cc -o $$d/p.ii 2>&1 > /dev/null || true; done \
	        | sed -n 's/^cpp: query //p' | sort -u > $$d/all; \
	    comm -23 $$d/all $$d/queries > $$d/new; \
	    if test ! -s $$d/new; then break; fi; \
	    sort -u $$d/new $$d/queries > $$d/q; mv $$d/q $$d/queries; \
	    echo "predef: pass $$pass, $$(wc -l < $$d/new) questions without g++'s answer"; \
	done; \
	test ! -s $$d/new || { echo "predef: still questions after 5 passes"; exit 1; }; \
	cp $$d/predef.txt $(PREDEF); echo "predef: $(PREDEF)"


# M3 step 2's count: tests/hdr/NAME.cc, one of the std headers gdb includes alone in a unit, as cpp leaves it; csema -C
# reads each declaration at a namespace's scope alone (a stop skips it, the parser's state as before it) and writes its
# place (file and line), ok or stop. The places of all the units, each once (stop if it stops in any), are
# tests/hdr/count.expect: a template that parses today and stops fails it, and so does one that parses now and did not
# (then make hdr-expect writes it again). hdr-check on x86_64's headers
HDRS := $(patsubst tests/hdr/%.cc,%,$(sort $(wildcard tests/hdr/*.cc)))
hdr-check hdr-expect: $(PREDEF)
	@mkdir -p $(B)/hdr; bad=0; for h in $(HDRS); do \
	    $(RUN) -t 300 $(CPRUN) $(FFCPP) --predef=$(PREDEF) $(CXXFLAGS) $(CXXINC) -E tests/hdr/$$h.cc -o $(B)/hdr/$$h.ii || { echo "hdr-check: $$h: cpp stops"; bad=1; continue; }; \
	    $(RUN) -t 300 $(CPRUN) $(CSEMA) -C $(B)/hdr/$$h.ii > $(B)/hdr/$$h.t || { echo "hdr-check: $$h: csema -C stops"; bad=1; }; \
	done; \
	cat $(HDRS:%=$(B)/hdr/%.t) | sed -E 's#^([TD]) [^ ]*/include(-fixed)?/(c\+\+/[0-9.]+/)?#\1 #' \
	    | awk '{ k = $$1 " " $$2; if (!(k in s) || $$3 == "stop") s[k] = $$3 } END { for (k in s) print k, s[k] }' | LC_ALL=C sort > $(B)/hdr/count.txt; \
	awk '$$1 == "T" { t++; if ($$3 == "ok") o++ } $$1 == "D" { d++; if ($$3 == "ok") p++ } END { print "hdr-check: " o " of " t " templates parse, " p " of " d " other declarations" }' $(B)/hdr/count.txt; \
	if test $@ = hdr-expect; then cp $(B)/hdr/count.txt tests/hdr/count.expect; echo "hdr-check: tests/hdr/count.expect"; exit $$bad; fi; \
	if ! cmp -s $(B)/hdr/count.txt tests/hdr/count.expect; then echo "hdr-check: not as tests/hdr/count.expect (< it, > now):"; diff tests/hdr/count.expect $(B)/hdr/count.txt | grep '^[<>]' | head -20; bad=1; fi; \
	exit $$bad

# tests/stop/NAME.cc: C++ that g++ rejects (a call of a function = delete, a copy C++ deletes): csema must stop on it
# too, with the message its first line names (// stops: TEXT); g++ -fsyntax-only must refuse it. With other units,
# tests/stop/NAME/*.cc (csema reads them after NAME.cc): // stops, no link: TEXT, g++ links them and fails (an
# undefined reference); // stops, one definition: TEXT, C++'s one-definition rule broken, which g++ need not see
STOPS := $(patsubst tests/stop/%.cc,%,$(sort $(wildcard tests/stop/*.cc)))
stop-check: $(PREDEF) $(B)/rtti-rt.ii
	@test -n "$(GLIBC_SRC)" || { echo "stop-check: GLIBC_SRC is not set: run it in nix develop"; exit 1; }
	@mkdir -p $(B)/stop; ln -sfn $(GFF)/glibc $(B)/stop/glibc; bad=0; for t in $(STOPS); do m=$$(sed -n '1s|^// stops: ||p' tests/stop/$$t.cc); \
	    y=$$(sed -n '1s|^// stops, not yet: ||p' tests/stop/$$t.cc); w="g++ refuses it"; \
	    l=$$(sed -n '1s|^// stops, no link: ||p' tests/stop/$$t.cc); o=$$(sed -n '1s|^// stops, one definition: ||p' tests/stop/$$t.cc); \
	    x=$$(ls tests/stop/$$t/*.cc 2> /dev/null); a=; \
	    if test -n "$$l"; then m=$$l; w="g++ does not link it"; \
	      if $(RUN) -t 300 $(GPP) $(CXXFLAGS) $(CXXINC) -static -B$(SYSLIB)/ -L$(SYSLIB) tests/stop/$$t.cc $$x -o $(B)/stop/$$t.ref > $(B)/stop/$$t.gxx 2>&1; then echo "stop-check: $$t: g++ links it"; bad=1; continue; fi; \
	      grep -q "undefined reference" $(B)/stop/$$t.gxx || { echo "stop-check: $$t: g++ does not link it, but for another reason"; bad=1; continue; }; \
	    elif test -n "$$o"; then m=$$o; w="C++'s one-definition rule (g++ need not see it)"; \
	    elif test -n "$$y"; then m=$$y; w="g++ takes it, not yet"; \
	      $(RUN) -t 120 $(GPP) $(CXXFLAGS) $(CXXINC) -fsyntax-only tests/stop/$$t.cc > $(B)/stop/$$t.gxx 2>&1 || { echo "stop-check: $$t: g++ refuses it (a limit is C++ it takes)"; bad=1; continue; }; \
	    elif $(RUN) -t 120 $(GPP) $(CXXFLAGS) $(CXXINC) -fsyntax-only tests/stop/$$t.cc > $(B)/stop/$$t.gxx 2>&1; then echo "stop-check: $$t: g++ takes it"; bad=1; continue; fi; \
	    $(RUN) -t 300 $(CPRUN) $(FFCPP) --predef=$(PREDEF) $(CXXFLAGS) $(CXXINC) -E tests/stop/$$t.cc -o $(B)/stop/$$t.ii || { echo "stop-check: $$t: cpp stops"; bad=1; continue; }; \
	    for u in $$x; do mkdir -p $(B)/stop/$$t; b=$$(basename $$u .cc); \
	      $(RUN) -t 300 $(CPRUN) $(FFCPP) --predef=$(PREDEF) $(CXXFLAGS) $(CXXINC) -E $$u -o $(B)/stop/$$t/$$b.ii || { echo "stop-check: $$t: cpp stops on $$u"; bad=1; continue 2; }; \
	      a="$$a $(B)/stop/$$t/$$b.ii=$$t.$$b.ii"; done; \
	    if $(RUN) -v 9000000 -t 600 $(CPRUN) $(CSEMA) -l -t $(GTARGET) -s "$(GLIBC_SRC)" -S $(TOP)/src/compiler/shared.ff -P glibc \
	        -I $(GFF)/glibc/index.ff -J $(GFF)/glibc.statics -R $(B)/rtti-rt.ii $(B)/stop/$$t.ii=$$t.ii $$a -- main > $(B)/stop/$$t.ff.txt 2> $(B)/stop/$$t.err; then echo "stop-check: $$t: csema takes it"; bad=1; \
	    elif test -n "$$m" && grep -qF "$$m" $(B)/stop/$$t.err; then echo "stop-check: $$t: $$w, csema stops: $$m"; \
	    else echo "stop-check: $$t: csema stops, not with: $$m"; tail -2 $(B)/stop/$$t.err; bad=1; fi; \
	done; exit $$bad
.PHONY: stop-check

# The C++ ABI against g++ (tests/abi, Q8's step C): gxx.cc by g++ (gxx.sh: -S, s2ff, a page of asm) and main.cc
# by csema, built by ttpc into one program; they call each other with classes that are not trivially copyable by
# value (the Itanium C++ ABI: by the temporary's address, results in memory) and one that is (the C ABI), a callee
# of each side moving out of its parameter. Its output must be g++'s own program's (both sides by g++, -DABI_REF):
# tests/abi/abi.expect. abi-check for GTARGET (O=1: ttpc -O), all-abi-check on the four.
$(B)/abi/gxx.ff: tests/abi/gxx.cc tests/abi/abi.h tests/abi/members.h tests/abi/gxx.sh
	$(RUN) -t 600 sh tests/abi/gxx.sh $(GTARGET) $(GPP) $(B)/abi
$(B)/abi/abi.ref: tests/abi/main.cc tests/abi/gxx.cc tests/abi/abi.h tests/abi/members.h
	@mkdir -p $(dir $@)
	$(RUN) -t 300 $(GPP) $(CXXFLAGS) -DABI_REF $(CXXINC) -static -B$(SYSLIB)/ -L$(SYSLIB) tests/abi/main.cc tests/abi/gxx.cc -o $@
$(B)/abi/abi.prog: $(B)/abi/gxx.ff $(B)/abi/main.ff
	$(RUN) -v 8000000 -t 1800 $(TTPC_RUN) $(SHARED) $^ $@ > $@.lst
$(B)/abi/abi.oprog: $(B)/abi/gxx.ff $(B)/abi/main.ff
	$(RUN) -v 8000000 -t 1800 $(TTPC_RUN) -O $(SHARED) $^ $@ > $@.lst
abi-check: $(B)/abi/abi.ref.out $(B)/abi/abi.$(PS).out
	@bad=0; for w in ref $(PS); do { tail -n 1 $(B)/abi/abi.$$w.out; sed '$$d' $(B)/abi/abi.$$w.out; } > $(B)/abi/abi.$$w.got; \
	    if cmp -s $(B)/abi/abi.$$w.got tests/abi/abi.expect; then echo "abi-check: $$w ($(GTARGET)$(if $(O), -O)): as tests/abi/abi.expect"; \
	    else echo "abi-check: $$w ($(GTARGET)$(if $(O), -O)): not tests/abi/abi.expect"; diff $(B)/abi/abi.$$w.got tests/abi/abi.expect | head; bad=1; fi; \
	done; exit $$bad
all-abi-check:
	@for t in $(TARGETS); do for o in "" 1; do $(MAKE) --no-print-directory GTARGET=$$t O=$$o abi-check || exit 1; done; done
.PHONY: abi-check all-abi-check

# glibc in ff: glibc's own C, the part a program reaches, translated into
# ttpc's C layer (see ~/.claude/plans/how-to-incorporate-the-wild-rocket.md
# and src/compiler/NEXT.md).
#
# This first step builds the reference glibc once, from the source flake.nix
# pins (GLIBC_SRC, upstream glibc-2.44) for riscv64 Linux, with the cross
# gcc unwrapped (GLIBC_CC) and the kernel's headers (GLIBC_HEADERS), all set
# by `nix develop`. build.log keeps the command that compiled each object:
# run again with -E it gives that object's .i, the C exactly as this
# configuration compiles it, which the translator reads (-save-temps would
# do it in the build, but the static and shared compiles of one source
# would share their temporaries). libc.a and crt1.o are for building the
# same programs with gcc, to compare with.
#
#   make glibc-ref     configure and build  -> ~/.cache/ttp/glibc-gcc16/obj
#
# The folder is named for the compiler: build.log holds its store path,
# which mki.pl runs again, so a build lives only as long as that gcc. The
# flake pins gcc 16 (gcc16, not nixpkgs' default gcc), and glibc-ref makes
# the build's own nix gc roots for its compiler, the kernel's headers and
# the source (BUILD/gcroots). When the flake moves to another gcc, the
# reference is built again in a folder of its name (and mki.pl says so
# when build.log's compiler is gone). ~/.cache/ttp/glibc is the build of
# gcc 15.2 (2026-10-16), whose compiler nix gc took.
#
# The same for aarch64 and x86_64 with GTARGET (below), each in a folder of
# its name: so far their long double (milestone ldouble), glibc's soft-fp
# from their own build, as gcc's programs there take it from libgcc:
#
#   make GTARGET=aarch64 glibc-ref ldouble-check
#
# Not under build/ like the rest: this repository lives in Dropbox, which
# renames files whose names differ only in case, and glibc makes stamp.os
# next to stamp.oS (and .os next to .oS objects). Its build is also large
# (some 300 MB) and nothing to sync.

# GTARGET: the target glibc is built and translated for, riscv64 (the
# default) or aarch64 and x86_64, whose long double needs glibc's soft-fp
# of their own (milestone ldouble). The other targets build next to
# riscv64's, in a folder of their name.
GTARGET ?= riscv64
# The builtins written by hand (builtins.ff.txt), as x86_64 has them where
# long double is the x87's (x87builtins.pl: binary128's are float128's)
X87B := $(if $(filter x86_64,$(GTARGET)),x87builtins.pl)
# and as arm has them, where builtins-arm.ff.txt has its own of a name
# (armbuiltins.pl: the ckd_ builtins of a long, an int there, not in an i128)
ARMB := $(if $(filter arm,$(GTARGET)),armbuiltins.pl)
BUILTINS = $(if $(X87B),perl x87builtins.pl builtins.ff.txt,$(if $(ARMB),perl armbuiltins.pl builtins.ff.txt builtins-arm.ff.txt,cat builtins.ff.txt))
# libatomic's functions: the target's real ones where it has them (mkatomics.pl)
ATOMICS = $(firstword $(wildcard atomics-$(GTARGET).ff.txt) atomics.ff.txt)
# arm is 32-bit armv7-a with hard-float EABI: gcc's triple and clang's
# target say so (clang's arm-linux-gnu alone would be soft-float armv4t)
TRIPLE_arm := armv7l-unknown-linux-gnueabihf
TRIPLE := $(or $(TRIPLE_$(GTARGET)),$(GTARGET)-unknown-linux-gnu)
CTARGET_arm := armv7a-linux-gnueabihf -mfloat-abi=hard -mfpu=vfpv3-d16
CTARGET := $(or $(CTARGET_$(GTARGET)),$(GTARGET)-linux-gnu)
BUILD ?= $(HOME)/.cache/ttp/glibc-gcc16$(if $(filter-out riscv64,$(GTARGET)),/$(GTARGET))
OBJ := $(BUILD)/obj
# The shared reference is built by glibc-ref alone and then only read: any
# other goal in it needs a BUILD of its own, so no check writes there (a
# libgcc-ref without BUILD= once left an ff/ folder in it)
REFROOT := $(HOME)/.cache/ttp/glibc-gcc16
ifneq ($(filter $(REFROOT) $(REFROOT)/%,$(abspath $(BUILD))),)
ifneq ($(filter-out glibc-ref build-gcroots,$(or $(MAKECMDGOALS),all)),)
$(error BUILD is the shared reference $(BUILD): only glibc-ref builds there; give the rest a folder of its own, BUILD=...)
endif
endif
# a make that calls itself without end stops here (MAKELEVEL counts the
# makes above this one; glibc's own, deeper, never read this file)
ifneq ($(filter-out 0 1 2 3 4 5 6 7 8,$(or $(MAKELEVEL),0)),)
$(error make nested $(MAKELEVEL) deep: does a rule call make without end?)
endif
# glibc builds at most 4 at once: with the slots, nproc (12) per build froze
# the machine once (2026-10-20); the cgroup caps in slot.sh bound the rest
JOBS ?= 4

GLIBC_SRC ?= $(error GLIBC_SRC is not set: run this in `nix develop`)
GLIBC_HEADERS ?= $(error GLIBC_HEADERS is not set: run this in `nix develop`)
GLIBC_CC ?= $(error GLIBC_CC is not set: run this in `nix develop`)
ifneq ($(GTARGET),riscv64)
GLIBC_HEADERS := $(GLIBC_HEADERS_$(GTARGET))
GLIBC_CC := $(GLIBC_CC_$(GTARGET))
LIBGCC_HEADERS := $(LIBGCC_HEADERS_$(GTARGET))
endif

# The target's binutils have its triple in their names, except where the
# target is the host's own (x86_64 here): there they have none.
XPRE := $(if $(shell command -v $(TRIPLE)-objdump),$(TRIPLE)-)

# The Nix ld-wrapper's hardening flags have no place in a libc's own build.
export NIX_HARDENING_ENABLE :=

# The binutils of the target, by name: the dev shell sets AR, NM, OBJCOPY,
# ... to the host's, which configure would take.
TOOLS := $(foreach t,AR:ar NM:nm OBJCOPY:objcopy OBJDUMP:objdump READELF:readelf RANLIB:ranlib STRIP:strip GPROF:gprof LD:ld,$(word 1,$(subst :, ,$(t)))=$(XPRE)$(word 2,$(subst :, ,$(t))))

.PHONY: glibc-ref build-gcroots clean

# A step that fails leaves nothing behind that make would take as made.
# The intermediates of the pattern rules (a unit's .i, .json, .s ...) are
# kept by .NOTINTERMEDIATE, not .PRECIOUS: a precious target is never
# deleted, so a make stopped mid-rule left a half-written one (2026-11-13:
# glibc/arm/i/misc/tsearch.json of 0 bytes, taken as up to date, and every
# arm round trip failed); a not-intermediate one is kept after a run and
# deleted on an error or a signal like any other target (GNU make 4.4).
.DELETE_ON_ERROR:

glibc-ref: $(OBJ)/libc.a build-gcroots

# The build's own nix gc roots, BUILD/gcroots/{CC,HEADERS,SRC}: what its
# build.log names by store path, alive as long as the build is (also for an
# obj/ linked from another build of the same compiler).
build-gcroots:
	mkdir -p $(BUILD)/gcroots
	for p in CC:$(GLIBC_CC) HEADERS:$(GLIBC_HEADERS) SRC:$(GLIBC_SRC); do \
	    nix build --out-link $(BUILD)/gcroots/$${p%%:*} $$(echo $${p#*:} | cut -d/ -f1-4) || exit 1; \
	done

$(OBJ)/config.status:
	mkdir -p $(OBJ)
	cd $(OBJ) && $(GLIBC_SRC)/configure \
	    --host=$(TRIPLE) --prefix=/usr \
	    --with-headers=$(GLIBC_HEADERS) \
	    --disable-werror --disable-nscd --disable-timezone-tools \
	    CC="$(GLIBC_CC)" CXX= $(TOOLS) > configure.log 2>&1 \
	    || { tail -30 configure.log; exit 1; }

# refguard (2026-11-20): make never works in a shared reference, nor
# through a link, unless TTP_REF_WRITE=1 asks for it. It sits on the line of
# $(MAKE) itself, because make runs that line even under -n: on 2026-11-20
# two lanes' make -n through obj links rewrote glibc-gcc16/obj's configure
# files and build.log, and a third lane's make then rebuilt there.
REFROOTS := $(HOME)/.cache/ttp/glibc-gcc16 $(HOME)/.cache/ttp/glibc $(HOME)/.cache/ttp/libgcc-gcc16
refguard = d=$$(readlink -f $(1)); for r in $(REFROOTS); do case "$$d/" in "$$r"/*) test -n "$(TTP_REF_WRITE)" \
	|| { echo "glibc: $(1) is in the shared reference $$r: not remade from here (TTP_REF_WRITE=1 rebuilds it on purpose)" >&2; exit 1; };; esac; done; \
	test ! -L $(1) || test -n "$(TTP_REF_WRITE)" || { echo "glibc: $(1) is a link (to $$d): not remade through it" >&2; exit 1; };
$(OBJ)/libc.a: $(OBJ)/config.status
	$(call refguard,$(OBJ)) $(MAKE) -C $(OBJ) -j$(JOBS) > $(OBJ)/build.log 2>&1 \
	    || { tail -40 $(OBJ)/build.log; exit 1; }
	@echo "glibc-ref: $(OBJ)/libc.a, each object's command in $(OBJ)/build.log"

clean:
	rm -rf $(BUILD)

# ---- glibc in ff, step by step ----------------------------------------------
# An object's .i (mki.pl), its AST (clang with clang-prelude.h, which gives
# clang the _FloatN types and builtins gcc has, and -fgnu89-inline as
# glibc's build has it), and from the ASTs of the
# objects a milestone needs, the ff of what its roots reach (csema -l, the C
# layer's translator in ff; until 2026-11-06 c2ff.pl, now frozen: see
# c2ff-crosscheck). Every step runs under a memory cap and a timeout: an
# unbounded run of c2ff once took the machine down.
I := $(BUILD)/i
FF := $(BUILD)/ff
# The translator, csema -l (../compiler/tools/csema.ff, its library csem.ff
# and c.ff, the C parser): this machine's build of the compiler's tools
# (make -C ../compiler ../../build/compiler/tools/x86_64/csema, as
# ports-check's tools step; make compiler-check makes them all). It reads
# each unit's .i itself (no AST, no pass): the units of a page, its roots,
# the files' headers from GLIBC_SRC and LIBGCC_SRC. A milestone takes 15
# to 25 s and 4 to 6 GB; arm's gccrt and libgcc (fixed-bit.c's thousand
# units, each with its headers) 8 GB and more, their heap in a file
# (CSHEAP_<target>_<page>: GB of address space, -M), as all of glibc's.
CPTOOLS ?= ../../build/compiler/tools/$(if $(filter x86_64,$(shell uname -m)),x86_64,riscv64)
CPRUN := $(if $(filter x86_64,$(shell uname -m)),,qemu-riscv64)
CSEMA := $(CPTOOLS)/csema
# the C preprocessor in ff (../compiler/tools/cpp.ff, made as csema), and gcc's
# predefined macros and answers it takes (make predef; see cpp-check below)
CPP := $(CPTOOLS)/cpp
PREDEF := predef-$(GTARGET).txt
# mki.pl and ../libgcc/mki.pl in ff (../compiler/tools/mki.ff, made as
# csema; mki-crosscheck compares it with them): an object's command from
# the reference build's log, again with -E or cpp. MKID is its --dry, in
# make's own lists: it stops when mki is not made yet (an empty list
# would make a check pass on nothing)
MKIT := $(CPTOOLS)/mki
MKI = $(CPRUN) $(abspath $(MKIT))
MKID = $(if $(wildcard $(MKIT)),$(MKI) --dry,$(error $(MKIT) is not made: make -C ../compiler BUILD=... its tools/<host>/mki first (ports-check's tools step makes it)))
# gen/fftext.pl and licenses.pl in ff (../compiler/tools/fftext.ff and
# licenses.ff, made as csema): each page's .ff from its text, and the
# licenses' checks; fftext-crosscheck compares them with the Perl
FFTEXTT := $(CPTOOLS)/fftext
FFTEXT = $(CPRUN) $(abspath $(FFTEXTT))
LICENSEST := $(CPTOOLS)/licenses
# gen/ffsplit.pl in ff (../compiler/tools/ffsplit.ff, made as csema): a
# milestone's tree as a folder a program includes lazily; ffsplit-crosscheck
# compares it with the Perl, which stays its twin. Two seconds and 40 MB
# where the Perl took a minute and 1 GB (stdio's tree), so it takes no slot
FFSPLITT := $(CPTOOLS)/ffsplit
FFSPLIT = $(CPRUN) $(abspath $(FFSPLITT))
FFSPLIT_PL := perl ../compiler/gen/ffsplit.pl
# gen/headers.pl in ff (../compiler/tools/headers.ff, made as csema): a
# round trip's license headers against glibc's source; headers-crosscheck
# compares it with the Perl, its twin. As fast as the Perl (0.7 s a
# milestone), 50 MB: no slot either
HEADERST := $(CPTOOLS)/headers
HEADERS = $(CPRUN) $(abspath $(HEADERST))
HEADERS_PL := perl ../compiler/gen/headers.pl
# gen/ff2c.pl in ff (../compiler/tools/ff2c.ff, made as csema; its shared
# page --shared, the Perl's beside it): a round trip's C from a tree;
# ff2c-crosscheck compares it with the Perl, its twin. 2.2 s and 400 MB
# where the Perl took 5-10 s and 250 MB (stdio's tree): no slot
FF2CT := $(CPTOOLS)/ff2c
FF2C = $(CPRUN) $(abspath $(FF2CT)) --shared $(abspath ../compiler/shared.ff)
FF2C_PL := perl ../compiler/gen/ff2c.pl
# roundtrip.pl in ff (../compiler/tools/roundtrip.ff, made as csema): a
# round trip, glibc in ff against the C it was made of, through the units'
# caches roundtrip.pl makes (their stamp: roundtrip.pl's bytes, FFold.pm's
# and the target); roundtrip-crosscheck holds it against the Perl, its twin,
# and each part (roundtrip.pl --parts) on every unit cache. A milestone in
# 1 to 2 GB, as the Perl
ROUNDTRIPT := $(CPTOOLS)/roundtrip
ROUNDTRIP = $(CPRUN) $(abspath $(ROUNDTRIPT))
ROUNDTRIP_PL := perl roundtrip.pl
# tests.pl in ff (../compiler/tools/tests.ff, made as csema): glibc's own
# tests of an area (tests-ref: mk, why, locales, run, table);
# tests-crosscheck holds it against the Perl, its twin
TESTST := $(CPTOOLS)/tests
TESTS_FF = $(CPRUN) $(abspath $(TESTST))
TESTS_PL := perl tests.pl
CSFLAGS = -t $(GTARGET) -s "$(GLIBC_SRC)" -g "$(LIBGCC_SRC)" -S ../compiler/shared.ff
CSHEAP_arm_gccrt := 64
CSHEAP_arm_libgcc := 64
CSHEAP_glibc := 64
csheap = $(or $(CSHEAP_$(GTARGET)_$(1)),$(CSHEAP_$(1)))
# (slot.sh -v: the address space; with the heap in a file it is the file's:
# all of glibc on x86_64 measured VmPeak 67.1 GB, the 64 GB heap and 3 GB
# more, its RSS 8.1 GB, 2026-11-22: 72 GB, not 70)
csmem = -v $(if $(call csheap,$(1)),72000000,9000000)
cstrans = $(CPRUN) $(CSEMA) -l $(CSFLAGS) $(if $(call csheap,$(1)),-M $(FF)/$(1).heap $(call csheap,$(1)))
# A csema with a heap: 3600 s (cstime; arm's libgcc and gccrt, each a minute
# of CPU, went past libgcc's 900 s twice on 2027-01-01: both at once, each
# with its 64 GB heap file, they waited on the disk), and one at a time
# where CSHEAPLOCK names a lock (cslock: ports-check gives its own,
# CHECKLOG/csheap.lock, so that the heaps of gccrt-arm, libgcc-arm and
# whole-<t> are never written at once); the wait for the lock comes before
# the slot and its time limit
cstime = $(if $(call csheap,$(1)),3600,$(2))
cslock = $(if $(and $(CSHEAPLOCK),$(call csheap,$(1))),flock $(CSHEAPLOCK))
# (a unit as csema reads it: x86_64's of gcc's SSE4.2 intrinsics through
# clang's copy, CLANGVEC below, as clang reads it)
csread = $(if $(filter $(1),$(CLANGVEC)),$(I)/$(1).vec.i=)$(I)/$(1).i
csflags = $(foreach z,$(call with_start,ZEROS,$(1)),-Z $(z)) $(foreach w,$(call with_start,WEAKS,$(1)),-W $(w)) $(if $(filter --keep-going,$(C2FFFLAGS_$(1))),-k)
csdeps = $(1:%=$(I)/%.i) $(addprefix $(I)/,$(addsuffix .vec.i,$(filter $(1),$(CLANGVEC))))
# (it is made by make -C ../compiler, never here: four targets' makes at once)
$(CSEMA) $(CPP) $(MKIT) $(FFTEXTT) $(LICENSEST) $(TESTST):
	@echo "$@ is not made: make -C ../compiler $(abspath $@) first (ports-check's tools step does)"; exit 1
C2FF_CLANG ?= $(error C2FF_CLANG is not set: run this in `nix develop`)
# ttpc: on an x86_64 machine its own build for x86_64 (make bootstraps makes
# it), which runs natively (stdlib-prog: 1.6 s, against 6.1 s for riscv64's
# under qemu); elsewhere riscv64's under qemu. Both make the same bytes.
# The checks run in parallel: make -j. Each compile's second pass runs on
# TTPCJ processes (ttpc -j, the bytes of one; TTPCJ=1 turns it off), all
# in the slot of that compile.
TTPCJ ?= 4
ifeq ($(shell uname -m),x86_64)
TTPC ?= ../../build/compiler/x86_64/stage2
TTPC_RUN = $(TTPC) -j$(TTPCJ) --target $(GTARGET)
else
TTPC ?= ../../build/compiler/boot/stage2
TTPC_RUN = qemu-riscv64 $(TTPC) -j$(TTPCJ) --target $(GTARGET)
endif
# (and on x86_64 the forms GNU as picks, for glibc's asm: x86_64gnu.ff)
SHARED := ../compiler/shared.ff $(if $(filter x86_64,$(GTARGET)),../compiler/x86_64gnu.ff)
# What ttpc makes depends on ttpc and all of SHARED (the macros of each C
# word are there: a change of macros/<target>.ff.txt and make refresh, with
# no new ttpc, makes each program again). What csema -l makes depends on
# csema and on what it reads of SHARED (its type words, registers and
# instruction forms: csview.pl), CSVIEW, which is written only when that
# changes: a change of the macros alone does not translate glibc again.
# (Older than SHARED, it is looked at again by each make, half a second. A
# BUILD's first one is dated 1970: what csema made there before stays; the
# makes of a ports-check write it at once, each through a file of its own.
# It is made even by make -n (+), which then shows what a make would do.)
CSVIEW = $(FF)/shared.csview
$(FF)/shared.csview: $(SHARED) csview.pl
	+@mkdir -p $(FF)
	+@t=$@.$$$$; perl csview.pl $(SHARED) > $$t || exit 1; \
	if ! test -e $@; then touch -d @0 $$t && mv $$t $@; elif cmp -s $$t $@; then rm -f $$t; else mv $$t $@; fi

# Per target: the CPUs a check runs on (riscv64 with V and without), and
# the flags of a test program (gcc's defaults: x86_64's long double is the
# x87's, as ttpc's there, gen/patches/x87.pl).
comma := ,
CPUS_riscv64 := rv64 rv64,v=false
# aarch64: SVE and MOPS (max), the same without SVE, none of them
# (cortex-a57), and SVE at 512 and 256 bits (a64fx, neoverse-v1), whose
# ifuncs pick glibc's other string asm (memcpy_a64fx, memcpy_sve ...)
CPUS_aarch64 := max max,sve=off cortex-a57 a64fx neoverse-v1
# x86_64: AVX2 (max), SSE4.2 and no AVX (Nehalem), SSE2 alone (qemu64),
# whose ifuncs pick glibc's avx2, sse4_2 and sse2 asm (qemu's TCG has no
# AVX-512: the evex asm is checked by asm-check alone)
CPUS_x86_64 := max Nehalem qemu64
# arm: armv7-a with NEON and VFPv4 at their newest (max) and a Cortex-A15
CPUS_arm := max cortex-a15
CPUS := $(CPUS_$(GTARGET))
# (arm's gccrt: fixed point, which clang reads with this)
PROGCLANG_arm := -ffixed-point
PROGFLAGS := $(PROGFLAGS_$(GTARGET))
# Every heavy step (mki.pl, clang, c2ff, gcc, ttpc, qemu) runs as RUN -t
# SECONDS command: in one of the machine's shared slots (slot.sh), under a
# memory cap and a timeout. A make run in a slot already (TTP_SLOT set) takes
# no second one; one outside them (make -j) runs a step wherever a slot is
# free, so as many at once as there are free slots.
# qemu-arm reserves the 32-bit address space (guest_base): 8 GB there
CAPKB_arm := 8000000
CAPKB := $(or $(CAPKB_$(GTARGET)),4000000)
RUN := sh ../compiler/gen/slot.sh -v $(CAPKB)
# (a thousand small runs, each a tiny unit of arm's fixed-bit.c: in no slot, as asm-check's)
RUNN := sh ../compiler/gen/slot.sh -n -v $(CAPKB)

# M1, string: strlen, memcpy, memset, strcmp and strchr, each its ifunc, its
# generic C and its asm (vector; memcpy also for fast misaligned access),
# and glibc's __riscv_hwprobe (which the init routine hands the resolvers,
# as glibc's own startup does)
M1 := strlen memcpy memset strcmp strchr
OBJS_string := $(foreach f,$(M1),string/$(f) string/$(f)-generic) string/wordcopy string/strchrnul misc/hwprobe elf/dl-support
# (strcpy-vector: strcpy, reached from __dcigettext and dlinfo, has its ifunc on the page: its resolver takes
# &__strcpy_vector, which was an address of nothing before ttpc stopped at it, unknown name)
ASMS_string := $(M1:%=string/%-vector) string/memcpy_noalignment string/strcpy-vector
ROOTS_string := $(M1) $(ROOTS_string_$(GTARGET))
ROOTS_string_riscv64 := __riscv_hwprobe

# M2, stdlib: atoi, strtol and abs, with M1. strtol takes the locale (the C
# locale's tables, reached through the thread's locale pointer), errno, the
# grouping check and memcmp. qsort waits for malloc (M3): it reaches it.
M2 := atoi strtol abs
OBJS_stdlib := $(OBJS_string) $(M2:%=stdlib/%) stdlib/strtol_l stdlib/grouping csu/errno ctype/ctype_l \
	locale/C-ctype locale/C_name locale/global-locale locale/xlocale string/memcmp string/memcmp-generic \
	wcsmbs/wcsmbsload iconv/gconv_simple iconv/gconv_trans csu/libc-start assert/__libc_assert_fail \
	stdio-common/_fitoa_word libio/libc_fatal stdio-common/itoa-digits stdio-common/itoa-udigits \
	misc/mmap64 misc/setvmaname stdlib/abort string/mempcpy locale/lc-ctype \
	posix/_exit signal/libc_sigaction nptl/pthread_kill nptl/pthread_rwlock_wrlock signal/raise elf/dl-tunables nptl/pthread_self nptl/futex-internal nptl/lowlevellock nptl/cancellation $(EXTRA_C)
ASMS_stdlib := $(ASMS_string) string/memcmp-vector misc/munmap csu/sysdep posix/getpid misc/gettid nptl/syscall_cancel $(EXTRA_ASM)
ROOTS_stdlib := $(ROOTS_string) $(M2)

# long double, through glibc's soft-fp (on riscv64 libgcc's, the same code;
# glibc's build does not make it, mki.pl preprocesses it as libm's soft-fp
# code is): the functions ttpc's C layer calls for it, which c2ff also
# reaches from the long double in the C it translates. Its own milestone:
# progs/ldouble.c needs nothing else of glibc.
SOFTFP := addtf3 subtf3 multf3 divtf3 eqtf2 getf2 letf2 negtf2 floatditf floatunditf fixtfdi fixunstfdi \
	extendsftf2 extenddftf2 trunctfsf2 trunctfdf2
# x86_64's soft-fp raises its exceptions through a function of libm's; its
# long double is the x87's, whose arithmetic is ttpc's own, the soft-fp
# there for float128 (_Float128), and from it to long double __trunctfxf2
# (and libm's complex float128 of its parts, whose round trip says c2ff and ff2c agree on the type)
OBJS_ldouble_x86_64 := math/sfp-exceptions soft-fp/trunctfxf2 math/conjf128 math/cimagf128 math/crealf128 math/s_cprojf128
# (arm's long double is double, by its EABI: no soft-fp)
OBJS_ldouble := $(if $(filter arm,$(GTARGET)),,$(SOFTFP:%=soft-fp/%)) $(OBJS_ldouble_$(GTARGET))
ASMS_ldouble :=
ROOTS_ldouble_x86_64 := __trunctfxf2 __conjf128 __cimagf128 __crealf128 __cprojf128
ROOTS_ldouble := __addtf3 __subtf3 __multf3 __divtf3 __eqtf2 __netf2 __getf2 __gttf2 __letf2 __lttf2 __negtf2 \
	__floatditf __floatunditf __fixtfdi __fixunstfdi __extendsftf2 __extenddftf2 __trunctfsf2 __trunctfdf2 $(ROOTS_ldouble_$(GTARGET))

# M3, malloc: malloc, free, realloc and calloc, with M2, and qsort, which
# was waiting for them.
M3 := malloc free realloc calloc qsort
OBJS_malloc := $(OBJS_stdlib) malloc/malloc stdlib/qsort \
	io/close_nocancel_nostatus misc/getsysstats elf/enbl-secure misc/mremap io/open64_nocancel nptl/cleanup_compat \
	io/read_nocancel misc/sbrk misc/brk stdlib/strtoul stdlib/strtoul_l posix/sched_cpucount \
	string/memchr string/memchr-generic string/memmove string/memmove-generic string/strncmp string/strncmp-generic \
	elf/libc_early_init time/clock_gettime ctype/ctype-info nptl/vars csu/libc-tls misc/hugepages stdlib/getrandom \
	resource/getrlimit64 misc/single_threaded nptl/pthread_mutex_conf io/close_nocancel dirent/getdents64 nptl/nptl-stack \
	io/pread64_nocancel posix/sysconf misc/getauxval posix/get_child_max misc/getclktck misc/getdtsz misc/getpagesize \
	string/strrchr string/strrchr-generic string/strstr string/strnlen string/memrchr
ASMS_malloc := $(ASMS_stdlib) misc/madvise misc/mprotect misc/sysinfo string/memchr-vector string/memmove-vector \
	string/strncmp-vector string/strrchr-vector
ROOTS_malloc := $(ROOTS_stdlib) $(M3) __libc_early_init

# M4, stdio: printf without floats, puts and putchar, with M3, on stdout;
# exit (main ()) flushes it, as C's startup does.
M4 := printf puts putchar exit
OBJS_stdio := $(OBJS_malloc) $(OBJS_ldouble) stdio-common/printf libio/ioputs libio/putchar stdlib/exit \
	libio/iofwide libio/vtables libio/genops libio/putc libio/stdio stdio-common/vfprintf-internal \
	stdio-common/printf_buffer_to_file libio/stdfiles stdio-common/funlockfile nptl/libc-cleanup iconv/gconv_db \
	stdio-common/errname stdio-common/grouping_iterator libio/fileops libio/strops libio/wgenops \
	locale/lc-numeric stdio-common/printf-parsemb stdio-common/reg-printf stdio-common/printf_buffer_done \
	stdio-common/printf_buffer_pad_1 stdio-common/printf_buffer_putc_1 stdio-common/printf_buffer_write \
	stdio-common/printf_fphex stdio-common/printf_fp stdio-common/printf_function_invoke \
	stdio-common/reg-modifier stdio-common/reg-type debug/readonly-area string/_strerror \
	stdio-common/translated_number_width wcsmbs/wcrtomb wcsmbs/wcsrtombs intl/dcgettext elf/dl-readonly-area \
	stdio-common/errlist locale/SYS_libc stdio-common/printf_buffer_flush debug/readonly-area-fallback \
	stdio-common/snprintf debug/chk_fail intl/dcigettext elf/dl-find_object libio/iogetdelim libio/iofclose \
	libio/iofopen stdio-common/printf_buffer_puts_1 libio/vsnprintf wcsmbs/wcslen wcsmbs/wcsnlen \
	stdio-common/asprintf locale/localename elf/dl-addr-obj debug/fortify_fail stdlib/fpioconst io/fstat64 \
	iconv/gconv iconv/gconv_charset iconv/gconv_conf iconv/gconv_cache iconv/gconv_open iconv/gconv_dl io/getcwd \
	stdlib/getenv nss/hash-string libio/wfileops nptl/alloca_cutoff malloc/scratch_buffer_grow_preserve \
	malloc/scratch_buffer_set_array_size locale/setlocale io/lseek64 stdlib/cmp stdlib/divrem stdlib/dbl2mpn \
	stdlib/ldbl2mpn stdlib/lshift stdlib/mul stdlib/mul_1 stdlib/rshift intl/finddomain intl/loadmsgcat \
	stdio-common/printf_buffer_as_file nptl/pthread_rwlock_rdlock nptl/pthread_rwlock_unlock io/read \
	string/stpcpy string/strcpy string/strcspn string/strdup misc/tsearch wcsmbs/wmemchr wcsmbs/wmemcpy \
	wcsmbs/wmemmove wcsmbs/wmempcpy stdio-common/wprintf_buffer_putc_1 io/write io/write_nocancel stdlib/addmul_1 \
	stdlib/add_n stdlib/mul_n intl/localealias intl/explodename intl/l10nflist dirent/closedir posix/environ \
	stdlib/cxa_atexit dirent/fdopendir libio/iofgets_u io/fstatat64 iconv/gconv_builtin intl/plural-exp \
	elf/dl-libc io/lstat64 stdlib/submul_1 stdlib/sub_n io/open64 io/openat64 dirent/opendir nptl/pthread_once \
	nptl/pthread_rwlock_init dirent/readdir64 dirent/rewinddir io/stat64 string/strcasecmp_l \
	string/strcpy-generic string/strtok_r libio/vasprintf stdio-common/wprintf_buffer_flush io/fcntl_nocancel \
	intl/plural libio/iogetline elf/dl-catch elf/dl-close elf/dl-exception elf/dl-lookup elf/dl-open \
	csu/init-first string/strspn stdio-common/wprintf_buffer_to_file nptl/pthread_mutex_lock \
	nptl/pthread_mutex_unlock elf/dl-call_fini elf/dl-debug elf/dl-printf elf/dl-load elf/dl-scope \
	elf/dl-sort-maps elf/dl-thread_gscope_wait elf/dl-debug_state elf/dl-misc misc/init-misc nptl/tpp \
	elf/dl-object elf/dl-tls elf/dl-call-libc-early-init elf/dl-origin elf/dl-version elf/dl-init elf/dl-cache \
	elf/dl-deps elf/dl-reloc elf/dl-lookup-direct elf/dl-execstack elf/dl-scratch-buffer elf/dl-setup_hash \
	elf/dl-map-segment-align misc/fd_to_filename string/strsep stdio-common/errlist-data elf/rtld_static_init \
	dlfcn/dladdr dlfcn/dladdr1 dlfcn/dlclose dlfcn/dlerror dlfcn/dlinfo dlfcn/dlmopen dlfcn/dlsym dlfcn/dlvsym \
	elf/dl-addr elf/dl-sym dlfcn/libc_dlerror_result elf/dl-runtime setjmp/sigjmp signal/sigprocmask nptl/pthread_sigmask \
	dlfcn/dlopen libio/filedoalloc libio/wfiledoalloc locale/C-address locale/C-collate locale/C-identification locale/C-measurement locale/C-messages locale/C-monetary locale/C-name locale/C-numeric locale/C-paper locale/C-telephone locale/C-time termios/isatty_nostatus
ASMS_stdio := $(ASMS_malloc) setjmp/setjmp setjmp/__longjmp posix/sched_getp posix/sched_primax posix/sched_primin posix/sched_gets posix/sched_sets elf/dl-trampoline
ROOTS_stdio := $(ROOTS_malloc) $(M4)
# objects glibc's asm only reserves, zeroed in .bss, that C reaches: c2ff --zero
# makes each a global of the type C declares (elf/dl-debug-symbols.S)
ZEROS_stdio := _r_debug_extended
# names nothing defines for a static program, weak (address 0) by c2ff --weak:
# the linker's bounds of .init_array and .preinit_array, which a ttpc program
# has none of (so they are empty), and dl-trampoline's _dl_runtime_profile,
# which the shared build has; gcc's optimizer left no call of it here
WEAKS_stdio := __init_array_start __init_array_end __preinit_array_start __preinit_array_end _dl_runtime_profile

# M4, floats: printf of double and long double (printf_fp, printf_fphex),
# which the stdio reach has already, and the soft-fp the program calls for
# its own long double
OBJS_floats := $(OBJS_stdio)
ASMS_floats := $(ASMS_stdio)
ROOTS_floats := $(ROOTS_stdio) $(ROOTS_ldouble)
ZEROS_floats := $(ZEROS_stdio)
WEAKS_floats := $(WEAKS_stdio)

# args: a program of argc, argv and an environment variable, through
# glibc's startup (below), with what stdio has
OBJS_args := $(OBJS_stdio) wcsmbs/wctob
ASMS_args := $(ASMS_stdio)
ROOTS_args := $(ROOTS_stdio) getenv wctob
ZEROS_args := $(ZEROS_stdio)
WEAKS_args := $(WEAKS_stdio)
RUN_args := one two three
RUNENV_args := FF_ARGS=hello

# gnuc: gcc's builtins and the GNU C forms beyond the other milestones
# (progs/gnuc.c: float classification and quiet comparisons, fabs,
# copysign, inf, nan, fma, sqrt, the overflow builtins, a pointer to an
# array, and riscv64's asm statements with "f" and "i" operands), with
# long double's soft-fp
OBJS_gnuc := $(OBJS_ldouble)
CFLAGS_gnuc := -fno-math-errno
ASMS_gnuc :=
# (x86_64's __builtin_fma and __builtin_fmaf call libm's fma and fmaf, as
# gcc does: builtins-x86_64.ff.txt)
ROOTS_gnuc_x86_64 := fma fmaf
ROOTS_gnuc := $(ROOTS_ldouble) $(ROOTS_gnuc_$(GTARGET))

# unwind: libgcc's own unwinder in ff (src/libgcc: libgcc_eh's unwind-dw2.c,
# unwind-dw2-fde-dip.c and unwind-c.c, translated as glibc's units are,
# $(I)/libgcc), linked as gcc links libgcc_eh.a into a static program, with
# glibc's dl_iterate_phdr, which finds the program's .eh_frame_hdr
# (PT_GNU_EH_FRAME): progs/unwind.c's _Unwind_Backtrace and
# _Unwind_ForcedUnwind walk its frames, ttpc's with -g (.eh_frame), as gcc's
# libgcc walks gcc's. Its tree has libgcc's license too (license-libgcc.ff.txt).
# (and on aarch64 what its unwinder calls of SME's: __libgcc_arm_za_disable,
# which saves the ZA state that a frame left lazily, __aarch64_have_sme's
# word its asm reads)
LIBGCC_EH_C_aarch64 := __aarch64_have_sme
LIBGCC_EH_ASM_aarch64 := __arm_za_disable __arm_tpidr2_save
# (arm's unwinder is EHABI's, over .ARM.exidx: unwind-arm.c, pr-support.c
# and libunwind.S, whose entries save the core registers for it; its
# __gnu_Unwind_Find_exidx is glibc's (elf/find_exidx: dl_iterate_phdr's
# PT_ARM_EXIDX, which ttpc -g writes) or, in progs/unwind.c, the program's)
LIBGCC_EH_arm := unwind-arm pr-support unwind-c
LIBGCC_EH_ASM_arm := libunwind
# (the bounds of .ARM.exidx that ld defines, which unwind-arm.c reads where
# no __gnu_Unwind_Find_exidx is linked: weak here, address 0, as ttpc
# defines none; glibc's and progs/unwind.c's find the table)
WEAKS_unwind_arm := __exidx_start __exidx_end
# (so in all of glibc in ff, libgcc's get_eit_entry has glibc's finder with it,
# csema --with: its weak reference to __gnu_Unwind_Find_exidx, which nothing
# else reaches, was 0, the bounds above too, and arm's forced unwind found no
# table: end of stack at its first frame, no landing pad ran, a cancelled
# thread kept the FILE lock of freopen, exit's _IO_flush_all waited on it;
# tst-freopen7, tst-freopen64-7)
WITH_unwind_arm := get_eit_entry=__gnu_Unwind_Find_exidx
# (and progs/unwind.c's own __gnu_Unwind_Find_exidx, which only libgcc's
# unwinder calls: a root of the program besides main)
PROGROOTS_unwind := $(if $(filter arm,$(GTARGET)),__gnu_Unwind_Find_exidx)
ROOTS_unwind_arm := dl_iterate_phdr
LIBGCC_EH := $(or $(LIBGCC_EH_$(GTARGET)),unwind-dw2 unwind-dw2-fde-dip unwind-c) $(LIBGCC_EH_C_$(GTARGET))
LIBGCC_EH_ASM := $(LIBGCC_EH_ASM_$(GTARGET))
OBJS_unwind := $(OBJS_unwind_$(GTARGET)) elf/dl-iteratephdr setjmp/longjmp setjmp/jmp-unwind nptl/pthread_cleanup_upto nptl/pthread_cond_wait nptl/pthread_cond_broadcast nptl/pthread_mutex_cond_lock nptl/pthread_cond_signal $(LIBGCC_EH:%=libgcc/%)
ASMS_unwind := $(LIBGCC_EH_ASM:%=libgcc/%)
ROOTS_unwind := $(ROOTS_stdio) _Unwind_Backtrace _Unwind_ForcedUnwind _Unwind_GetIP _Unwind_GetCFA _Unwind_FindEnclosingFunction _setjmp longjmp \
	open read mmap __register_frame _Unwind_Resume __gcc_personality_v0 $(ROOTS_unwind_$(GTARGET))
# (and gcc's frames among the program's: progs/unwind-gcc.c, by gcc alone at
# an address of its own, which the program maps and registers)
RUN_unwind = $(FF)/unwind-gcc.elf
# (x86_64's without a .note.gnu.property (CET's, gas's x86 ISA used), which ld puts right after
# .eh_frame, where __register_frame reads to its end: a 0 word; crtend's
# terminator is not linked)
UNWINDGCC_x86_64 := -fcf-protection=none -Wa,-mx86-used-note=no
# (arm's compact .ARM.exidx entries name the personality routine
# __aeabi_unwind_cpp_pr0, to link it: the unwinder of the program decodes
# them itself, and this part links no libgcc)
UNWINDGCC_arm := -Wl,--defsym=__aeabi_unwind_cpp_pr0=0
$(FF)/unwind-gcc.elf: progs/unwind-gcc.c
	mkdir -p $(FF)
	$(RUN) -t 60 $(GLIBC_CC) -O1 $(UNWINDGCC_$(GTARGET)) -funwind-tables -fno-pic -no-pie -static -nostdlib -Wl,-Ttext-segment=0x30000000 -Wl,-e,gcc_mid -Wl,--build-id=none $< -o $@
unwind-check unwind-check-O: $(FF)/unwind-gcc.elf
ZEROS_unwind := $(ZEROS_stdio)
WEAKS_unwind := $(WEAKS_stdio) $(WEAKS_unwind_$(GTARGET))
LICENSE_unwind := license-libgcc.ff.txt
TTPCFLAGS_unwind := -g
# (gcc's on arm with unwind tables, .ARM.exidx, which its C has not by
# default there; the other targets' have them, -fasynchronous-unwind-tables;
# and -fexceptions everywhere, which runs k1's cleanups in the forced unwind
# as glibc's libio is built: landing pads, an LSDA, __gcc_personality_v0.
# ttpc's tables for them, gen/patches/ehtable.pl, need _Unwind_Resume and
# __gcc_personality_v0 among the roots; -fno-reorder-blocks-and-partition
# keeps k1's landing pad in k1, not in a k1.cold that name_of cannot name, as
# x86_64's -O2 put it)
CFLAGS_unwind := -fexceptions -fno-reorder-blocks-and-partition $(if $(filter arm,$(GTARGET)),-funwind-tables)

# gccrt: libgcc's own functions in ff (src/libgcc, as unwind's), called by
# name (progs/gccrt.c): complex multiply and divide, the integer helpers,
# the powers to an int and soft-fp's conversions, each result's bits
# printed, as gcc's libgcc.a gives them. Its tree is all of libgcc's C
# (LIBGCC_C, below) with what of glibc they call, from every name libgcc
# defines (FF/libgcc.roots): gccrt-roundtrip is the round trip of each
# function of libgcc that c2ff translates (--keep-going: the others are left
# out, as in libgcc.ff), glibc's C giving what they call. (unwind's units
# of glibc come first: their struct link_map is glibc's own, not the public
# link.h's, which libgcc's unwinder has; libgcc's then come before stdio's,
# so its soft-fp is the one of the names glibc's soft-fp defines too, the
# same code.)
# (arm's fixed-bit.c: each mode's object; those of the modes T and of TI, which arm has not, are empty)
LBUILD ?= $(HOME)/.cache/ttp/libgcc-gcc16$(if $(filter-out riscv64,$(GTARGET)),/$(GTARGET))
LOBJ := $(LBUILD)/build/$(TRIPLE)/libgcc
LIBGCC_FIXED := $(if $(filter arm,$(GTARGET)),$(shell sed -n 's/.* -o \([^ ]*\)\.o .*fixed-bit\.c.*/\1/p' $(LOBJ)/build.log | sort -u))
LIBGCC_FIXEDC := $(filter-out %TQ %TA %TI,$(foreach o,$(LIBGCC_FIXED),$(if $(findstring TQ,$(o))$(findstring TA,$(o))$(findstring TI,$(o)),,$(o))))
LIBGCC_FIXEDE := $(filter-out $(LIBGCC_FIXEDC),$(LIBGCC_FIXED))
LIBGCC_C_riscv64 := $(addprefix _,negdi2 lshrdi3 ashldi3 ashrdi3 cmpdi2 ucmpdi2 clear_cache trampoline _main absvsi2 absvdi2 addvsi3 \
	addvdi3 subvsi3 subvdi3 mulvsi3 mulvdi3 negvsi2 negvdi2 ctors ffssi2 ffsdi2 clz clzsi2 clzdi2 ctzsi2 ctzdi2 popcount_tab \
	popcountsi2 popcountdi2 paritysi2 paritydi2 powisf2 powidf2 powixf2 powitf2 mulhc3 mulsc3 muldc3 mulxc3 multc3 divhc3 \
	divsc3 divdc3 divxc3 divtc3 bswapsi2 bswapdi2 clrsbsi2 clrsbdi2 mulbitint3 fixunssfsi fixunsdfsi fixunsxfsi fixsfdi \
	fixdfdi fixxfdi fixunssfdi fixunsdfdi fixunsxfdi floatdisf floatdidf floatdixf floatundisf floatundidf floatundixf \
	eprintf _gcc_bcmp divdi3 moddi3 divmoddi4 udivdi3 umoddi3 udivmoddi4 udiv_w_sdiv divmodbitint4) \
	addtf3 divtf3 eqtf2 getf2 letf2 multf3 negtf2 subtf3 unordtf2 fixtfsi fixunstfsi floatsitf floatunsitf fixtfdi \
	fixunstfdi floatditf floatunditf fixtfti fixunstfti floattitf floatuntitf extendsftf2 extenddftf2 extendhfsf2 extendhfdf2 \
	extendhftf2 extendbfsf2 trunctfsf2 trunctfdf2 trunctfhf2 truncdfhf2 truncsfhf2 trunctfbf2 truncdfbf2 truncsfbf2 \
	trunchfbf2 truncbfhf2 divsf3 divdf3 floatbitinttf fixtfbitint fixhfsi fixhfdi fixunshfsi fixunshfdi floatsihf floatdihf \
	floatunsihf floatundihf floatsibf floatdibf floatunsibf floatundibf floatbitinthf fixhfti fixunshfti floattihf floatuntihf \
	floattibf floatuntibf fixsfbitint floatbitintsf fixdfbitint floatbitintdf multi3 feature_bits enable-execute-stack hardcfr \
	unwind-dw2 unwind-dw2-fde-dip unwind-sjlj unwind-c emutls
# (x86_64's: its own helpers (cpuinfo, sfp-exceptions, the split stack's
# generic-morestack), binary128's soft-fp of __float128 (TF, ff's float128),
# x87's long double (XF, ff's long double there), and no riscv64 division
# or save-restore asm)
LIBGCC_C_x86_64 := _muldi3 _negdi2 _lshrdi3 _ashldi3 _ashrdi3 _cmpdi2 _ucmpdi2 _clear_cache _trampoline __main _absvsi2 \
	_absvdi2 _addvsi3 _addvdi3 _subvsi3 _subvdi3 _mulvsi3 _mulvdi3 _negvsi2 _negvdi2 _ctors _ffssi2 _ffsdi2 _clz _clzsi2 \
	_clzdi2 _ctzsi2 _ctzdi2 _popcount_tab _popcountsi2 _popcountdi2 _paritysi2 _paritydi2 _powisf2 _powidf2 _mulsc3 _muldc3 \
	_divsc3 _divdc3 _bswapsi2 _bswapdi2 _clrsbsi2 _clrsbdi2 _mulbitint3 _fixunssfsi _fixunsdfsi _fixsfdi _fixdfdi \
	_fixunssfdi _fixunsdfdi _floatdisf _floatdidf _floatundisf _floatundidf _eprintf __gcc_bcmp _divdi3 _moddi3 _divmoddi4 \
	_udivdi3 _umoddi3 _udivmoddi4 _udiv_w_sdiv _divmodbitint4 cpuinfo sfp-exceptions _divhc3 _mulhc3 addtf3 divtf3 multf3 \
	negtf2 subtf3 unordtf2 fixtfsi fixunstfsi floatsitf floatunsitf fixtfdi fixunstfdi floatditf floatunditf fixtfti \
	fixunstfti floattitf floatuntitf extendhfsf2 extendhfdf2 extendhftf2 extendhfxf2 extendsfdf2 extendsftf2 extenddftf2 \
	extendxftf2 extendbfsf2 trunctfhf2 truncxfhf2 truncdfhf2 truncsfhf2 trunctfsf2 truncdfsf2 trunctfdf2 trunctfxf2 \
	trunctfbf2 truncxfbf2 truncdfbf2 truncsfbf2 trunchfbf2 fixtfbitint floatbitinttf fixhfti fixunshfti floattihf \
	floatuntihf floattibf floatuntibf eqhf2 fixxfbitint floatbitinthf floatbitintbf floatbitintxf fixsfbitint floatbitintsf \
	fixdfbitint floatbitintdf getf2 letf2 eqtf2 _divtc3 _multc3 _powitf2 enable-execute-stack hardcfr generic-morestack \
	generic-morestack-thread bitintpow10 unwind-dw2 unwind-dw2-fde-dip unwind-sjlj unwind-c heap-trampoline emutls \
	_powixf2 _mulxc3 _divxc3 _fixunsxfsi _fixxfdi _fixunsxfdi _floatdixf _floatundixf
# (aarch64's: lse-init (outline atomics' choice), sync-cache, cpuinfo, the
# unwinder with its pointer authentication and GCS builtins)
LIBGCC_C_aarch64 := lse-init _muldi3 _negdi2 _lshrdi3 _ashldi3 _ashrdi3 _cmpdi2 _ucmpdi2 _clear_cache _trampoline __main \
	_absvsi2 _absvdi2 _addvsi3 _addvdi3 _subvsi3 _subvdi3 _mulvsi3 _mulvdi3 _negvsi2 _negvdi2 _ctors _ffssi2 _ffsdi2 _clz \
	_clzsi2 _clzdi2 _ctzsi2 _ctzdi2 _popcount_tab _popcountsi2 _popcountdi2 _paritysi2 _paritydi2 _powisf2 _powidf2 \
	_powixf2 _powitf2 _mulhc3 _mulsc3 _muldc3 _mulxc3 _multc3 _divhc3 _divsc3 _divdc3 _divxc3 _divtc3 _bswapsi2 _bswapdi2 \
	_clrsbsi2 _clrsbdi2 _mulbitint3 _fixunssfsi _fixunsdfsi _fixunsxfsi _fixsfdi _fixdfdi _fixxfdi _fixunssfdi _fixunsdfdi \
	_fixunsxfdi _floatdisf _floatdidf _floatdixf _floatundisf _floatundidf _floatundixf _eprintf __gcc_bcmp _divdi3 _moddi3 \
	_divmoddi4 _udivdi3 _umoddi3 _udivmoddi4 _udiv_w_sdiv _divmodbitint4 sync-cache cpuinfo sfp-exceptions addtf3 divtf3 \
	eqtf2 getf2 letf2 multf3 negtf2 subtf3 unordtf2 fixtfsi fixunstfsi floatsitf floatunsitf fixtfdi fixunstfdi floatditf \
	floatunditf fixtfti fixunstfti floattitf floatuntitf extendsftf2 extenddftf2 extendhftf2 extendbfsf2 trunctfsf2 \
	trunctfdf2 trunctfhf2 trunctfbf2 truncdfbf2 truncsfbf2 trunchfbf2 fixhfti fixunshfti floattihf floatuntihf floatdibf \
	floatundibf floattibf floatuntibf floatbitinthf floatbitintbf floatbitinttf fixtfbitint fixsfbitint floatbitintsf \
	fixdfbitint floatbitintdf enable-execute-stack hardcfr bitintpow10 unwind-dw2 unwind-dw2-fde-dip unwind-sjlj unwind-c \
	__aarch64_have_sme heap-trampoline emutls
# (arm's: EHABI's unwinder, unwind-arm.c and pr-support.c over .ARM.exidx,
# bpabi's 64-bit division, VFP hardware's float helpers, fp16)
LIBGCC_C_arm := _muldi3 _negdi2 _cmpdi2 _ucmpdi2 _trampoline __main _absvsi2 _absvdi2 _addvsi3 _addvdi3 _subvsi3 \
	_subvdi3 _mulvsi3 _mulvdi3 _negvsi2 _negvdi2 _ctors _ffssi2 _ffsdi2 _clz _ctzdi2 _popcount_tab _popcountsi2 \
	_popcountdi2 _paritysi2 _paritydi2 _powisf2 _powidf2 _powixf2 _powitf2 _mulhc3 _mulsc3 _muldc3 _mulxc3 _multc3 _divhc3 \
	_divsc3 _divdc3 _divxc3 _divtc3 _bswapsi2 _bswapdi2 _clrsbsi2 _clrsbdi2 _mulbitint3 _fixunssfsi _fixunsdfsi _fixunsxfsi \
	_fixxfdi _fixtfdi _fixunsxfdi _fixunstfdi _floatdisf _floatdidf _floatdixf _floatditf _floatundisf _floatundidf \
	_floatundixf _floatunditf _eprintf __gcc_bcmp _divdi3 _moddi3 _divmoddi4 _udivdi3 _umoddi3 _udivmoddi4 _udiv_w_sdiv \
	_divmodbitint4 bpabi unaligned-funcs sfp-exceptions addsf3 divsf3 eqsf2 gesf2 lesf2 mulsf3 negsf2 subsf3 unordsf2 \
	fixsfsi floatsisf floatunsisf adddf3 divdf3 eqdf2 gedf2 ledf2 muldf3 negdf2 subdf3 unorddf2 fixdfsi floatsidf \
	floatunsidf extendsfdf2 truncdfsf2 fixsfbitint floatbitintsf fixdfbitint floatbitintdf floatbitinthf \
	enable-execute-stack hardcfr fp16 unwind-arm pr-support unwind-c emutls linux-atomic linux-atomic-64bit \
	_fixdfdi _fixsfdi _fixunsdfdi _fixunssfdi
LIBGCC_C := $(LIBGCC_C_$(GTARGET)) $(LIBGCC_FIXEDC)
# (and its asm: riscv64's save-restore and division, x86_64's ms_abi
# register saves and the split stack's morestack.S)
LIBGCC_ASM_riscv64 := save-restore muldi3 div
LIBGCC_ASM_x86_64 := avx_savms64 avx_resms64 avx_resms64x avx_savms64f avx_resms64f avx_resms64fx sse_savms64 \
	sse_resms64 sse_resms64x sse_savms64f sse_resms64f sse_resms64fx morestack
# (aarch64's: lse.S's outline atomics, one object for each operation, size
# and model, and SME's state functions)
LIBGCC_ASM_aarch64 := cas_1_1 cas_2_1 cas_4_1 cas_8_1 cas_16_1 cas_1_2 cas_2_2 cas_4_2 cas_8_2 cas_16_2 cas_1_3 cas_2_3 \
	cas_4_3 cas_8_3 cas_16_3 cas_1_4 cas_2_4 cas_4_4 cas_8_4 cas_16_4 cas_1_5 cas_2_5 cas_4_5 cas_8_5 cas_16_5 swp_1_1 \
	ldadd_1_1 ldclr_1_1 ldeor_1_1 ldset_1_1 swp_2_1 ldadd_2_1 ldclr_2_1 ldeor_2_1 ldset_2_1 swp_4_1 ldadd_4_1 ldclr_4_1 \
	ldeor_4_1 ldset_4_1 swp_8_1 ldadd_8_1 ldclr_8_1 ldeor_8_1 ldset_8_1 swp_1_2 ldadd_1_2 ldclr_1_2 ldeor_1_2 ldset_1_2 \
	swp_2_2 ldadd_2_2 ldclr_2_2 ldeor_2_2 ldset_2_2 swp_4_2 ldadd_4_2 ldclr_4_2 ldeor_4_2 ldset_4_2 swp_8_2 ldadd_8_2 \
	ldclr_8_2 ldeor_8_2 ldset_8_2 swp_1_3 ldadd_1_3 ldclr_1_3 ldeor_1_3 ldset_1_3 swp_2_3 ldadd_2_3 ldclr_2_3 ldeor_2_3 \
	ldset_2_3 swp_4_3 ldadd_4_3 ldclr_4_3 ldeor_4_3 ldset_4_3 swp_8_3 ldadd_8_3 ldclr_8_3 ldeor_8_3 ldset_8_3 swp_1_4 \
	ldadd_1_4 ldclr_1_4 ldeor_1_4 ldset_1_4 swp_2_4 ldadd_2_4 ldclr_2_4 ldeor_2_4 ldset_2_4 swp_4_4 ldadd_4_4 ldclr_4_4 \
	ldeor_4_4 ldset_4_4 swp_8_4 ldadd_8_4 ldclr_8_4 ldeor_8_4 ldset_8_4 swp_1_5 ldadd_1_5 ldclr_1_5 ldeor_1_5 ldset_1_5 \
	swp_2_5 ldadd_2_5 ldclr_2_5 ldeor_2_5 ldset_2_5 swp_4_5 ldadd_4_5 ldclr_4_5 ldeor_4_5 ldset_4_5 swp_8_5 ldadd_8_5 \
	ldclr_8_5 ldeor_8_5 ldset_8_5 __arm_get_current_vg __arm_sme_state __arm_tpidr2_restore __arm_tpidr2_save \
	__arm_za_disable
# (arm's: lib1funcs.S's division, 64-bit shifts and clz, ieee754-df/sf.S's
# soft-float arithmetic and comparisons for a soft-float caller,
# _interwork_call_via_rX, and libunwind.S: the unwinder's entries that save
# the core registers; their conditional A32 forms are isa/arm's .if twins.
# Not in the tree: _arm_muldf3 and _arm_mulsf3, a smaller __aeabi_dmul and
# __aeabi_fmul, weak, which _arm_muldivdf3 and _arm_muldivsf3 define too:
# one name for two functions; ttpc makes their bytes, libgcc-asm-check)
LIBGCC_ASMWEAK_arm := _arm_muldf3 _arm_mulsf3
LIBGCC_ASM_arm := _thumb1_case_sqi _thumb1_case_uqi _thumb1_case_shi _thumb1_case_uhi _thumb1_case_si \
	_speculation_barrier _bb_init_func _call_via_rX _arm_negdf2 _arm_unorddf2 _arm_fixdfsi _arm_fixunsdfsi _arm_negsf2 \
	_arm_unordsf2 _arm_fixsfsi _arm_fixunssfsi _arm_floatdidf _arm_floatdisf _arm_floatundidf _arm_floatundisf _clzsi2 \
	_ctzsi2 _aeabi_lcmp _aeabi_ulcmp _aeabi_ldivmod _aeabi_uldivmod _dvmd_lnx _clear_cache libunwind \
	_udivsi3 _divsi3 _umodsi3 _modsi3 _interwork_call_via_rX _lshrdi3 _ashrdi3 \
	_ashldi3 _arm_addsubdf3 _arm_muldivdf3 _arm_cmpdf2 _arm_truncdfsf2 _arm_addsubsf3 _arm_muldivsf3 _arm_cmpsf2 _clzdi2
LIBGCC_ASM := $(LIBGCC_ASM_$(GTARGET))
OBJS_gccrt := $(OBJS_unwind) nptl/pthread_key_create nptl/pthread_setspecific nptl/pthread_getspecific stdio-common/fprintf libio/iofflush $(LIBGCC_C:%=libgcc/%)
# (x86_64's split stack, generic-morestack.c: its glibc calls and
# morestack.S's guards, libgcc's asm)
OBJS_gccrt_x86_64 := csu/errno-loc misc/writev signal/sigempty signal/sigfillset signal/sigdelset
OBJS_gccrt += $(OBJS_gccrt_$(GTARGET))
# (and complex float128's calls mixed with gcc's code, by gcc alone, as asm
# in both programs: progs/gccq.c, gcc's calls of __multc3 and __divtc3; and
# gcc's own code of libgcc's _multc3.i and _divtc3.i, renamed __gcc_multc3
# and __gcc_divtc3, which gccrt.c calls; each .s after its .i's line marks,
# its license's file; gccq.c's is the program's own, ttp's, not in the asm
# page's list of glibc's and gcc's files)
GCCQ_x86_64 := gccq/gccq gccq/multc3 gccq/divtc3
ASMS_gccrt_x86_64 := misc/syscall $(LIBGCC_ASM_x86_64:%=libgcc/%) $(GCCQ_x86_64)
REFLIBS_gccrt_x86_64 = $(GCCQ_x86_64:%=$(I)/%.ref.o)
$(FF)/gccrt.ref: $(GCCQ_$(GTARGET):%=$(I)/%.dump)
$(I)/gccq/gccq.s: progs/gccq.c
	mkdir -p $(@D)
	{ $(GLIBC_CC) -E -g $< | grep '^# [0-9]* "'; $(RUN) -t 60 $(GLIBC_CC) -O2 -fno-pic -S -o - $<; } > $@
.NOTINTERMEDIATE: $(I)/gccq/%.s
# (a static pattern: as a pattern rule it lost to $(I)/%.s, mki's, whenever
# _%.i was not made yet, as in a fresh BUILD: mki had no command for gccq/multc3.o)
$(I)/gccq/multc3.s $(I)/gccq/divtc3.s: $(I)/gccq/%.s: $(I)/libgcc/_%.i
	mkdir -p $(@D)
	{ grep '^# [0-9]* "' $<; $(RUN) -t 60 $(GLIBC_CC) -O2 -fno-pic -S -o - $< | sed 's/\<__$*\>/__gcc_$*/g'; } > $@
ASMS_gccrt_aarch64 := $(LIBGCC_ASM_aarch64:%=libgcc/%)
ASMS_gccrt_arm := $(LIBGCC_ASM_arm:%=libgcc/%)
ASMS_gccrt := $(ASMS_gccrt_$(GTARGET))
ROOTS_gccrt = $(ROOTS_unwind) __mulsc3 __divsc3 __muldc3 __divdc3 __multc3 __divtc3 __popcountdi2 __clzdi2 __ctzdi2 __ffsdi2 \
	__paritydi2 __clrsbdi2 __bswapsi2 __bswapdi2 __absvsi2 __absvdi2 __addvsi3 __addvdi3 __subvdi3 __mulvsi3 __powidf2 \
	__powisf2 __powitf2 __fixunsdfdi __fixunssfdi __floatsitf __floatunsitf __fixtfsi __fixunstfsi __unordtf2 $(ROOTS_gccrt_$(GTARGET)) \
	__gcc_bcmp $(ROOTS_ldouble) $(filter-out $(LIBGCC_NOGCCRT),$(shell cat $(FF)/libgcc.roots))
# (riscv64's soft-fp division of float and double, which x86_64 has in SSE)
ROOTS_gccrt_riscv64 := __divdf3 __divsf3
# (but feature_bits.c's, riscv's function multi-versioning: its hwprobe
# system call is an asm statement of register variables, which c2ff has no
# form for yet; libgcc.ff leaves it out, with why)
# (and x86_64's __wrap_pthread_create, for ld's --wrap=pthread_create with
# the split stack: its __real_pthread_create is weak here, a function of no
# parameters in ff, so its round trip has no conversion of an argument)
LIBGCC_NOGCCRT := __init_riscv_feature_bits __riscv_feature_bits __riscv_cpu_model __wrap_pthread_create
ZEROS_gccrt := $(ZEROS_stdio)
WEAKS_gccrt := $(WEAKS_stdio) $(WEAKS_unwind_$(GTARGET))
LICENSE_gccrt := license-libgcc.ff.txt
C2FFFLAGS_gccrt := --keep-going

MILESTONES := string stdlib ldouble malloc stdio floats args gnuc unwind gccrt

# glibc's own startup, on riscv64, for the program of every milestone:
# start.S's _start (crt1.o's, with csu/static-reloc and csu/init) calls
# __libc_start_main, which sets up the auxv, tunables, TLS, stdio and
# atexit, runs main (argc, argv, envp) and exits with exit (), which runs
# the atexit functions and flushes stdio. So each milestone has stdio's
# objects too, and these, from its root _start. Of the linker's own names,
# ttpc's frame has __global_pointer$ and ttpc's IRELATIVE table
# __rela_iplt_start and __rela_iplt_end; weak (address 0) are the bounds of
# .fini_array, which a ttpc program has none of, __ehdr_start, which glibc
# reads only when the kernel gives no AT_PHDR (Linux always does), and
# _startup_fatal_not_constant, a name glibc leaves undefined on purpose
# (gcc's optimizer keeps no call of it). dl-rseq-symbols.S's two objects
# are zero (c2ff --zero), their other names aliases (s2ff). Another target
# has no startup in ff yet: its programs have a _start of their own (c2ff
# --start).
GLIBC_START := $(filter riscv64 aarch64 x86_64 arm,$(GTARGET))
# (on x86_64 and arm for their milestones of LINKED_x86_64 and LINKED_arm)
startms = $(if $(GLIBC_START),$(if $(filter x86_64 arm,$(GTARGET)),$(filter $(1),$(LINKED_$(GTARGET))),1))
OBJS_start := csu/static-reloc csu/init csu/check_fds elf/dl-early_allocate nptl/nptl_deallocate_tsd nptl/nptl_nthreads \
	elf/dl-tls_init_tp stdlib/setenv elf/dl-execstack-tunable nptl/pthread_keys
ASMS_start := csu/start elf/dl-rseq-symbols
ROOTS_start := _start
ZEROS_start := __rseq_size __rseq_offset
WEAKS_start := __fini_array_start __fini_array_end _startup_fatal_not_constant __ehdr_start
# a milestone's own, then (riscv64) stdio's and the startup's, each once in
# its first place
uniq = $(strip $(if $(1),$(firstword $(1)) $(call uniq,$(filter-out $(firstword $(1)),$(1)))))
with_start = $(call uniq,$($(1)_$(2)) $(if $(call startms,$(2)),$($(1)_stdio) $($(1)_start)))

# aarch64: a milestone's objects are those its program's gcc build links
# (linkobjs.pl, from the link map of NAME.ref: the members of libc.a gcc's
# static program has), with crt1.o's C (static-reloc, init), start.S and
# crti.S (crtn.S ends crti's _init and _fini: s2ff-aarch64.pl --then), and
# glibc's soft-fp (ldouble's: gcc's program takes long double's arithmetic
# from libgcc). csema -l translates what the roots reach of them.
LINKED_aarch64 := string stdlib ldouble malloc stdio floats args unwind gccrt
# (x86_64 the same way: start.S, crti.S and crtn.S through s2ff, as aarch64's)
LINKED_x86_64 := string stdlib ldouble malloc stdio floats args gnuc unwind gccrt
# (arm the same way: start.S, crti.S and crtn.S through s2ff-arm, as aarch64's)
LINKED_arm := string stdlib ldouble malloc stdio floats args gnuc unwind gccrt
LINKED := $(LINKED_$(GTARGET))
# and the C objects c2ff reaches that gcc's optimizer left no call of
# (ctype_l's __toupper_l, abs, putc; check_fds, which riscv64's startup has too)
OBJS_crt := $(OBJS_start) ctype/ctype_l stdlib/abs libio/putc
ASMS_crt := csu/start csu/crti
ifneq ($(LINKED),)
-include $(LINKED:%=$(FF)/%.objs.mk)
endif
# (elf/dl-debug-symbols.S only reserves _r_debug_extended, c2ff --zero's,
# with _r_debug an alias of it: left out, as on riscv64)
ASMS_skip := elf/dl-debug-symbols
# (and libgcc's milestones their own objects too, after those: libgcc's
# units, and the objects of glibc libgcc calls that the program does not)
objs_of = $(if $(filter $(2),$(LINKED)),$(filter-out $(ASMS_skip) $(OBJS_skip_$(GTARGET)),$(call uniq,$($(1)_link_$(2)) $($(1)_crt) $(if $(filter unwind gccrt,$(2)),$($(1)_$(2))) $(if $(filter OBJS,$(1)),$(OBJS_ldouble)))),$(call with_start,$(1),$(2)))

.NOTINTERMEDIATE: $(FF)/%.map $(FF)/%.objs.mk $(I)/%.i $(I)/%.json $(I)/%.c2ff $(I)/%.one $(I)/%.s $(I)/%.Ls $(I)/%.dump $(I)/%.bin $(FF)/%-prog.ff $(FF)/%.rt.c $(FF)/%.rt.names $(FF)/%/index.ff

# (a C object's .i is the C preprocessor in ff's, cpp, from the object's
# command, as gcc -E's byte for byte: cpp-check, cpp-crosscheck; so is an
# asm object's .s, cpp's -x assembler-with-cpp. cpp and predef-$(GTARGET).txt
# only order the .i and .s: what they write does not change with them;
# but a unit of -mavx, -mavx2, -mfma or -mavx512f's starts with a #pragma GCC
# target of its options' AVX level, cpp's --isa-pragma, which gcc -E does not
# write and cpp-check runs without: csema marks its functions avx (avx512) as
# gcc compiles them, F-21)
CPPI = $(CPP) --isa-pragma
CPPE = "$(CPRUN) $(abspath $(CPP)) --isa-pragma" --predef $(abspath $(PREDEF))
$(I)/%.i: $(OBJ)/libc.a | $(MKIT) $(CPP) $(PREDEF)
	$(RUN) -t 120 $(MKI) --cpp $(CPPE) $(OBJ) $(GLIBC_SRC) $*.o > /dev/null

# An object of a .S: its .s (mki.pl --cpp again), and what glibc's compiler makes
# of it without relaxation, as instructions (for s2ff.pl, which takes the
# compressed ones GNU as picked) and as the bytes of its .text, which ttpc
# must make too. Per target: riscv64's relaxation off and its
# instructions without aliases; x86_64's each on one line (-w), its bytes
# with it, which s2ff reads the encoding GNU as picked from.
ASREF_riscv64 := -mno-relax
DUMPOPT_riscv64 := -M no-aliases
DUMPOPT_x86_64 := -w
# (arm's with its symbols and relocations: the literal pools' words)
DUMPOPT_arm := -r -t
$(I)/%.s: $(OBJ)/libc.a | $(MKIT) $(CPP) $(PREDEF)
	$(RUN) -t 120 $(MKI) --cpp $(CPPE) $(OBJ) $(GLIBC_SRC) $*.o > /dev/null

#
# aarch64 (s2ff-aarch64.pl): the instructions are read from the object
# alone, as GNU as made them (its macros, aliases, .inst words), and its
# labels from the symbol table: the .s with its numeric labels named
# (.Ls, s2ff-aarch64.pl --locals) is assembled with -L, which keeps local
# labels, and dumped with its relocations and symbols. Its .text is the
# same bytes as glibc's own object's (asm-check compares them too).
# s2ff is tools/s2ff.ff (S2FFT, CPTOOLS/s2ff as mki and csema: ports-check's
# tools step makes it), gen/s2ff.pl, s2ff-aarch64.pl and s2ff-arm.pl in ff
# (--target, the same output, messages and status); it reads the target's
# forms from the shared page and, for arm and x86_64, the tables
# ../compiler/isa/<target>.dec.ff (and x86_64gnu.ff). The Perl (S2FFPL) stays
# behind s2ff-crosscheck, which compares them on every asm object.
# (#pccache< NAME to #pccache> NAME: rules and variables whose lines are in
# the keys of the steps ports-check caches, pccache.mk: keep a rule a cached
# step runs inside its region)
#pccache< s2ff
S2FFPL_riscv64 := ../compiler/gen/s2ff.pl
S2FFPL_aarch64 := ../compiler/gen/s2ff-aarch64.pl
S2FFPL_arm := ../compiler/gen/s2ff-arm.pl
S2FFPL := $(or $(S2FFPL_$(GTARGET)),../compiler/gen/s2ff.pl)
S2FFT := $(CPTOOLS)/s2ff
S2FFTAB_arm := ../compiler/isa/arm.dec.ff
S2FFTAB_x86_64 := ../compiler/isa/x86_64.dec.ff ../compiler/x86_64gnu.ff
S2FFOPT_arm := --tables $(abspath ../compiler/isa/arm.dec.ff)
S2FFOPT_x86_64 := --tables $(abspath ../compiler/isa/x86_64.dec.ff) --gnu $(abspath ../compiler/x86_64gnu.ff)
S2FF = $(CPRUN) $(abspath $(S2FFT)) --target $(GTARGET) --shared $(abspath ../compiler/shared.ff) $(S2FFOPT_$(GTARGET))
# (--header, the license of each file: s2ff.pl's, on every target)
S2FFH = $(CPRUN) $(abspath $(S2FFT)) --header
# what an s2ff's output is made of
S2FFDEPS := $(S2FFT) ../compiler/shared.ff $(S2FFTAB_$(GTARGET))
# (the asm's branches to an ifunc through a stub, builtins-arm.ff.txt's __ff_plt_<name>:
# memmove.S's bls memcpy, as ld's stub in gcc's; every forward memmove hung)
PLT_arm := memcpy
# (aarch64: rawmemchr.S's bl __strlen, an ifunc's slot in ff; grep -z stopped on SIGILL there)
PLT_aarch64 := __strlen
# (x86_64: __memcpy_chk's jmp memcpy and its kin, multiarch/memcpy_chk.S; not
# libmvec's calls of its own ifuncs, sin and _ZGVbN2v_sin..., which only gcc's
# vectorized code reaches)
PLT_x86_64 := memcpy memmove __mempcpy memset wmemset
# (and not yet: libmvec's asm calls of ifuncs, its scalar fallbacks (sin, cosf ...)
# and its narrower variants (_ZGVbN2v_sin ...), 121 names: each the same fault,
# reached only by gcc's vectorized code; through --plt and a stub each when wanted)
PLTLATER_x86_64 := atan cos cosf cosh exp2f expf expm1 log2 log2f logf powf sin sincos sincosf sinf \
	sinh tan _ZGVbN2v_acos _ZGVbN2v_acosh _ZGVbN2v_asin _ZGVbN2v_asinh _ZGVbN2v_atan _ZGVbN2v_atanh \
	_ZGVbN2v_cbrt _ZGVbN2v_cos _ZGVbN2v_cosh _ZGVbN2v_erf _ZGVbN2v_erfc _ZGVbN2v_exp _ZGVbN2v_exp10 \
	_ZGVbN2v_exp2 _ZGVbN2v_expm1 _ZGVbN2v_log _ZGVbN2v_log10 _ZGVbN2v_log1p _ZGVbN2v_log2 _ZGVbN2v_sin \
	_ZGVbN2v_sinh _ZGVbN2v_tan _ZGVbN2v_tanh _ZGVbN2vv_atan2 _ZGVbN2vv_hypot _ZGVbN2vv_pow \
	_ZGVbN4v_acosf _ZGVbN4v_acoshf _ZGVbN4v_asinf _ZGVbN4v_asinhf _ZGVbN4v_atanf _ZGVbN4v_atanhf \
	_ZGVbN4v_cbrtf _ZGVbN4v_cosf _ZGVbN4v_coshf _ZGVbN4v_erfcf _ZGVbN4v_erff _ZGVbN4v_exp10f \
	_ZGVbN4v_exp2f _ZGVbN4v_expf _ZGVbN4v_expm1f _ZGVbN4v_log10f _ZGVbN4v_log1pf _ZGVbN4v_log2f \
	_ZGVbN4v_logf _ZGVbN4v_sinf _ZGVbN4v_sinhf _ZGVbN4v_tanf _ZGVbN4v_tanhf _ZGVbN4vv_atan2f \
	_ZGVbN4vv_hypotf _ZGVbN4vv_powf _ZGVdN4v_acos _ZGVdN4v_acosh _ZGVdN4v_asin _ZGVdN4v_asinh \
	_ZGVdN4v_atan _ZGVdN4v_atanh _ZGVdN4v_cbrt _ZGVdN4v_cos _ZGVdN4v_cosh _ZGVdN4v_erf _ZGVdN4v_erfc \
	_ZGVdN4v_exp _ZGVdN4v_exp10 _ZGVdN4v_exp2 _ZGVdN4v_expm1 _ZGVdN4v_log _ZGVdN4v_log10 _ZGVdN4v_log1p \
	_ZGVdN4v_log2 _ZGVdN4v_sin _ZGVdN4v_sinh _ZGVdN4v_tan _ZGVdN4v_tanh _ZGVdN4vv_atan2 _ZGVdN4vv_hypot \
	_ZGVdN4vv_pow _ZGVdN8v_acosf _ZGVdN8v_acoshf _ZGVdN8v_asinf _ZGVdN8v_asinhf _ZGVdN8v_atanf \
	_ZGVdN8v_atanhf _ZGVdN8v_cbrtf _ZGVdN8v_cosf _ZGVdN8v_coshf _ZGVdN8v_erfcf _ZGVdN8v_erff \
	_ZGVdN8v_exp10f _ZGVdN8v_exp2f _ZGVdN8v_expf _ZGVdN8v_expm1f _ZGVdN8v_log10f _ZGVdN8v_log1pf \
	_ZGVdN8v_log2f _ZGVdN8v_logf _ZGVdN8v_sinf _ZGVdN8v_sinhf _ZGVdN8v_tanf _ZGVdN8v_tanhf \
	_ZGVdN8vv_atan2f _ZGVdN8vv_hypotf _ZGVdN8vv_powf
# the file s2ff reads: riscv64 the .s itself, aarch64 the .Ls (not .L.s:
# that would be an .s of an object x.L, which mki.pl would be asked for)
SSRC_riscv64 := .s
SSRC_aarch64 := .Ls
SSRC := $(or $(SSRC_$(GTARGET)),.s)
ASREF_aarch64 := -Wa,-L
DUMPOPT_aarch64 := -r -t -M no-aliases

# (s2ff only orders it: what --locals writes does not change with the tool,
# s2ff-crosscheck shows it)
$(I)/%.Ls: $(I)/%.s | $(S2FFDEPS)
	$(S2FF) --locals $< > $@.tmp && mv $@.tmp $@

# aarch64's and arm's dump also hold the object's frames, after its code:
# s2ff makes each row the word asmcfi.pl knows at the instruction it starts
# at (aarch64: objdump --dwarf=frames, as cfi words; arm: readelf -u, the
# EHABI entries, as ehabi words). The dump is made again where that command
# changes (DUMPCMD, written to BUILD/dump.cmd only then; riscv64's and
# x86_64's read the .s for CFI).
DUMPFRAMES_aarch64 = $(XPRE)objdump --dwarf=frames
DUMPFRAMES_arm = $(XPRE)readelf -u
DUMPCMD = $(XPRE)objdump -d $(DUMPOPT_$(GTARGET)) $(if $(DUMPFRAMES_$(GTARGET)),; $(DUMPFRAMES_$(GTARGET)))
$(BUILD)/dump.cmd: FORCE
	@mkdir -p $(@D); echo '$(DUMPCMD)' | cmp -s - $@ || echo '$(DUMPCMD)' > $@
$(I)/%.dump $(I)/%.bin: $(I)/%$(SSRC) $(if $(DUMPFRAMES_$(GTARGET)),$(BUILD)/dump.cmd)
	$(RUN) -t 60 $(GLIBC_CC) -c $(ASREF_$(GTARGET)) -x assembler $< -o $(I)/$*.ref.o
	{ $(XPRE)objdump -d $(DUMPOPT_$(GTARGET)) $(I)/$*.ref.o$(if $(DUMPFRAMES_$(GTARGET)), && $(DUMPFRAMES_$(GTARGET)) $(I)/$*.ref.o); } > $(I)/$*.dump
	$(XPRE)objcopy -O binary -j $(call codesec,$(I)/$*.ref.o) $(I)/$*.ref.o $(I)/$*.bin

# the section of an object's code: .text, but on x86_64 the one it has
# (glibc's multiarch asm is in .text.avx2, .text.evex ...: one an object)
codesec = $(if $(filter x86_64,$(GTARGET)),$$($(XPRE)objdump -h $(1) | awk '$$2 ~ /^\.text/ && $$3 !~ /^0+$$/ { s = $$2 } END { print s ? s : ".text" }'),.text)
#pccache> s2ff

#pccache< json
# What clang does not read of gcc's C, rewritten for clang alone in a copy of
# the .i, each to as many bytes (c2ff finds an asm statement's text in the
# .i itself by the offsets in clang's AST). x86_64: gcc's %v in an asm
# template (v under AVX, nothing here: glibc is not built for AVX) and the
# mode __libgcc_cmp_return__ (8 bytes there, as gcc says: DI); the f128 or
# F128 suffix of a _Float128 literal (a number that starts where no name
# goes on: u.f128 is a field, __atan2f128 a name), which clang lacks (its Q,
# __float128's); and gcc's _FloatN as associations of a _Generic, besides float,
# double and long double, which for clang are those again (clang-prelude.h):
# other types there, which no float matches.
# LITSUF,suffix,what: a literal's suffix as what, the same length
LITSUF = -e 's/\(^\|[^A-Za-z0-9_.]\)\([0-9][0-9a-zA-Z.+-]*\|\.[0-9][0-9a-zA-Z.+-]*\)[fF]$(1)\b/\1\2$(2)/g'
CLANGFIX_x86_64 := sed -e 's/"%v"/""  /g' -e 's/mode (__libgcc_cmp_return__)/mode (__DI__               )/g' \
	$(call LITSUF,128,Q   ) -e 's/_Float32:/short   :/g' -e 's/_Float64:/char    :/g' \
	-e 's/_Float32x:/_Bool    :/g' -e 's/_Float64x:/unsigned :/g'
CLANGFIX := $(CLANGFIX_$(GTARGET))
# (a unit's c2ff pass keeps clang's AST of its .i: one made with other
# flags or another CLANGFIX, x86_64's binary128 long double of before, is
# none of now; c2ff hashes this into its passes' key, where it is set)
export C2FF_ASTKEY := $(strip $(PROGFLAGS) $(CLANGFIX))
# (x86_64's units of gcc's SSE4.2 intrinsics, <nmmintrin.h>: clang reads
# them with -msse4.2, gcc's inline functions they do not reach left out of
# its copy, clangvec.pl)
CLANGVEC_x86_64 := string/strcspn-sse4 string/strpbrk-sse4 string/strspn-sse4
CLANGVEC := $(CLANGVEC_$(GTARGET))
vecfix = $(if $(filter $(1),$(CLANGVEC)),| perl clangvec.pl)
vecflag = $(if $(filter $(1),$(CLANGVEC)),-msse4.2)
# (and csema reads that copy: csread, above)
$(CLANGVEC:%=$(I)/%.vec.i): $(I)/%.vec.i: $(I)/%.i clangvec.pl
	$(or $(CLANGFIX),cat) $< | perl clangvec.pl > $@

$(I)/%.json: $(I)/%.i clang-prelude.h
	$(if $(CLANGFIX),$(CLANGFIX) $< $(call vecfix,$*) > $(I)/$*.clang.i)
	$(RUN) -t 300 $(C2FF_CLANG) -x c -include clang-prelude.h -Xclang -ast-dump=json \
	    -fsyntax-only --target=$(CTARGET) $(PROGFLAGS) $(call vecflag,$*) -std=gnu11 -fgnu89-inline -w $(if $(CLANGFIX),$(I)/$*.clang.i,$<) > $@
#pccache> json
# A unit's cache for the round trips (roundtrip.pl --unit-cache): what of its
# AST the normal forms read and each of them, made once per BUILD; the
# milestones' round trips (--cached) read it, not the unit's JSON, a seventh
# of it, which each milestone of the ten read and normalized again. Its
# inputs: the unit's .json and .i (x86_64's syscalls are read in it),
# roundtrip.pl, FFold.pm and GTARGET.
#pccache< rtn
$(I)/%.rtn: $(I)/%.json $(I)/%.i roundtrip.pl ../compiler/gen/FFold.pm
	$(RUN) -n -t 300 perl roundtrip.pl --target $(GTARGET) --unit-cache $@ $<
#pccache> rtn

# A milestone's ff: c2ff's from its objects' ASTs, from its roots (and what
# its asm parts name from elsewhere: setjmp's tail __sigjmp_save), then
# s2ff's of its asm parts, then the builtins written by hand, C23's bit
# functions (stdbit.ff.txt, from mkstdbit.pl: perl mkstdbit.pl >
# stdbit.ff.txt) and libatomic's functions (atomics.ff.txt, from mkatomics.pl: perl mkatomics.pl >
# atomics.ff.txt; a target with real atomics has its own, ATOMICS:
# atomics-riscv64.ff.txt, perl mkatomics.pl riscv64, and atomics-x86_64.ff.txt). The asm parts share
# one page, glibc asm: the trees a
# program reads have 255 pages in all (c2ff makes a page per directory);
# past 255 items it is in layers (LAYERS, below: x86_64's string has 283).
# The tree's license (license.ff.txt) is at its root, and each page first
# has the license of each file it is made of, its header (c2ff, s2ff
# --header; ../compiler/gen/Header.pm).
# (long lists in files: arm's gccrt has more than a command takes)
define nl


endef
# (a milestone's lists, its objects, roots and csema's flags: a file written
# only when one changes, so that a name added to a list makes it again where
# the name's file is older, as glibc.lists below)
define milestone
OBJS_all_$(1) := $$(call objs_of,OBJS,$(1))
ASMS_all_$(1) := $$(call objs_of,ASMS,$(1))
$$(FF)/$(1).lists: FORCE
	$$(shell mkdir -p $$(FF))$$(file >$$@.new,$$(OBJS_all_$(1)) / $$(ASMS_all_$(1)) / $$(ROOTS_$(1)) $$(if $$(call startms,$(1)),$$(ROOTS_start)) / $$(call csflags,$(1)) / $$(LICENSE_$(1)))
	@cmp -s $$@.new $$@ || cp $$@.new $$@
$$(FF)/$(1).ff: $$(FF)/$(1).lists $$(call csdeps,$$(OBJS_all_$(1))) $$(CSEMA) $$(CSVIEW) $$(ASMS_all_$(1):%=$$(I)/%.dump) $$(if $$(filter csu/crti,$$(ASMS_all_$(1))),$$(I)/csu/crtn.dump) builtins.ff.txt $$(X87B) $$(ARMB) $$(STDBIT) $$(wildcard builtins-$$(GTARGET).ff.txt) $$(ATOMICS) license.ff.txt $$(S2FFDEPS) | $$(FFTEXTT)
	mkdir -p $$(FF)
	cp $$(or $$(LICENSE_$(1)),license.ff.txt) $$(FF)/$(1).ff.txt
	$$(file >$$(FF)/$(1).csunits,$$(foreach o,$$(OBJS_all_$(1)),$$(call csread,$$(o))$$(nl)))
	$$(file >$$(FF)/$(1).rootlist,$$(foreach r,$$(ROOTS_$(1)) $$(if $$(call startms,$(1)),$$(ROOTS_start)),$$(r)$$(nl)))
	# (1800 s: arm's gccrt takes 383 s alone, and past 600 s while three
	# lanes and a ports-check of three slots share the machine, 2026-11-15)
	$$(call cslock,$(1)) $$(RUN) $$(call csmem,$(1)) -t $$(call cstime,$(1),1800) $$(call cstrans,$(1)) $$(call csflags,$(1)) @$$(FF)/$(1).csunits \
	    -- @$$(FF)/$(1).rootlist $$$$(for a in $$(ASMS_all_$(1)); do $(XPRE)objdump -t $$(I)/$$$$a.ref.o | awk '/\*UND\*/ { print $$$$NF }'; done | sort -u) >> $$(FF)/$(1).ff.txt
	echo 'glibc asm:' > $$(FF)/$(1).asm.page.txt
	$$(if $$(ASMS_all_$(1)),$$(S2FFH) $$(filter-out $$(I)/gccq/gccq.s,$$(ASMS_all_$(1):%=$$(I)/%.s)) > $$(FF)/$(1).asm.hdr && sed 's/^/  /' $$(FF)/$(1).asm.hdr >> $$(FF)/$(1).asm.page.txt)
	for a in $$(ASMS_all_$(1)); do \
	    then=; test $$$$a = csu/crti && then="--then $$(I)/csu/crtn$$(SSRC) $$(I)/csu/crtn.dump"; \
	    $$(RUN) -t 60 $$(S2FF) --items $$(foreach p,$$(PLT_$$(GTARGET)),--plt $$(p)) $$(if $$(filter aarch64 x86_64 arm,$$(GTARGET)),$$(foreach z,$$(call with_start,ZEROS,$(1)),--zero $$(z))) $$(I)/$$$$a$$(SSRC) $$(I)/$$$$a.dump $$$$then > $$(FF)/$(1).asm.txt || exit 1; \
	    sed 's/^/  /' $$(FF)/$(1).asm.txt >> $$(FF)/$(1).asm.page.txt; \
	done
	$$(if $$(ASMS_all_$(1)),$$(LAYERS) $$(FF)/$(1).asm.page.txt >> $$(FF)/$(1).ff.txt)
	{ $$(BUILTINS); cat $$(STDBIT) $$(wildcard builtins-$$(GTARGET).ff.txt) $$(ATOMICS); } >> $$(FF)/$(1).ff.txt
	$$(FFTEXT) ff $$(FF)/$(1).ff.txt > $$@
endef
$(foreach m,$(MILESTONES),$(eval $(call milestone,$(m))))

#pccache< asm
# Each asm part, assembled by ttpc alone (with a _start after it; start.S's
# own is its page's), is the
# bytes glibc's compiler made of it, its .text without the padding at its
# end; the fields relocations fill in (relmask.pl) are the linker's, not
# compared, and what it names from elsewhere is a stand-in label after it.
ASMCHECK_riscv64 = $(ASMS_stdio) csu/start
# (aarch64: every asm object of glibc, but crti and crtn, whose .init and
# .fini are not .text)
ASMCHECK_aarch64 = $(filter-out csu/crti csu/crtn,$(ALL_ASM))
# (x86_64: every asm object of glibc, libmvec's too (mathvec/: SSE, AVX2
# and AVX-512 packed floats, isa/x86_64gnu.pl's libmvec groups), but crti
# and crtn (.init and .fini, not .text: s2ff --then makes their ff, the
# milestones run it))
ASMSKIP_x86_64 = csu/crti csu/crtn
ASMCHECK_x86_64 = $(filter-out $(ASMSKIP_x86_64),$(ALL_ASM))
# (arm: as aarch64, every asm object but crti and crtn)
ASMCHECK_arm = $(filter-out csu/crti csu/crtn,$(ALL_ASM))
ASMCHECK ?= $(or $(ASMCHECK_$(GTARGET)),$(ASMS_stdio))
# (made by a make of its own: aarch64's list is all of glibc's asm, which
# this Makefile works out only after this rule)
# csema -l's headers of a program's built file compiled in its own folder
# without -g, its one comment checksrc's (csheaders.sh: curl's libtests.c)
.PHONY: csheaders-check
csheaders-check: $(CSEMA)
	$(RUN) -v 4000000 -t 120 sh csheaders.sh "$(CPRUN) $(abspath $(CSEMA))" $(abspath ../compiler/shared.ff) "$(GLIBC_CC)" $(BUILD)/csheaders
asm-check:
	@$(MAKE) --no-print-directory $(ASMCHECK:%=$(I)/%.asmok)
	@for a in $(ASMCHECK); do cat $(I)/$$a.asmok; done

# one asm part's check: $(I)/x.asmok holds what it found, made only where
# ttpc and glibc's compiler agree. Each name the part uses but does not
# define is a stand-in label, placed at a multiple of 16 as a linked
# object would be (aarch64's ldr x of :lo12:_dl_hwcap2 in
# __arm_za_disable: at 4 mod 8 its field cannot hold it, F-39's range
# check stops). Per target: the instruction of a
# stand-in label (ASMTRAP) and where ttpc's code starts in its output
# (ASMHDR, after the ELF and program headers). relmask.pl knows riscv64's,
# aarch64's and arm's relocations; s2ff.pl reads riscv64's GNU as,
# s2ff-aarch64.pl aarch64's (from the .Ls: SSRC), s2ff-arm.pl arm's
# (S2FF). On aarch64 the bytes start after the padding before the first
# label (s2ff-aarch64.pl --skip: strncmp's nops), and the .s must make
# glibc's own object (the same .text). s2ff reads each .s once (--facts:
# its size, and x86_64's alignment, aarch64's padding), and ttpc's run of one
# part, a tenth of a second, waits for no slot (slot.sh -n): on 2026-10-31
# x86_64's 368 parts waited 5419 s of 6107 s for slots, and read each .s
# three times.
ASMTRAP_riscv64 := ebreak
ASMHDR_riscv64 := 120
ASMTRAP_aarch64 := brk\n    0
ASMHDR_aarch64 := 120
ASMTRAP_arm := udf\n    0
ASMHDR_arm := 84
# x86_64: the first function at its alignment after the headers (s2ff
# --align), the code in the one section the object has (codesec)
ASMTRAP_x86_64 := int3
ASMHDR_x86_64 := 120
ASMTRAP = $(or $(ASMTRAP_$(GTARGET)),$(error asm-check: no ASMTRAP_$(GTARGET) yet))
ASMHDR = $(or $(ASMHDR_$(GTARGET)),$(error asm-check: no ASMHDR_$(GTARGET) yet))
# (x86_64's s2ff also reads isa/x86_64.dec.ff, both x86_64gnu.ff)
$(I)/%.asmok: $(I)/%.dump $(I)/%.bin $(S2FFDEPS) $(SHARED) $(TTPC) | $(FFTEXTT)
	@rm -f $@; a=$(I)/$*; \
	{ $(S2FF) $(if $(filter riscv64,$(GTARGET)),--near) --facts $$a.facts $$a$(SSRC) $$a.dump && printf '_start:\n  $(ASMTRAP)\n  align\n    16\n' && \
	  $(XPRE)objdump -t $$a.ref.o | awk '/\*UND\*/ { printf "%s:\n  $(ASMTRAP)\n  align\n    16\n", $$NF }'; } > $$a.asm.ff.txt || exit 1; \
	$(FFTEXT) ff $$a.asm.ff.txt > $$a.asm.ff; \
	$(RUN) -n -t 60 $(TTPC_RUN) $(SHARED) $$a.asm.ff $$a.asm > $$a.asm.lst || exit 1; \
	size=$$(sed -n 's/^size //p' $$a.facts); test -n "$$size" || exit 1; \
	skip=$(if $(filter aarch64,$(GTARGET)),$$(sed -n 's/^skip //p' $$a.facts),0); \
	hdr=$(if $(filter x86_64,$(GTARGET)),$$(sed -n 's/^align //p' $$a.facts | awk '{ print int(($(ASMHDR) + $$1 - 1) / $$1) * $$1 }'),$(ASMHDR)); \
	sec=$(call codesec,$$a.ref.o); \
	$(if $(filter aarch64 x86_64,$(GTARGET)),$(XPRE)objcopy -O binary -j $$sec $(if $(filter libgcc/%,$*),$(LOBJ)/$(patsubst libgcc/%,%,$*),$(OBJ)/$*).o $$a.glibc.bin && \
	    cmp -s $$a.glibc.bin $$a.bin || { echo "asm-check: $*: the .s does not make glibc's object"; exit 1; };) \
	$(XPRE)objdump -r $$a.ref.o > $$a.relocs; \
	tail -c +$$((skip + 1)) $$a.bin | head -c $$size > $$a.want.raw; \
	tail -c +$$((hdr + 1)) $$a.asm | head -c $$size > $$a.got.raw; \
	perl relmask.pl $$a.relocs $$a.want.raw $$skip $$sec > $$a.want || exit 1; \
	perl relmask.pl $$a.relocs $$a.got.raw $$skip $$sec > $$a.got || exit 1; \
	cmp $$a.got $$a.want || exit 1; \
	echo "asm-check: $*: ttpc and glibc's compiler agree ($$size bytes)" > $@

# asmcfi-check, the frames' asm-check: each asm part of asm-check's list
# and libgcc's (LIBGCC_ASMCHECK), as the asm checks made it (its .asm.ff, its
# facts), built again by ttpc with -g, which writes the frames of its asm
# functions from their cfi and ehabi words (asmcfi.pl), against the frames
# of glibc's compiler's object, per function (cficheck.pl): on riscv64,
# x86_64 and aarch64 each FDE (where it starts, where it ends, its rows as
# readelf decodes them), on arm each EHABI entry (where it starts, its
# unwinding instructions). ASMCFIKNOWN_<target>: parts known to differ,
# not checked. riscv64: libgcc's save-restore.S, whose __riscv_save_*
# return to t0 (.cfi_return_column, a CIE of its own: no cfi word says it,
# s2ff leaves their frames out). x86_64: where a second procedure starts
# inside an asm function, at no entry block (a .cfi_endproc and
# .cfi_startproc between two instructions: clone.S's and clone3.S's child,
# setcontext.S's __start_context's .L label, libgcc's morestack.S's
# __morestack, whose .cfi_personality and .cfi_lsda have no word either):
# ttpc's procedure is the asm function, its rows go on in its FDE.
ASMCFIKNOWN_riscv64 := libgcc/save-restore
ASMCFIKNOWN_x86_64 := misc/clone misc/clone3 stdlib/setcontext libgcc/morestack
# glibc's (asmcfi-check, after asm-check) and libgcc's (libgcc-asmcfi-check,
# after libgcc-asm-check) apart, as their asm checks are.
ASMCFICHECK = $(filter-out $(ASMCFIKNOWN_$(GTARGET)),$(ASMCHECK))
LIBGCC_ASMCFICHECK = $(filter-out $(ASMCFIKNOWN_$(GTARGET)),$(LIBGCC_ASMCHECK:%=libgcc/%))
# (a make of its own, as asm-check's: libgcc's list comes after this rule)
asmcfi-check: asm-check
	@$(MAKE) --no-print-directory $(ASMCFICHECK:%=$(I)/%.cfiok)
	@for a in $(ASMCFICHECK); do cat $(I)/$$a.cfiok; done
libgcc-asmcfi-check: libgcc-asm-check
	@$(MAKE) --no-print-directory $(LIBGCC_ASMCFICHECK:%=$(I)/%.cfiok)
	@for a in $(LIBGCC_ASMCFICHECK); do cat $(I)/$$a.cfiok; done
$(I)/%.cfiok: $(I)/%.asmok cficheck.pl
	@rm -f $@; a=$(I)/$*; \
	$(RUN) -n -t 60 $(TTPC_RUN) -g $(SHARED) $$a.asm.ff $$a.asmg > $$a.asmg.lst || exit 1; \
	size=$$(sed -n 's/^size //p' $$a.facts); test -n "$$size" || exit 1; \
	skip=$(if $(filter aarch64,$(GTARGET)),$$(sed -n 's/^skip //p' $$a.facts),0); \
	hdr=$(if $(filter x86_64,$(GTARGET)),$$(sed -n 's/^align //p' $$a.facts | awk '{ print int(($(ASMHDR) + $$1 - 1) / $$1) * $$1 }'),$(ASMHDR)); \
	perl cficheck.pl $(XPRE)readelf $(GTARGET) $$a.ref.o $$skip $$a.asmg $$hdr $$size > $$a.cfi || { echo "asmcfi-check: $*:"; cat $$a.cfi; exit 1; }; \
	echo "asmcfi-check: $*: ttpc's frames are glibc's compiler's ($$(head -1 $$a.cfi))" > $@
.PHONY: asmcfi-check libgcc-asmcfi-check

#pccache> asm
# progs/strlen.ff includes string.ff from its own folder, so both go there
strlen-check: $(FF)/string.ff progs/strlen.ff asm-check
	cp progs/strlen.ff $(FF)/strlen-prog.ff
	$(RUN) -t 120 $(TTPC_RUN) $(SHARED) $(FF)/strlen-prog.ff $(FF)/strlen-prog > $(FF)/strlen-prog.lst
	s=0; $(RUN) -t 30 qemu-riscv64 -cpu rv64,v=false $(FF)/strlen-prog || s=$$?; test $$s -eq 12
	@echo "strlen-check: glibc's strlen, generic C (-cpu rv64,v=false): 12"
	s=0; $(RUN) -t 30 qemu-riscv64 $(FF)/strlen-prog || s=$$?; test $$s -eq 12
	@echo "strlen-check: with V its resolver picks glibc's vector asm: 12"

# A test program in C, progs/NAME.c, built two ways: with gcc against
# libc.a (glibc's own startup, no builtins: each call reaches glibc), and
# through c2ff --program, with ttpc against the milestone of that name
# (each takes in the ones before it), included as the folder NAME (the
# files of what the program reaches, read lazily). Both run with V and without; all
# four must exit with the status on the first line of progs/NAME.expect
# ("exit N") and print the rest of it.
# (x86_64's gnuc with libm.a too: gcc calls fma and fmaf there, which it
# makes no instruction of without FMA, as glibc's own libm is built)
REFLIBS_gnuc_x86_64 = $(OBJ)/math/libm.a
# (arm's too: its glibc is built for vfpv3-d16, where gcc calls fma and
# fmaf, whose ifunc takes VFPv4's vfma where the CPU has it)
REFLIBS_gnuc_arm = $(OBJ)/math/libm.a
CRTBEGIN = $(shell $(GLIBC_CC) -print-file-name=crtbeginT.o)
CRTEND = $(shell $(GLIBC_CC) -print-file-name=crtend.o)

$(FF)/%.ref $(FF)/%.map &: progs/%.c $(OBJ)/libc.a
	mkdir -p $(FF)
	$(RUN) -t 120 $(GLIBC_CC) -O2 -fno-builtin $(PROGFLAGS) $(CFLAGS_$*) -c $< -o $(FF)/$*.ref.o
	$(RUN) -t 120 $(GLIBC_CC) -static -nostdlib -Wl,-Map=$(FF)/$*.map -o $(FF)/$*.ref $(OBJ)/csu/crt1.o $(OBJ)/csu/crti.o $(CRTBEGIN) \
	    $(FF)/$*.ref.o -Wl,--start-group $(OBJ)/libc.a $(REFLIBS_$*_$(GTARGET)) -lgcc -lgcc_eh -Wl,--end-group $(CRTEND) $(OBJ)/csu/crtn.o

# what a milestone's program links of glibc (aarch64's milestones)
$(FF)/%.objs.mk: $(FF)/%.map linkobjs.pl allobjs.pl | $(MKIT)
	MKI="$(MKI)" perl linkobjs.pl $* $(FF)/$*.map $(OBJ) $(GLIBC_SRC) > $@

# A milestone as a folder that a program includes lazily (FFSPLIT, ffsplit.pl
# in ff): a file per page and index.ff, the file of each name; ttpc reads
# only the files of what the program reaches.
$(FF)/%/index.ff: $(FF)/%.ff | $(FFSPLITT)
	rm -rf $(FF)/$*
	$(RUN) -n -t 120 $(FFSPLIT) $(FF)/$*.ff.txt $(FF)/$*

# A program: its .i (gcc -E), csema -l of it from main (-P: a program's
# names, -T: its own _start, -I: its tree's index); clang's AST of it only
# for a round trip of its own (progrt) and c2ff-crosscheck.
.NOTINTERMEDIATE: $(FF)/%-prog.i $(FF)/%-prog.json
$(FF)/gccrt-prog.i: progs/gccrt-fixed.h progs/gccrt-fixedops.h
$(FF)/%-prog.i: progs/%.c | $(CPP) $(PREDEF)
	mkdir -p $(FF)
	$(RUN) -t 60 $(CPRUN) $(CPPI) --predef=$(PREDEF) -E $(PROGFLAGS) $< -o $@
$(FF)/%-prog.json: $(FF)/%-prog.i clang-prelude.h
	$(RUN) -t 120 $(C2FF_CLANG) -x c -include clang-prelude.h $(PROGCLANG_$(GTARGET)) -Xclang -ast-dump=json \
	    -fsyntax-only --target=$(CTARGET) $(PROGFLAGS) -std=gnu11 -w $< > $@
progstart = $(if $(filter $(1),$(OWNSTART)),1,$(if $(call startms,$(1)),,1))
$(FF)/%-prog.ff: $(FF)/%-prog.i $(CSEMA) $(CSVIEW) | $(FFTEXTT)
	$(RUN) -v 9000000 -t 300 $(CPRUN) $(CSEMA) -l -t $(GTARGET) -s "$(GLIBC_SRC)" -S ../compiler/shared.ff -P $* $(if $(call progstart,$*),-T) \
	    $(if $(filter $*,$(INDEXED)),-I $(FF)/$*/index.ff) $< main $(PROGROOTS_$*) > $(FF)/$*-prog.ff.txt
	$(FFTEXT) ff $(FF)/$*-prog.ff.txt > $@
# (a program that names a record of its tree's it only declares, unwind's
# struct _Unwind_Context: c2ff reads the tree's index and types, --index)
INDEXED := unwind
$(INDEXED:%=$(FF)/%-prog.ff): $(FF)/%-prog.ff: $(FF)/%/index.ff

$(FF)/%-prog: $(FF)/%-prog.ff $(FF)/%/index.ff $(TTPC) $(SHARED)
	$(RUN) -t 900 $(TTPC_RUN) $(TTPCFLAGS_$*) $(SHARED) $< $@ > $@.lst

# what a check expects: progs/NAME.expect, or progs/NAME.<target>.expect
# where the target's glibc differs (soft-fp's NaNs: riscv64 makes them
# canonical, aarch64 and x86_64 keep a NaN's payload, x86_64's sign is 1;
# gnuc: riscv64's program hashes its asm statements' results too; x86_64's
# gccrt: qemu's, whose SSE makes a positive default NaN where the hardware's
# is negative: natively ttpc's and gcc's programs agree with each other too)
expect = $(firstword $(wildcard progs/$(1).$(GTARGET).expect) progs/$(1).expect)

define check
$(1)-check: $$(FF)/$(1).ref $$(FF)/$(1)-prog $$(call expect,$(1)) $(if $(filter riscv64 aarch64,$(GTARGET)),asm-check)
	@want=$$$$(head -n 1 $$(call expect,$(1)) | cut -d" " -f2); \
	tail -n +2 $$(call expect,$(1)) > $$(FF)/$(1).want; \
	for b in $(1).ref $(1)-prog; do \
	    for cpu in $$(CPUS); do \
	        s=0; $$(RUN) -t 60 $$(if $$(RUNENV_$(1)),env $$(RUNENV_$(1))) qemu-$$(GTARGET) -cpu $$$$cpu $$(FF)/$$$$b $$(RUN_$(1)) > $$(FF)/$$$$b.out || s=$$$$?; \
	        test $$$$s -eq $$$$want || { echo "$(1)-check: $$$$b on $$$$cpu: exit status $$$$s, not $$$$want"; exit 1; }; \
	        cmp -s $$(FF)/$$$$b.out $$(FF)/$(1).want || { echo "$(1)-check: $$$$b on $$$$cpu: wrong output"; diff $$(FF)/$$$$b.out $$(FF)/$(1).want | head; exit 1; }; \
	    done; \
	done; \
	echo "$(1)-check: gcc + libc.a and ttpc + glibc in ff agree$(comma)$(if $(filter riscv64,$(GTARGET)), with V and without,) on $(GTARGET) ($$(CPUS)): exit $$$$want"
.PHONY: $(1)-check
endef
$(foreach m,$(MILESTONES),$(eval $(call check,$(m))))

# -O (ttpc's peephole, ../compiler/gen/patches/opt.pl): each milestone's
# program built with -O (NAME-prog-O), against the same expect as its check;
# check-O: every milestone of the target (riscv64's MILESTONES, else LINKED).
$(FF)/%-prog-O: $(FF)/%-prog.ff $(FF)/%/index.ff $(TTPC) $(SHARED)
	$(RUN) -t 900 $(TTPC_RUN) -O $(TTPCFLAGS_$*) $(SHARED) $< $@ > $@.lst
define checkO
$(1)-check-O: $$(FF)/$(1)-prog-O $$(FF)/$(1)-prog $$(call expect,$(1))
	@want=$$$$(head -n 1 $$(call expect,$(1)) | cut -d" " -f2); \
	tail -n +2 $$(call expect,$(1)) > $$(FF)/$(1).want; \
	for cpu in $$(CPUS); do \
	    s=0; $$(RUN) -t 60 $$(if $$(RUNENV_$(1)),env $$(RUNENV_$(1))) qemu-$$(GTARGET) -cpu $$$$cpu $$(FF)/$(1)-prog-O $$(RUN_$(1)) > $$(FF)/$(1)-prog-O.out || s=$$$$?; \
	    test $$$$s -eq $$$$want || { echo "$(1)-check-O: on $$$$cpu: exit status $$$$s, not $$$$want"; exit 1; }; \
	    cmp -s $$(FF)/$(1)-prog-O.out $$(FF)/$(1).want || { echo "$(1)-check-O: on $$$$cpu: wrong output"; diff $$(FF)/$(1)-prog-O.out $$(FF)/$(1).want | head; exit 1; }; \
	done; \
	echo "$(1)-check-O: ttpc -O + glibc in ff as gcc + libc.a on $(GTARGET) ($$(CPUS)): exit $$$$want, $$$$(wc -c < $$(FF)/$(1)-prog-O) bytes, without -O $$$$(wc -c < $$(FF)/$(1)-prog)"
.PHONY: $(1)-check-O
endef
$(foreach m,$(MILESTONES),$(eval $(call checkO,$(m))))
CHECKO_MS := $(if $(filter riscv64,$(GTARGET)),$(MILESTONES),$(LINKED))
check-O: $(CHECKO_MS:%=%-check-O)
.PHONY: check-O

#pccache< rt
# The round trip, the other proof of "exact": the C functions of a milestone,
# written back as C from its ff (FF2C, ff2c.pl in ff, which reads ff as ttpc
# does), have the AST of glibc's own, each against its .i's (roundtrip.pl). The
# addresses of asm functions, which have no C type in ff, are let through.
$(FF)/%.rt.c $(FF)/%.rt.names &: $(FF)/%.ff | $(FF2CT)
	$(RUN) -n -t 300 $(FF2C) --target $(GTARGET) $(FF)/$*.ff.txt $(FF)/$*.rt.c $(FF)/$*.rt.names

# (x86_64's with SSE4.2: the builtins of gcc's intrinsics that strcspn-sse4's C calls)
RTFLAGS_x86_64 := -msse4.2
RTFLAGS_arm := -ffixed-point
# (aarch64's with aarch64.h: libgcc's unwinder calls gcc's builtins clang has not)
RTFLAGS_aarch64 := -include ../libgcc/aarch64.h
# (arm's libgcc defines the __sync functions, clang's builtins: __Sync_
# in the C clang reads, __sync_ in its AST again, as clangfix.pl and the
# units' rule, $(LI)/%.json)
$(FF)/%.rt.json: $(FF)/%.rt.c
	$(if $(filter arm,$(GTARGET)),sed -i 's/\b__sync_/__Sync_/g' $<)
	$(RUN) -t 600 $(C2FF_CLANG) -x c -include clang-prelude.h -Xclang -ast-dump=json -fsyntax-only --target=$(CTARGET) $(PROGFLAGS) $(RTFLAGS_$(GTARGET)) -std=gnu11 -w \
	    -Wno-error=incompatible-function-pointer-types -Wno-error=int-conversion $< > $@
	$(if $(filter arm,$(GTARGET)),sed -i 's/"__Sync_/"__sync_/g' $@)

# (each unit through its cache, $(I)/<unit>.rtn, beside its .json)
define roundtrip
$(1)-roundtrip: $$(FF)/$(1).rt.json $$(FF)/$(1).rt.names roundtrip.pl $$(OBJS_all_$(1):%=$$(I)/%.rtn) | $$(HEADERST) $$(ROUNDTRIPT)
	$$(file >$$(FF)/$(1).jsons,$$(foreach o,$$(OBJS_all_$(1)),$$(I)/$$(o).json$$(nl)))
	$$(RUN) -t 900 $$(ROUNDTRIP) --target $$(GTARGET) --cached $$(FF)/$(1).rt.names $$(FF)/$(1).rt.json @$$(FF)/$(1).jsons
	$$(RUN) -n -t 300 $$(HEADERS) $$(FF)/$(1).rt.c $$(FF)/$(1).rt.names
.PHONY: $(1)-roundtrip
endef
$(foreach m,$(MILESTONES),$(eval $(call roundtrip,$(m))))
#pccache> rt
# All of glibc: every function and global of its page (make FF/glibc.ff first;
# in a BUILD of all of glibc), a unit at a time (../compiler/gen/rtall.sh), which
# keeps no AST on disk: RTDIR gets each file's normal forms, its report the
# differences. RTPAGE and RTUNITS: another build's page, read only.
# The rule (the user, 2026-11-04): run this on every change to csema (the translator),
# before that merge goes into ports. It stays a target of its own, not a step of
# ports-check (5 to 6 minutes once it has a slot).
# It passes when the differences are exactly its list, rtknown-$(GTARGET).txt
# (a judged name, its digest, kind and reason: ../compiler/gen/rtknown.pl), and
# fails naming each new one and each listed one that no longer differs. riscv64's
# and aarch64's lists are here; x86_64's and arm's come from A-x86 and A-arm:
# without a list every difference is new.
RTPAGE ?= $(FF)/glibc.ff.txt
RTUNITS ?= $(FF)/glibc.units
RTDIR ?= $(BUILD)/rt
RTJOBS ?= 4
RTKNOWN ?= rtknown-$(GTARGET).txt
glibc-roundtrip:
	@CLANGB="$(C2FF_CLANG) -x c -include clang-prelude.h -Xclang -ast-dump=json -fsyntax-only --target=$(CTARGET) $(PROGFLAGS) $(RTFLAGS_$(GTARGET)) -std=gnu11 -w -Wno-error=incompatible-function-pointer-types -Wno-error=int-conversion" \
	CLANGU="$(CLANG_AST) $(if $(filter aarch64,$(GTARGET)),$(RTFLAGS_aarch64))" \
	CLANGL="$(C2FF_CLANG) -x c -include clang-prelude.h $(LCLANG_$(GTARGET)) -Xclang -ast-dump=json -fsyntax-only --target=$(CTARGET) -std=gnu23 -fgnu89-inline -w" \
	CLANGFIX='$(subst ','\'',$(CLANGFIX))' CLANGVEC="$(CLANGVEC)" CLANGVECPL=clangvec.pl \
	$(SLOT) -t $(or $(RTSECS),14400) sh ../compiler/gen/rtall.sh -j $(RTJOBS) -t $(GTARGET) -k $(RTKNOWN) -u $(RTUNITS) $(RTPAGE) $(RTDIR)

.PHONY: strlen-check asm-check glibc-roundtrip

# The text items of byte arrays in globals that are also a name the tree
# defines (../compiler/gen/textnames.pl): each one judged in
# textnames-known.txt, a new one fails. Each tree of FF on its own (a
# milestone's page and its programs), all of glibc in ff (FF/glibc) as one,
# where they are made.
textnames-check:
	@ok=1; for f in $(wildcard $(FF)/*.ff); do \
	    out=$$(perl ../compiler/gen/textnames.pl -k textnames-known.txt $$f) || { echo "$$out" | grep '^NEW' | sed "s|^|$$f: |"; ok=; }; \
	done; \
	if test -e $(FF)/glibc/index.ff; then \
	    out=$$(perl ../compiler/gen/textnames.pl -k textnames-known.txt $(FF)/glibc/*.ff) || { echo "$$out" | grep '^NEW' | sed "s|^|$(FF)/glibc: |"; ok=; }; \
	fi; \
	echo "textnames-check: $(words $(wildcard $(FF)/*.ff)) trees$(if $(wildcard $(FF)/glibc/index.ff), and all of glibc in ff)$$(test -n "$$ok" && echo ", none not judged")"; test -n "$$ok"
.PHONY: textnames-check

# The data of all of glibc (datacheck.pl): the bytes ttpc emits for each
# global and static that gcc's objects of glibc define, against gcc's, a
# word that is an address by what it points to. The round trip checks the
# ff against the C; this, what ttpc makes of the ff. Its program
# (DCDIR/all.i, datacheck.pl --program) takes the address of every global
# of glibc's in ff by main's code, but of what reaches a name csema left
# out or DCSKIP (what ttpc cannot compile yet), so ttpc (-g, its .symtab)
# compiles all of glibc that reaches: each global, and the statics of each
# function it reaches. DCFF: another build's FF, read only (its glibc.ff.txt,
# glibc/index.ff, glibc.statics, glibc.csema.err). It passes when the
# differences are exactly its list, dcknown-$(GTARGET).txt (a judged name,
# its digest, kind and reason), and fails naming each new one and each
# listed one that no longer differs. Needs all of glibc in ff: a target of
# its own, run before ports goes into main (the root's make datacheck).
#   make GTARGET=x86_64 BUILD=... datacheck [DCFF=another build's FF] csround12-check dotcall-check
DCFF ?= $(FF)
DCDIR ?= $(BUILD)/datacheck
DCKNOWN ?= dcknown-$(GTARGET).txt
# reachall: a program whose main takes the address of every root of glibc's
# page (glibc.roots) by its ff name (reachall.pl), so ttpc compiles all of
# glibc in ff, functions too (datacheck takes the globals and leaves out what
# ttpc cannot compile): a name of the tree that stops ttpc (an unknown
# function, a leaf of C that names no value) stops it, where only programs
# that reach it would (tsearch's trecurse, "unknown function: action", which
# no milestone reached: csema's typelocal gap passed two ports-checks).
# ports-check's whole-<target> step, every target.
$(FF)/reachall-prog.ff: reachall.pl $(FF)/glibc/index.ff $(FF)/glibc.roots | $(FFTEXTT)
	$(FFTEXT) txt $(FF)/glibc/index.ff > $(FF)/glibc-index.ff.txt
	perl reachall.pl $(FF)/glibc.roots $(FF)/glibc-index.ff.txt > $(FF)/reachall-prog.ff.txt
	$(FFTEXT) ff $(FF)/reachall-prog.ff.txt > $@
$(FF)/reachall: $(FF)/reachall-prog.ff $(FF)/glibc/index.ff $(TTPC) $(SHARED)
	$(RUN) -t 3600 $(TTPC_RUN) $(SHARED) $< $@ > $@.lst
reachall-check: $(FF)/reachall
	@# (each name of the root lists, GLIBC_ROOTLIST, a root of the built folder and defined in it: a
	@# list newer than the folder fails here, as LIBGCC_TI's and ROOTS_ti's names would have, glibc.lists)
	@printf '%s\n' $(GLIBC_ROOTLIST) | sort -u > $(FF)/rootlist.want; \
	sed -n "s/^    \(.*[^']\)'\{0,1\}:$$/\1/p" $(FF)/glibc-index.ff.txt | sort -u > $(FF)/rootlist.have; \
	m=$$(sort -u $(FF)/glibc.roots | comm -23 $(FF)/rootlist.want - | tr '\n' ' '); \
	test -z "$$m" || { echo "reachall-check: not in glibc.roots (a list newer than the folder): $$m"; exit 1; }; \
	m=$$(comm -23 $(FF)/rootlist.want $(FF)/rootlist.have | tr '\n' ' '); \
	test -z "$$m" || { echo "reachall-check: the root lists name what glibc in ff does not define: $$m"; exit 1; }; \
	for f in $$(sed -n 's/^      \(.*\.ff\)$$/\1/p' $(FF)/glibc-index.ff.txt | sort -u); do $(FFTEXT) txt $(FF)/glibc/$$f; done > $(FF)/rootlist.defs.txt; \
	m=$$(awk 'NR == FNR { w[$$1] = 1; next } { match($$0, /^ */); d = RLENGTH; t = substr($$0, d + 1) } \
	    cur != "" && d <= cd { if (!nk || last == "comment") bad[cur] = 1; cur = "" } \
	    cur != "" && d == cd + 2 { nk++; last = t } \
	    cur == "" && t ~ /:$$/ { n = substr(t, 1, length(t) - 1); sub(/\047$$/, "", n); if ((n in w) && !(n in seen)) { seen[n] = 1; cur = n; cd = d; nk = 0; last = "" } } \
	    END { if (cur != "" && !nk) bad[cur] = 1; for (n in bad) printf "%s ", n }' $(FF)/rootlist.want $(FF)/rootlist.defs.txt); \
	test -z "$$m" || { echo "reachall-check: the root lists name what glibc in ff only declares (no body after its comment) or leaves empty: $$m"; exit 1; }
	@s=0; $(RUN) -t 60 qemu-$(GTARGET) $(FF)/reachall > $(FF)/reachall.out || s=$$?; \
	test $$s -eq 0 || { echo "reachall-check: exit status $$s, not 0"; exit 1; }; \
	echo "reachall-check: ttpc compiles all of glibc in ff on $(GTARGET): $$(grep -c '& address' $(FF)/reachall-prog.ff.txt) roots, exit 0"
.PHONY: reachall-check
# the csema programs of ALLPROGS that ports-check's whole-<target> runs on all
# of glibc in ff, against gcc's output (each a fault of csema's translation)
PC_CSPROGS := typecall typeuse typelocal iatext vecinit atomshr atomneg
# what ttpc cannot compile yet: it stops, mostly without the function's
# name; each a definition's name of glibc.ff.txt, what reaches it is left out
# (none now: x86_64's sincosf_poly and sinf_poly, v2df_t's arithmetic, since
# ../compiler/gen/patches/vecops.pl)
DCSKIP_x86_64 :=
DCSKIP := $(DCSKIP_$(GTARGET))
# (made again where it is older than the index: glibc in ff made since, its
# globals another set; the index not a prerequisite, which would make it)
DCSTALE = $(shell test -e $(DCDIR)/all.i && test $(DCFF)/glibc/index.ff -nt $(DCDIR)/all.i && echo FORCE)
$(DCDIR)/all.i: datacheck.pl $(if $(wildcard $(DCFF)/glibc/index.ff),,$(FF)/glibc/index.ff) $(OBJ)/libc.a $(DCSTALE)
	mkdir -p $(DCDIR)
	perl allobjs.pl $(OBJ) > $(DCDIR)/objs
	perl datacheck.pl --target $(GTARGET) $(DCSKIP:%=--skip %) --program $(DCFF) $(OBJ) $(DCDIR)/objs > $@
$(DCDIR)/all.ff: $(DCDIR)/all.i $(CSEMA) $(CSVIEW) | $(FFTEXTT)
	ln -sfn $(abspath $(DCFF))/glibc $(DCDIR)/glibc
	$(RUN) -v 9000000 -t 600 $(CPRUN) $(CSEMA) -l $(CSFLAGS) -P glibc -I $(DCFF)/glibc/index.ff -J $(DCFF)/glibc.statics -T \
	    -O $< -- main > $(DCDIR)/all.ff.txt
	$(FFTEXT) ff $(DCDIR)/all.ff.txt > $@
# (and on the folder of glibc in ff the program reads lazily: its index)
$(DCDIR)/all: $(DCDIR)/all.ff $(DCFF)/glibc/index.ff $(TTPC) $(SHARED)
	$(RUN) -v 8000000 -t 1800 $(TTPC_RUN) -g $(SHARED) $< $@ > $@.lst
datacheck: $(DCDIR)/all datacheck.pl
	@perl datacheck.pl --target $(GTARGET) --index $(DCFF)/glibc/index.ff --known $(DCKNOWN) --report $(DCDIR)/report $(DCDIR)/all $(OBJ) $(DCDIR)/objs
.PHONY: datacheck

# The licenses (../compiler/tools/licenses.ff, LICENSES; gen/licenses.pl
# behind fftext-crosscheck): glibc's trees here (their
# pages' licenses: builtins, atomics), and of a milestone its tree, its
# folder (each file and the index) and its program, each with its license
# at its root and every page made from source with the license of each
# file it is made of. glibc-licenses checks every milestone made.
# (its SPDX ids are gen/spdx.txt of the folder it runs in, else --spdx's:
# the Perl finds them beside itself)
LICENSES = $(CPRUN) $(abspath $(LICENSEST)) --spdx ../compiler/gen/spdx.txt
LICENSES_PL := perl ../compiler/gen/licenses.pl
licenses: | $(LICENSEST)
	$(LICENSES) --fragment builtins.ff.txt stdbit.ff.txt stdbit128.ff.txt atomics.ff.txt $(wildcard atomics-*.ff.txt)
	$(LICENSES) license.ff.txt license-libgcc.ff.txt ../libgcc/license.ff.txt progs/strlen.ff
define licenses
$(1)-licenses: $$(FF)/$(1).ff $$(FF)/$(1)/index.ff $$(FF)/$(1)-prog.ff | $$(LICENSEST)
	$$(LICENSES) --pages $$(FF)/$(1).ff $$(FF)/$(1)/*.ff
	$$(LICENSES) $$(FF)/$(1)-prog.ff
.PHONY: $(1)-licenses
endef
$(foreach m,$(MILESTONES),$(eval $(call licenses,$(m))))
glibc-licenses: licenses $(MILESTONES:%=%-licenses)
.PHONY: licenses glibc-licenses
# fftext-crosscheck: fftext and licenses in ff (FFTEXT, LICENSES) against
# gen/fftext.pl and licenses.pl, which they replace here: every page of
# this BUILD that fftext made (each X.ff.txt with its X.ff beside it, in
# FF, I, DCDIR and the tests' TBUILD/ff), both ways (ff of the text, txt
# of the .ff), and each call of licenses here (licenses, and those of each
# milestone and of libgcc made): output, messages and exit status byte for
# byte. Run it before ports goes into main, with the other cross-checks.
FFX := $(BUILD)/fftext-crosscheck
FFXCMP = s=0; $(1) > $$d/p.out 2> $$d/p.err || s=$$?; echo "exit $$s" >> $$d/p.err; \
	s=0; $(2) > $$d/f.out 2> $$d/f.err || s=$$?; echo "exit $$s" >> $$d/f.err; \
	cmp -s $$d/p.out $$d/f.out && cmp -s $$d/p.err $$d/f.err || { echo "fftext-crosscheck: $(3) is not the Perl's ($$d)"; exit 1; }
FFXLIC = $(call FFXCMP,$(LICENSES_PL) $(1),$(LICENSES) $(1),licenses $(1)); n=$$((n + 1))
# csema's dev C built by gcc (tools/dev/cs and c/, as mk.sh -n builds it)
# against the ttpc-built csema (CSEMA): all of glibc's page as csema writes
# it, byte for byte, and its statics, on the BUILD's glibc.ff (read only; the
# run's heap, statics and page in CSX). An uninitialized read or an overrun in
# the dev C shows here (2026-11-22: cs_spec's used, other with lists). About
# 25 minutes and 8 GB a target.
CSX = $(BUILD)/csx
csema-crosscheck:
	@test -s $(FF)/glibc.ff.txt && test -s $(FF)/glibc.statics || { echo "csema-crosscheck: no glibc.ff.txt in $(FF)"; exit 1; }
	@mkdir -p $(CSX) && cp ../compiler/tools/dev/cs/* ../compiler/tools/dev/c/c.h ../compiler/tools/dev/c/c.c ../compiler/tools/dev/c/cpr.c $(CSX)/ \
	    && cd $(CSX) && gcc -O1 -w -o csema shim.c c.c cs.c csema_main.c
	@cp $(if $(LIBGCC_glibc),license-libgcc.ff.txt,license.ff.txt) $(CSX)/glibc.ff.txt
	@$(call cslock,glibc) $(SLOT) $(call csmem,glibc) -t $(call cstime,glibc,3600) $(CSX)/csema -l $(CSFLAGS) -M $(CSX)/glibc.heap $(call csheap,glibc) -k @$(FF)/glibc.asmnames -K $(CSX)/glibc.statics $(foreach z,$(ZEROS_glibc),-Z $(z)) $(foreach w,$(WEAKS_glibc),-W $(w)) $(foreach w,$(WITH_glibc),--with $(w)) \
	    @$(FF)/glibc.csunits -- @$(FF)/glibc.roots >> $(CSX)/glibc.ff.txt 2> $(CSX)/glibc.csema.err || { tail -5 $(CSX)/glibc.csema.err; exit 1; }
	@n=$$(wc -c < $(CSX)/glibc.ff.txt); cmp -n $$n $(CSX)/glibc.ff.txt $(FF)/glibc.ff.txt \
	    && tail -c +$$((n + 1)) $(FF)/glibc.ff.txt | head -1 | grep -qx 'glibc asm:' \
	    && cmp $(CSX)/glibc.statics $(FF)/glibc.statics \
	    || { echo "csema-crosscheck: gcc's csema and the ttpc-built one write other pages of all of glibc ($(GTARGET)): $(CSX)"; exit 1; }
	@echo "csema-crosscheck: gcc's csema and the ttpc-built one write the same page of all of glibc ($(GTARGET)) and the same statics"
.PHONY: csema-crosscheck
fftext-crosscheck: | $(FFTEXTT) $(LICENSEST)
	@set -e; d=$(FFX); mkdir -p $$d; n=0; \
	for f in $$(find $(wildcard $(FF) $(I) $(DCDIR) $(TBUILD)/ff) -name '*.ff.txt' | sort); do test -e $${f%.txt} || continue; \
	    $(call FFXCMP,perl ../compiler/gen/fftext.pl ff $$f,$(FFTEXT) ff $$f,fftext ff $$f); \
	    $(call FFXCMP,perl ../compiler/gen/fftext.pl txt $${f%.txt},$(FFTEXT) txt $${f%.txt},fftext txt $${f%.txt}); \
	    n=$$((n + 1)); done; \
	test $$n -gt 0 || { echo "fftext-crosscheck: no page of fftext's in $(BUILD)"; exit 1; }; \
	echo "fftext-crosscheck: fftext as fftext.pl on $$n pages of $(BUILD), both ways"; \
	n=0; $(call FFXLIC,--fragment builtins.ff.txt stdbit.ff.txt stdbit128.ff.txt atomics.ff.txt $(wildcard atomics-*.ff.txt)); \
	$(call FFXLIC,license.ff.txt license-libgcc.ff.txt ../libgcc/license.ff.txt progs/strlen.ff); \
	for m in $(MILESTONES); do test -e $(FF)/$$m-prog.ff && test -e $(FF)/$$m/index.ff || continue; \
	    $(call FFXLIC,--pages $(FF)/$$m.ff $(FF)/$$m/*.ff); $(call FFXLIC,$(FF)/$$m-prog.ff); done; \
	if test -e $(FF)/libgcc/index.ff; then $(call FFXLIC,--pages $(FF)/libgcc.ff $(FF)/libgcc/*.ff); fi; \
	echo "fftext-crosscheck: licenses as licenses.pl in $$n calls"
.PHONY: fftext-crosscheck
# ffsplit-crosscheck: ffsplit in ff (FFSPLIT) against gen/ffsplit.pl, which
# it replaces here: every tree of this BUILD that the build split into a
# folder (each X.ff.txt in FF with X/index.ff beside it: the milestones, all
# of glibc, libgcc; and units' page), both into folders of FSX: every file,
# the messages and the exit status byte for byte. The Perl takes a minute
# and 1 GB on a milestone, so each of its runs takes a slot. Run it before
# ports goes into main, with the other cross-checks.
FSX := $(BUILD)/ffsplit-crosscheck
ffsplit-crosscheck: | $(FFSPLITT)
	@set -e; rm -rf $(FSX); mkdir -p $(FSX); d=$(FSX); n=0; k=0; \
	for f in $$(ls $(FF)/*.ff.txt $(FF)/units/page.ff.txt 2> /dev/null | sort); do m=$${f%.ff.txt}; test "$$f" != $(FF)/units/page.ff.txt || m=$(FF)/units/tree; \
	    test -e $$m/index.ff || continue; rm -rf $(FSX)/p $(FSX)/f; \
	    s=0; $(RUN) -t 600 $(FFSPLIT_PL) $$f $$d/p > $$d/p.out 2> $$d/p.err || s=$$?; echo "exit $$s" >> $$d/p.err; \
	    s=0; $(RUN) -n -t 120 $(FFSPLIT) $$f $$d/f > $$d/f.out 2> $$d/f.err || s=$$?; echo "exit $$s" >> $$d/f.err; \
	    sed -i '/^slot\.sh: /d' $$d/p.err $$d/f.err; \
	    diff -r $$d/p $$d/f > /dev/null && cmp -s $$d/p.out $$d/f.out && cmp -s $$d/p.err $$d/f.err || { echo "ffsplit-crosscheck: ffsplit $$f is not ffsplit.pl's ($$d)"; exit 1; }; \
	    n=$$((n + 1)); k=$$((k + $$(ls $$d/f | wc -l))); done; \
	test $$n -gt 0 || { echo "ffsplit-crosscheck: no tree split into a folder in $(FF)"; exit 1; }; \
	rm -rf $(FSX)/p $(FSX)/f; echo "ffsplit-crosscheck: ffsplit as ffsplit.pl on the $$n trees of $(FF) split into folders ($$k files)"
.PHONY: ffsplit-crosscheck
# headers-crosscheck: headers in ff (HEADERS) against gen/headers.pl, which
# it replaces here: every round trip of this BUILD (each X.rt.c in FF with
# its X.rt.names: the milestones' and the programs'), output, messages and
# exit status byte for byte. Run it before ports goes into main, with the
# other cross-checks.
HDX := $(BUILD)/headers-crosscheck
headers-crosscheck: | $(HEADERST)
	@set -e; mkdir -p $(HDX); d=$(HDX); n=0; \
	for c in $$(ls $(FF)/*.rt.c 2> /dev/null | sort); do x=$${c%.c}.names; test -e $$x || continue; \
	    s=0; $(RUN) -n -t 300 $(HEADERS_PL) $$c $$x > $$d/p.out 2> $$d/p.err || s=$$?; echo "exit $$s" >> $$d/p.err; \
	    s=0; $(RUN) -n -t 300 $(HEADERS) $$c $$x > $$d/f.out 2> $$d/f.err || s=$$?; echo "exit $$s" >> $$d/f.err; \
	    cmp -s $$d/p.out $$d/f.out && cmp -s $$d/p.err $$d/f.err || { echo "headers-crosscheck: headers $$c is not headers.pl's ($$d)"; exit 1; }; \
	    n=$$((n + 1)); done; \
	test $$n -gt 0 || { echo "headers-crosscheck: no round trip in $(FF)"; exit 1; }; \
	echo "headers-crosscheck: headers as headers.pl on the $$n round trips of $(FF)"
.PHONY: headers-crosscheck
# ff2c-crosscheck: ff2c in ff (FF2C) against gen/ff2c.pl, which it replaces
# here: the tree of every round trip of this BUILD (each X.rt.names in FF:
# X-unit.ff.txt of a program's, else X.ff.txt; units' page), and of each
# but units' a --split (as rtall.sh runs it), into F2X: out.c (the files of
# the split and their list), names.txt, messages and exit status byte for
# byte. Run it before ports goes into main, with the other cross-checks.
F2X := $(BUILD)/ff2c-crosscheck
F2XCMP = s=0; $(RUN) -n -t 600 $(FF2C_PL) $(1) > $$d/p.out 2> $$d/p.err || s=$$?; echo "exit $$s" >> $$d/p.err; \
	s=0; $(RUN) -n -t 600 $(FF2C) $(2) > $$d/f.out 2> $$d/f.err || s=$$?; echo "exit $$s" >> $$d/f.err
F2XNEW = rm -rf $(F2X)/p $(F2X)/f; mkdir -p $(F2X)/p $(F2X)/f
ff2c-crosscheck: | $(FF2CT)
	@set -e; $(F2XNEW); d=$(F2X); n=0; \
	for x in $$(ls $(FF)/*.rt.names $(FF)/units/back.names 2> /dev/null | sort); do \
	    case $$x in */units/back.names) t=$(FF)/units/page.ff.txt ;; *) b=$${x%.rt.names}; t=$$b.ff.txt; test ! -e $$b-unit.ff.txt || t=$$b-unit.ff.txt ;; esac; \
	    test -e $$t || continue; \
	    $(call F2XCMP,--target $(GTARGET) $$t $$d/p/out.c $$d/p/names,--target $(GTARGET) $$t $$d/f/out.c $$d/f/names); \
	    diff -r $$d/p $$d/f > /dev/null && cmp -s $$d/p.err $$d/f.err || { echo "ff2c-crosscheck: ff2c $$t is not ff2c.pl's ($$d)"; exit 1; }; \
	    case $$x in */units/*) ;; *) $(F2XNEW); \
	    $(call F2XCMP,--target $(GTARGET) --split $$d/p/c $$t $$d/p/chunks $$d/p/names,--target $(GTARGET) --split $$d/f/c $$t $$d/f/chunks $$d/f/names); \
	    sed -i 's|/f/c/|/p/c/|' $$d/f/chunks; \
	    diff -r $$d/p $$d/f > /dev/null && cmp -s $$d/p.err $$d/f.err || { echo "ff2c-crosscheck: ff2c --split $$t is not ff2c.pl's ($$d)"; exit 1; } ;; esac; \
	    $(F2XNEW); n=$$((n + 1)); done; \
	test $$n -gt 0 || { echo "ff2c-crosscheck: no round trip in $(FF)"; exit 1; }; \
	echo "ff2c-crosscheck: ff2c as ff2c.pl on the trees of the $$n round trips of $(FF), and on each split by unit"
.PHONY: ff2c-crosscheck
# roundtrip-crosscheck: roundtrip in ff (ROUNDTRIP) against roundtrip.pl:
# each round trip of this BUILD whose inputs are there (a milestone's through
# the units' caches, a program's, units-check's) by both, their messages,
# exit status and normal forms (ROUNDTRIP_NORMS) byte for byte; and on every
# unit cache ($(I)/<unit>.rtn) --parts of both (each type's class, each
# floating constant FFold folds, each literal's number). Run it before
# ports goes into main, with the other cross-checks.
RTX := $(BUILD)/roundtrip-crosscheck
RTXCMP = : > $$d/p.norms; : > $$d/f.norms; \
	s=0; $(RUN) -t 900 env ROUNDTRIP_NORMS=$$d/p.norms $(ROUNDTRIP_PL) $(1) > $$d/p.out 2>&1 || s=$$?; echo "exit $$s" >> $$d/p.out; \
	s=0; $(RUN) -t 900 env ROUNDTRIP_NORMS=$$d/f.norms $(ROUNDTRIP) $(1) > $$d/f.out 2>&1 || s=$$?; echo "exit $$s" >> $$d/f.out
roundtrip-crosscheck: | $(ROUNDTRIPT)
	@set -e; mkdir -p $(RTX); d=$(RTX); n=0; m=0; \
	for x in $$(ls $(FF)/*.rt.names $(FF)/units/back.names 2> /dev/null | sort); do \
	    case $$x in */units/back.names) a="$$x $(FF)/units/back.json $(UNITS2:%=$(FF)/units/%.json)" ;; \
	    *) b=$${x%.rt.names}; test -e $$b.rt.json || continue; \
	       if test -e $$b.jsons; then a="--cached $$x $$b.rt.json @$$b.jsons"; elif test -e $$b-prog.json; then a="$$x $$b.rt.json $$b-prog.json"; else continue; fi ;; esac; \
	    $(call RTXCMP,--target $(GTARGET) $$a); \
	    cmp -s $$d/p.out $$d/f.out && cmp -s $$d/p.norms $$d/f.norms || { echo "roundtrip-crosscheck: roundtrip $$a is not roundtrip.pl's ($$d)"; exit 1; }; \
	    m=$$((m + 1)); done; \
	for c in $$(find $(I)/ -name '*.rtn' | sort); do \
	    s=0; $(RUN) -n -t 300 $(ROUNDTRIP_PL) --target $(GTARGET) --parts $$c > $$d/p.out 2>&1 || s=$$?; echo "exit $$s" >> $$d/p.out; \
	    s=0; $(RUN) -n -t 300 $(ROUNDTRIP) --target $(GTARGET) --parts $$c > $$d/f.out 2>&1 || s=$$?; echo "exit $$s" >> $$d/f.out; \
	    cmp -s $$d/p.out $$d/f.out || { echo "roundtrip-crosscheck: roundtrip --parts $$c is not roundtrip.pl's ($$d)"; exit 1; }; \
	    n=$$((n + 1)); done; \
	test $$n -gt 0 || { echo "roundtrip-crosscheck: no unit cache in $(I)"; exit 1; }; \
	echo "roundtrip-crosscheck: roundtrip as roundtrip.pl on the $$m round trips of $(FF), and its parts (types, floating constants, numbers) on the $$n unit caches of $(I)"
.PHONY: roundtrip-crosscheck

# ---- the C parser in ff (T3a) -----------------------------------------------
# ../compiler/tools/cparse and cprint (their library tools/c.ff), checked by
# ../compiler/gen/cparsecheck.sh: every unit of this build (I) and each
# milestone program's .i parsed into its ff tree, the tree written back as C
# and compiled by gcc as the .i is: the same code, unit by unit. The tools
# are this machine's build of the compiler's (make compiler-check makes them).
# (CPTOOLS, CPRUN: above, with the translator's variables)
# (a list of units through a file: a recipe's line is one argument of sh -c,
# at most 128 KiB, which a BUILD with all of glibc passes; the check scripts
# take @file)
sp1 := $(subst x, ,x)
unitsfile = $(shell mkdir -p $(dir $(1)))$(file >$(1),$(subst $(sp1),$(nl),$(strip $(2))))
# (the scope of these unit checks: the milestones' units of this build, whatever
# else its i/ holds, so that a check means one thing in every BUILD; ALLUNITS=1:
# every unit there, for a BUILD of all of glibc)
MSUNITS = $(sort $(foreach m,$(CHECK_MS),$(OBJS_all_$(m))))
# (and their asm objects: cpp-check's and mki-crosscheck's .s)
MSASMS = $(sort $(foreach m,$(CHECK_MS),$(ASMS_all_$(m))))
SCOPEI = $(if $(ALLUNITS),$(wildcard $(I)/*/*.i),$(wildcard $(MSUNITS:%=$(I)/%.i)))
# (the programs' .i the BUILD has (an ALLPROG check made them), each of a
# progs/*.c there is: prerequisites of the checks that read them, so a test
# changed since is made again first, and one whose source went is left out;
# a stale unioninit-prog.i, of a test that included <stddef.h> no more,
# failed ports-check's csema-check on 2026-12-04)
PROGI = $(filter $(patsubst progs/%.c,$(FF)/%-prog.i,$(wildcard progs/*.c)),$(wildcard $(FF)/*-prog.i))
cparse-check: $(PROGI)
	@echo "cparse-check: $(words $(sort $(SCOPEI) $(PROGI))) units of $(BUILD)"
	@$(call unitsfile,$(BUILD)/cparse.units,$(sort $(SCOPEI) $(PROGI)))$(RUN) -t 3600 sh ../compiler/gen/cparsecheck.sh -r "$(CPRUN)" $(CPTOOLS)/cparse $(CPTOOLS)/cprint $(GLIBC_CC) $(BUILD)/cparse \
	    @$(BUILD)/cparse.units
.PHONY: cparse-check

# ---- the types and semantics of C in ff (T3b) -------------------------------
# ../compiler/tools/csema (its library tools/csem.ff), checked against clang
# by ../compiler/gen/csemacheck.sh: every unit of the milestones of this
# build (I, but libgcc's, which clang reads through clangfix.pl) and each
# milestone program's .i, csema's lines (types, value categories, implicit
# casts, folded constants, layouts) clang's (clangsema.pl), unit by unit.
CSUNITS = $(sort $(filter-out $(I)/libgcc/% %.clang.i,$(SCOPEI)) $(PROGI))
CSCLANG = $(C2FF_CLANG) -x c -include clang-prelude.h -Xclang -ast-dump=json -Xclang -fdump-record-layouts -fsyntax-only \
	--target=$(CTARGET) $(PROGFLAGS) $(PROGCLANG_$(GTARGET)) -std=gnu11 -fgnu89-inline -w
csema-check: $(PROGI)
	@echo "csema-check: $(words $(CSUNITS)) units of $(BUILD)"
	@$(call unitsfile,$(BUILD)/csema.units,$(CSUNITS))CLANG="$(CSCLANG)" CLANGFIX='$(subst ','\'',$(CLANGFIX))' CLANGVEC="$(CLANGVEC)" CLANGVECPL=clangvec.pl $(RUN) -t 3600 sh ../compiler/gen/csemacheck.sh -r "$(CPRUN)" -t $(GTARGET) $(CPTOOLS)/csema $(BUILD)/csema @$(BUILD)/csema.units
.PHONY: csema-check

# ---- the C preprocessor in ff (T3) -----------------------------------------
# cpp (../compiler/tools/cpp.ff, built for this machine as csema) in gcc's
# place: each unit's .i from the command of the reference build (mki
# --cpp) and predef-$(GTARGET).txt (gcc's predefined macros of each set of
# options, its include directories and its answers to __has_builtin and its
# kin: make predef), byte for byte as gcc -E's (cppcheck.sh).
# An asm object's .s the same (-x assembler-with-cpp, a .S: gcc's asm mode,
# predef's sets that begin with -x assembler-with-cpp).
#   cpp-check       the C and asm units of this build's milestones and the
#                   programs against gcc -E run now (a ports-check step)
#   cpp-crosscheck  all of glibc's C and asm objects, and libgcc's, against
#                   gcc -E run now (minutes, nothing kept but the lists; with
#                   predef-check: run it before ports goes into main)
#   cpp-tests-crosscheck  the tests' units of a tests build (TBUILD), the
#                   same against gcc -E run now (the tests' .i are cpp's,
#                   their option sets TKEYS in predef)
#   predef          predef-$(GTARGET).txt made again: gcc's answers to what
#                   cpp --collect of all of glibc's units asks, until nothing
#                   is new (needs gcc: the reference build's)
#   predef-check    the committed file is what predef makes
PREDEF_CC = $(shell grep -m1 '^/nix/store/[^ ]*gcc .* -c .* -o ' $(OBJ)/build.log | cut -d' ' -f1)
CPPMS = $(basename $(patsubst $(I)/%,%,$(filter %.i %.s,$(shell $(MKID) $(OBJ) $(GLIBC_SRC) $(MSUNITS:%=%.o) $(MSASMS:%=%.o) 2> /dev/null))))
CPPALL = $(basename $(patsubst $(I)/%,%,$(filter %.i %.s,$(ALLFILES))))
# (cpp-check's references are gcc -E's, made by the check itself from
# today's sources and options: the units' by cppcheck.sh -g, and each
# program's, every progs/*.c with its NAME-prog.i's options, as
# $(BUILD)/cpp/NAME.gcc.i; never the .i a BUILD kept, which cpp itself
# makes now and which may be older than its source. A unit gcc -E does not
# take fails it too.)
CPPLG = $(patsubst libgcc/%,%,$(filter libgcc/%,$(MSUNITS)))
CPPPROGS = $(patsubst progs/%.c,%,$(wildcard progs/*.c))
cppcount = s=0; $(1) > $(2) || s=$$?; cat $(2); test $$s = 0 && grep -q ', 0 without gcc' $(2)
cpp-check:
	@mkdir -p $(BUILD)
	$(call cppcount,$(RUN) -t 1800 bash cppcheck.sh -g -j 3 -k "$(MKI)" "$(CPRUN) $(abspath $(CPP))" $(PREDEF) $(OBJ) $(GLIBC_SRC) $(BUILD)/cpp - $(CPPMS),$(BUILD)/cpp-check.out)
	$(if $(CPPLG),$(call cppcount,$(RUN) -t 1800 bash cppcheck.sh -g -j 3 -k "$(MKI) --libgcc" "$(CPRUN) $(abspath $(CPP))" $(PREDEF) $(LOBJ) $(LI) $(BUILD)/cpp-libgcc - $(CPPLG),$(BUILD)/cpp-check-libgcc.out))
	@mkdir -p $(BUILD)/cpp; n=0; for p in $(CPPPROGS); do n=$$((n + 1)); \
	    $(GLIBC_CC) -E $(PROGFLAGS) progs/$$p.c -o $(BUILD)/cpp/$$p.gcc.i || { echo "cpp-check: progs/$$p.c: gcc -E stops"; exit 1; }; \
	    $(CPRUN) $(abspath $(CPP)) --predef=$(PREDEF) $(PROGFLAGS) progs/$$p.c -o $(BUILD)/cpp/$$p-prog.i && cmp $(BUILD)/cpp/$$p-prog.i $(BUILD)/cpp/$$p.gcc.i \
	    || { echo "cpp-check: progs/$$p.c: not gcc -E's"; exit 1; }; done; echo "cpp-check: $$n programs as gcc -E's of them now"
cpp-crosscheck:
	$(RUN) -t 3600 bash cppcheck.sh -g -j 3 -k "$(MKI)" "$(CPRUN) $(abspath $(CPP))" $(PREDEF) $(OBJ) $(GLIBC_SRC) $(BUILD)/cpp-all - $(CPPALL)
	$(RUN) -t 3600 bash cppcheck.sh -g -j 3 -k "$(MKI) --libgcc" "$(CPRUN) $(abspath $(CPP))" $(PREDEF) $(LOBJ) $(LI) $(BUILD)/cpp-libgcc-all - $(LIBGCC_C) $(LIBGCC_ASM) $(LIBGCC_ASMWEAK_$(GTARGET))
# cpp-tests-crosscheck: the tests' units of this BUILD's tests build (TBUILD:
# make tests-ref AREA=x for each of TAREAS, or its obj a link to another
# BUILD's tests obj, read only) as cpp-crosscheck: gcc -E run now. A unit
# gcc -E cannot make now either (stdlib's test-as-const-*.c, which make
# check makes and removes) is "without gcc's .i", and counted.
cpp-tests-crosscheck:
	@test -n "$(TXAREAS)" || { echo "cpp-tests-crosscheck: no tests build in $(TBUILD) (none of $(TAREAS)): make tests-ref AREA=x first"; exit 1; }
	@s=0; $(RUN) -t 3600 bash cppcheck.sh -g -j 3 $(subst --log,-l,$(TXLOGS)) -k "$(MKI)" "$(CPRUN) $(abspath $(CPP))" $(PREDEF) $(TOBJ) $(GLIBC_SRC) $(BUILD)/cpp-tests - $(TXUNITS) \
	    > $(BUILD)/cpp-tests.out || s=$$?; cat $(BUILD)/cpp-tests.out; \
	echo "cpp-tests-crosscheck: the tests of $(TXAREAS) ($(GTARGET)): $$(sed -n 's/^cppcheck: //p' $(BUILD)/cpp-tests.out)"; exit $$s
.PHONY: cpp-tests-crosscheck
# (the commands of glibc's and libgcc's builds, the programs' gcc -E
# $(PROGFLAGS) and the tests' sets, TKEYS; the questions of all their units,
# and those the committed file has: a tests build's units ask more, and a
# make predef without one keeps their answers)
# The tests' sets: make check's commands of the tests (a tests build, TAREAS)
# add these to the tests' base set TKEY (-fno-builtin, -O3, the -std= of
# tst-strtol-binary-c11 and its kin, ...; misc's tst-sigcontext-get_pc's
# -fasynchronous-unwind-tables, libio's tst-fopen-compat's -fno-pie; debug's
# tst-longjmp_chk* -fexceptions -fasynchronous-unwind-tables and tst-ssp-1's
# -fstack-protector-all; inet's tst-sockaddr -fno-strict-aliasing, its
# tst-checks-posix and assert's test-assert-c99 -std=c99, test-assert-gnu99
# -std=gnu99; gmon's -fno-omit-frame-pointer (with -pg, which sets no macro; and
# with its -pie tests' second -fPIE);
# on x86_64 the tst-*-rtm tests' -mrtm), the same on every target; elf's -fPIE
# twice (its *pie tests), its -mtls-dialect= tests (have-test-mtls-descriptor:
# gnu2 on x86_64 and arm, desc on aarch64, none on riscv64) and x86_64's
# ifuncmain* -mavx512f and -mavx -mno-vzeroupper, tst-gnu2-tls2*'s and tst-tls23's
# -msse2, tst-platform-1's -mno-avx, tst-gnu2-tls2-amx's -mamx-tile. Its modules
# (.so) have the base set with -fPIC for -fPIE, TKEYP, and these TKEYSP added:
# -fno-stack-protector (tst-audit24b's, tst-auditmod10a's), tst-piemod1's and
# tst-plt-rewritemod1's -fsemantic-interposition, tst-ifunc-resolver-protector-mod's
# -fstack-protector-all, the -mtls-dialect=, x86_64's -mavx512f, -mavx -mno-vzeroupper
# and -mno-avx (tst-platformmod-1).
# A tests build with a set not here fails cpp-tests-crosscheck (cpp: no macros in --predef for it).
TKEY := -std=gnu11 -fgnu89-inline -O2 -fmerge-all-constants -frounding-math -ftrapping-math -fno-stack-protector -fno-common -fmath-errno -fPIE
TKEYP := $(TKEY:-fPIE=-fPIC)
TLSDESC_x86_64 := gnu2
TLSDESC_arm := gnu2
TLSDESC_aarch64 := desc
TKEYS_x86_64 := -mrtm -mavx512f -mavx,-mno-vzeroupper -msse2 -mno-avx -mamx-tile
TKEYS = -O3 -fexceptions -fno-builtin -fno-exceptions,-fno-asynchronous-unwind-tables -funwind-tables -std=c11 -std=gnu11 -std=gnu89 -fasynchronous-unwind-tables -fno-pie -fexceptions,-fasynchronous-unwind-tables -fstack-protector-all -std=c99 -std=gnu99 -fno-strict-aliasing -fno-omit-frame-pointer -fPIE,-fno-omit-frame-pointer $(TKEYS_$(GTARGET)) -fPIE $(TLSDESC_$(GTARGET):%=-mtls-dialect=%)
TKEYSP_x86_64 := -mavx512f -mavx,-mno-vzeroupper -mno-avx
TKEYSP = -fno-stack-protector -fsemantic-interposition -fstack-protector-all $(TLSDESC_$(GTARGET):%=-mtls-dialect=%) $(TKEYSP_$(GTARGET))
PREDEF_ARGS = --key "$(PROGFLAGS)" $(foreach k,$(TKEYS),--key "$(TKEY) $(subst $(comma), ,$(k))") $(foreach k,$(TKEYSP),--key "$(TKEYP) $(subst $(comma), ,$(k))") $(OBJ)/build.log $(LOBJ)/build.log
CPPCOLLECT = "$(CPRUN) $(abspath $(CPP)) --collect" --predef $$d/predef.txt
# (each list of units goes on past a unit that fails, which --collect
# does not mind: under set -e a failed xargs ended the left side of the
# pipe, and the lists after it went unasked, without a word)
# (the questions a predef file has answered)
PREDEF_QUERIES = sed -n 's/^has \(.*\) [0-9]*$$/\1/p; s/^target \(.*\)$$/target \1/p'
predef:
	@set -e; d=$(BUILD)/predef; rm -rf $$d; mkdir -p $$d; $(PREDEF_QUERIES) $(PREDEF) | sort -u > $$d/queries; \
	for pass in 1 2 3 4 5; do \
	    perl predef.pl $(PREDEF_CC) --queries $$d/queries $(PREDEF_ARGS) > $$d/predef.txt; \
	    { echo "$(CPPALL)" | tr ' ' '\n' | sed 's/$$/.o/' | $(RUN) -t 1800 xargs -P 3 -n 60 $(MKI) --cpp $(CPPCOLLECT) --out $$d/i $(OBJ) $(GLIBC_SRC) 2>&1 > /dev/null || true; \
	      echo "$(LIBGCC_C)" | tr ' ' '\n' | sed 's/$$/.o/' | $(RUN) -t 1800 xargs -P 3 -n 60 $(MKI) --libgcc --cpp $(CPPCOLLECT) --out $$d/i $(LOBJ) $$d/i 2>&1 > /dev/null || true; \
	      $(if $(TXAREAS),echo "$(TXUNITS)" | tr ' ' '\n' | sed 's/$$/.o/' | $(RUN) -t 1800 xargs -P 3 -n 60 $(MKI) $(TXLOGS) --cpp $(CPPCOLLECT) --out $$d/i $(TOBJ) $(GLIBC_SRC) 2>&1 > /dev/null || true;) \
	      for f in progs/*.c; do $(CPRUN) $(abspath $(CPP)) --collect --predef=$$d/predef.txt $(PROGFLAGS) $$f -o $$d/p.i 2>&1 > /dev/null || true; done; } \
	        | sed -n 's/^cpp: query //p; s/^cpp: \(target .*\)/\1/p' | sort -u > $$d/new; \
	    rm -rf $$d/i $$d/p.i; \
	    if test ! -s $$d/new; then break; fi; \
	    sort -u $$d/new $$d/queries > $$d/q; mv $$d/q $$d/queries; \
	    echo "predef: pass $$pass, $$(wc -l < $$d/new) questions without gcc's answer"; \
	done; \
	test ! -s $$d/new || { echo "predef: still questions after 5 passes"; exit 1; }; \
	cp $$d/predef.txt $(PREDEF); echo "predef: $(PREDEF)"
predef-check:
	@set -e; d=$(BUILD)/predef-check; rm -rf $$d; mkdir -p $$d; \
	$(PREDEF_QUERIES) $(PREDEF) > $$d/queries; \
	perl predef.pl $(PREDEF_CC) --queries $$d/queries $(PREDEF_ARGS) > $$d/predef.txt; \
	cmp $$d/predef.txt $(PREDEF) || { echo "predef-check: $(PREDEF) is not what gcc says now: make predef"; exit 1; }; \
	echo "predef-check: $(PREDEF) as gcc makes it"
.PHONY: cpp-check cpp-crosscheck predef predef-check

# ---- mki in ff (T4) ----------------------------------------------------------
# mki-crosscheck: tools/mki.ff (MKI) against mki.pl and ../libgcc/mki.pl, the
# Perl it replaces on the normal path (kept as this cross-check): the same
# lines, messages and exit status of --dry and --show (each command as it
# would run, with and without --cpp) over every object of glibc (ALLOBJS
# and libm's soft-fp objects) and of libgcc (LIBGCC_C, LIBGCC_ASM), and the
# same .i and .s files (gcc -E run by each) of this build's milestones.
# Run it before ports goes into main, with cpp-crosscheck.
MKICMP = perl $(1) $(2) > $$d/p.out 2> $$d/p.err || echo "exit $$?" >> $$d/p.err; \
	$(MKI) $(3) $(2) > $$d/f.out 2> $$d/f.err || echo "exit $$?" >> $$d/f.err; \
	cmp -s $$d/p.out $$d/f.out && cmp -s $$d/p.err $$d/f.err || { echo "mki-crosscheck: mki $(3) $(firstword $(2)) is not $(1)'s"; diff $$d/p.out $$d/f.out | head; diff $$d/p.err $$d/f.err | head; exit 1; }; \
	echo "mki-crosscheck: mki$(if $(3), $(3)) $(firstword $(2)) ... as $(1): $$(wc -l < $$d/p.out) lines"
MKISOFT := soft-fp/addtf3 soft-fp/subtf3 soft-fp/multf3 soft-fp/divtf3
# (the lists in files: on one command line they are past what sh takes;
# make writes them as it expands the recipe, before it runs it)
MKIX = $(BUILD)/mki-crosscheck
mki-crosscheck:
	$(file >$(MKIX).objs,$(ALLOBJS:%=%.o) $(MKISOFT:%=%.o))
	$(file >$(MKIX).lobjs,$(LIBGCC_C:%=%.o) $(LIBGCC_ASM:%=%.o))
	$(file >$(MKIX).ms,$(MSUNITS:%=%.o) $(MSASMS:%=%.o))
	@set -e; d=$(MKIX); rm -rf $$d; mkdir -p $$d; \
	$(call MKICMP,mki.pl,--dry $(OBJ) $(GLIBC_SRC) $$(cat $$d.objs)); \
	$(call MKICMP,mki.pl,--show $(OBJ) $(GLIBC_SRC) $$(cat $$d.objs)); \
	$(call MKICMP,mki.pl,--show --cpp CPP --predef PREDEF $(OBJ) $(GLIBC_SRC) $$(cat $$d.objs)); \
	$(call MKICMP,../libgcc/mki.pl,--dry $(LOBJ) $(LI) $$(cat $$d.lobjs),--libgcc); \
	$(call MKICMP,../libgcc/mki.pl,--show $(LOBJ) $(LI) $$(cat $$d.lobjs),--libgcc); \
	$(call MKICMP,../libgcc/mki.pl,--show --cpp CPP --predef PREDEF $(LOBJ) $(LI) $$(cat $$d.lobjs),--libgcc); \
	perl mki.pl --out $$d/p $(OBJ) $(GLIBC_SRC) $$(cat $$d.ms) > $$d/p.files 2> $$d/p.err || true; \
	$(MKI) --out $$d/f $(OBJ) $(GLIBC_SRC) $$(cat $$d.ms) > $$d/f.files 2> $$d/f.err || true; \
	sed "s|^$$d/p/||" $$d/p.files > $$d/p.list; sed "s|^$$d/f/||" $$d/f.files > $$d/f.list; \
	cmp $$d/p.list $$d/f.list && cmp $$d/p.err $$d/f.err && diff -r $$d/p $$d/f > /dev/null \
	    || { echo "mki-crosscheck: the milestones' files differ ($$d)"; exit 1; }; \
	echo "mki-crosscheck: the milestones' $$(grep -c '\.i$$' $$d/p.list) .i and $$(grep -c '\.s$$' $$d/p.list) .s as mki.pl's"
.PHONY: mki-crosscheck

# ---- the C layer written in ff (T3c) ----------------------------------------
# (c2ff-crosscheck's, below) csema -l against c2ff.pl, unit by unit, byte for byte: every unit of this
# build's milestones from the names its object defines (as all-survey) and
# each milestone program (../compiler/gen/clayercheck.sh); then how many of each
# milestone's objects agree.
CLUNITS = $(patsubst $(I)/%.i,%,$(sort $(filter-out %.clang.i,$(SCOPEI))))
CLPROGS = $(patsubst $(FF)/%-prog.i,%,$(wildcard $(FF)/*-prog.i))
clayer-check:
	@echo "clayer-check: $(words $(CLUNITS)) units and $(words $(CLPROGS)) programs of $(BUILD)"
	@$(call unitsfile,$(BUILD)/clayer/units,$(CLUNITS))$(foreach m,$(CHECK_MS),$(call unitsfile,$(BUILD)/clayer/$(m).objs,$(OBJS_all_$(m))))s=0; NM=$(XPRE)nm LOBJ=$(LOBJ) CLANGFIX='$(subst ','\'',$(CLANGFIX))' CLANGVECPL=clangvec.pl PROGROOTS_unwind="$(PROGROOTS_unwind)" $(RUN) -t 3600 sh ../compiler/gen/clayercheck.sh -r "$(CPRUN)" -t $(GTARGET) -v "$(CLANGVEC)" \
	    -f $(FF) -p "$(CLPROGS)" -x "$(INDEXED)" -i $(I) -o $(OBJ) -s "$(GLIBC_SRC)" -S ../compiler/shared.ff $(CPTOOLS)/csema $(BUILD)/clayer @$(BUILD)/clayer/units || s=$$?; \
	$(foreach m,$(CHECK_MS),echo "clayer-check $(m): $$(sed 's/^/OK /' $(BUILD)/clayer/$(m).objs | grep -Fxc -f $(BUILD)/clayer/result) of $(words $(OBJS_all_$(m))) objects$$(grep -q '^OK $(m)-prog$$' $(BUILD)/clayer/result && echo ', its program too')";) \
	exit $$s
.PHONY: clayer-check
# ---- c2ff.pl, frozen: the cross-check before ports goes into main -----------
# Since 2026-11-06 (the user's decision) csema -l is the translator of glibc
# and libgcc and gen/c2ff.pl is frozen: it runs only here, before ports goes
# into main, not on every change, so each fix is made once, in csema.
#   make c2ff-crosscheck   on a BUILD whose milestones are made (ports-check's):
#                          c2ff.pl and csema -l give the same pages
# c2ff-pages: each milestone's page as c2ff.pl makes it from clang's AST of
# each unit and its pass (c2ff-passes: the .c2ff beside each .i) begins
# FF/m.ff.txt, csema's, byte for byte (../compiler/gen/pageprefix.sh);
# c2ff-progs: each milestone's program and those of their own (and the
# round trips' unit pages, PROGRT) the same; clayer-check: unit by unit;
# units-crosscheck: the two-unit pages, their statics and program. Not in it
# (each its own target): c2ff-glibc (a BUILD of all of glibc), c2ff-libgcc,
# clayer-tests (a tests build). Some 15 minutes a target, the most of it
# clang's ASTs and c2ff.pl's passes.
# (c2ff-passes, c2ff-pages, c2ff-progs and c2ff-crosscheck themselves: after
# CHECK_MS and OWNSTART, which their prerequisites read at once)
C2FFOUT = $(BUILD)/c2ff
c2ff-page-%: c2ff-passes $(FF)/%.ff
	@mkdir -p $(C2FFOUT)
	$(file >$(FF)/$*.units,$(foreach o,$(OBJS_all_$*),$(I)/$(o).json=$(I)/$(o).i$(nl)))
	@$(RUN) -t 600 perl ../compiler/gen/c2ff.pl --target $(GTARGET) $(C2FFFLAGS_$*) $(foreach z,$(call with_start,ZEROS,$*),--zero $(z)) $(foreach w,$(call with_start,WEAKS,$*),--weak $(w)) @$(FF)/$*.units \
	    -- @$(FF)/$*.rootlist $$(for a in $(ASMS_all_$*); do $(XPRE)objdump -t $(I)/$$a.ref.o | awk '/\*UND\*/ { print $$NF }'; done | sort -u) > $(C2FFOUT)/$*.page 2> $(C2FFOUT)/$*.err
	@sh ../compiler/gen/pageprefix.sh "c2ff-page $* ($(GTARGET))" $(or $(LICENSE_$*),license.ff.txt) $(C2FFOUT)/$*.page $(FF)/$*.ff.txt $(GTARGET)
c2ff-prog-%: $(FF)/%-prog.json $(FF)/%-prog.ff
	@mkdir -p $(C2FFOUT)
	@$(RUN) -t 300 perl ../compiler/gen/c2ff.pl --target $(GTARGET) --program $* $(if $(call progstart,$*),--start) \
	    $(if $(filter $*,$(INDEXED)),--index $(FF)/$*/index.ff) $(FF)/$*-prog.json=$(FF)/$*-prog.i -- main $(PROGROOTS_$*) > $(C2FFOUT)/$*-prog.ff.txt
	@perl ../compiler/gen/c2ffknown.pl --target $(GTARGET) $(FF)/$*-prog.ff.txt | cmp $(C2FFOUT)/$*-prog.ff.txt - && echo "c2ff-prog $* ($(GTARGET)): c2ff.pl's program and csema's the same"
c2ff-unit-%: $(FF)/%-prog.json %-roundtrip
	@mkdir -p $(C2FFOUT)
	@$(RUN) -t 120 perl ../compiler/gen/c2ff.pl --target $(GTARGET) $(FF)/$*-prog.json=$(FF)/$*-prog.i -- $(PROGRT_$*) > $(C2FFOUT)/$*-unit.ff.txt
	@perl ../compiler/gen/c2ffknown.pl --target $(GTARGET) $(FF)/$*-unit.ff.txt | cmp $(C2FFOUT)/$*-unit.ff.txt - && echo "c2ff-unit $* ($(GTARGET)): c2ff.pl's page and csema's the same"
# and every test program of glibc that a tests build has (make tests-ref AREA=x
# first, for each of TAREAS), through both, byte for byte: 45 minutes for
# 508 programs at -j3, so not in ports-check (../compiler/gen/cltests.sh).
TAREAS ?= stdlib string stdio-common
clayer-tests:
	@$(SLOT) -v 8000000 -t 14400 sh ../compiler/gen/cltests.sh -r "$(CPRUN)" -t $(GTARGET) -s "$(GLIBC_SRC)" -g "$(LIBGCC_SRC)" -S ../compiler/shared.ff \
	    -T $(TBUILD) -x $(FF)/glibc/index.ff -J $(FF)/glibc.statics $(if $(GLIBC_START),,-I) -a "$(TAREAS)" $(CPTOOLS)/csema $(BUILD)/clayer/tests
.PHONY: clayer-tests
# all of glibc's page (a BUILD of all of glibc, FF/glibc.ff made): c2ff.pl's
# from every unit's pass (all-passes: clang's AST of each, hours the first
# time), and its statics, as csema's
c2ff-glibc: all-passes $(FF)/glibc.ff
	@mkdir -p $(C2FFOUT)
	@$(SLOT) -v 6000000 -t 3600 perl ../compiler/gen/c2ff.pl --keep-going --target $(GTARGET) --statics-out $(C2FFOUT)/glibc.statics $(foreach z,$(ZEROS_glibc),--zero $(z)) $(foreach w,$(WEAKS_glibc),--weak $(w)) \
	    @$(FF)/glibc.units -- @$(FF)/glibc.roots > $(C2FFOUT)/glibc.page 2> $(C2FFOUT)/glibc.err
	@sh ../compiler/gen/pageprefix.sh "c2ff-glibc ($(GTARGET))" $(if $(LIBGCC_glibc),license-libgcc.ff.txt,license.ff.txt) $(C2FFOUT)/glibc.page $(FF)/glibc.ff.txt $(GTARGET)
	@cmp $(C2FFOUT)/glibc.statics $(FF)/glibc.statics && echo "c2ff-glibc ($(GTARGET)): the statics the same"
.PHONY: c2ff-glibc

# ---- two units at once ---------------------------------------------------
# progs/units-a.c and -b.c, which define one name otherwise (each file's head):
# through csema -l, and round-tripped (units-crosscheck: c2ff.pl's the same).
UNITS2 := units-a units-c units-b
units-check: $(UNITS2:%=progs/%.c) progs/skeleton.h roundtrip.pl $(CSEMA) clang-prelude.h | $(FFSPLITT) $(FF2CT) $(ROUNDTRIPT)
	@mkdir -p $(FF)/units
	@for u in $(UNITS2); do \
	    $(RUN) -t 60 $(CPRUN) $(CPPI) --predef=$(PREDEF) -E $(PROGFLAGS) $(abspath progs)/$$u.c -o $(FF)/units/$$u.i && \
	    $(RUN) -t 120 $(CLANG_AST) $(FF)/units/$$u.i > $(FF)/units/$$u.json || exit 1; \
	done
	@$(CPRUN) $(CPTOOLS)/csema -l -t $(GTARGET) -s "$(GLIBC_SRC)" -S ../compiler/shared.ff -K $(FF)/units/statics $(UNITS2:%=$(FF)/units/%.i) -- ua ub uc > $(FF)/units/page.ff.txt
	@$(RUN) -n -t 60 $(FF2C) --target $(GTARGET) $(FF)/units/page.ff.txt $(FF)/units/back.c $(FF)/units/back.names
	@$(RUN) -t 60 $(C2FF_CLANG) -x c -include clang-prelude.h -Xclang -ast-dump=json -fsyntax-only --target=$(CTARGET) $(PROGFLAGS) $(RTFLAGS_$(GTARGET)) -std=gnu11 -w \
	    -Wno-error=incompatible-function-pointer-types -Wno-error=int-conversion $(FF)/units/back.c > $(FF)/units/back.json
	@$(RUN) -t 60 $(ROUNDTRIP) --target $(GTARGET) $(FF)/units/back.names $(FF)/units/back.json $(UNITS2:%=$(FF)/units/%.json)
	@grep -q 'blist u header' $(FF)/units/page.ff.txt && grep -q 'clist u header' $(FF)/units/page.ff.txt && grep -q '^ *holder .*units-b' $(FF)/units/page.ff.txt && grep -q '^ *both .*units-a:' $(FF)/units/page.ff.txt && grep -q '^ *both:' $(FF)/units/page.ff.txt
	@# (a program's external definition of a name that is a static in its tree: a name of its own)
	@rm -rf $(FF)/units/tree; $(FFSPLIT) $(FF)/units/page.ff.txt $(FF)/units/tree > /dev/null
	@$(RUN) -t 60 $(CPRUN) $(CPPI) --predef=$(PREDEF) -E $(PROGFLAGS) $(abspath progs)/units-p.c -o $(FF)/units/units-p.i
	@$(RUN) -t 120 $(CLANG_AST) $(FF)/units/units-p.i > $(FF)/units/units-p.json
	@$(CPRUN) $(CPTOOLS)/csema -l -t $(GTARGET) -s "$(GLIBC_SRC)" -S ../compiler/shared.ff -P units -T -I $(FF)/units/tree/index.ff -J $(FF)/units/statics $(FF)/units/units-p.i main > $(FF)/units/prog.ff.txt
	@grep -q '^twice units/units-p:' $(FF)/units/prog.ff.txt
units-crosscheck: units-check
	@$(RUN) -t 120 perl ../compiler/gen/c2ff.pl --target $(GTARGET) --statics-out $(FF)/units/statics.c2ff $(foreach u,$(UNITS2),$(FF)/units/$(u).json=$(FF)/units/$(u).i) -- ua ub uc > $(FF)/units/page.c2ff.ff.txt 2> $(FF)/units/page.c2ff.err
	@perl ../compiler/gen/c2ffknown.pl --target $(GTARGET) $(FF)/units/page.ff.txt | cmp $(FF)/units/page.c2ff.ff.txt -
	@cmp $(FF)/units/statics.c2ff $(FF)/units/statics
	@$(RUN) -t 120 perl ../compiler/gen/c2ff.pl --target $(GTARGET) --program units --index $(FF)/units/tree/index.ff --statics $(FF)/units/statics --start $(FF)/units/units-p.json=$(FF)/units/units-p.i -- main > $(FF)/units/prog.c2ff.ff.txt 2> $(FF)/units/prog.c2ff.err
	@perl ../compiler/gen/c2ffknown.pl --target $(GTARGET) $(FF)/units/prog.ff.txt | cmp $(FF)/units/prog.c2ff.ff.txt -
	@echo "units-crosscheck ($(GTARGET)): c2ff.pl's pages, statics and program as csema's"
.PHONY: units-check units-crosscheck

# ---- glibc's C constructs, on their own -------------------------------------
# progs/generic.c holds the constructs of glibc's C that c2ff and ttpc took
# in for all of glibc (a path from an expression, a call through a comma's
# value, sizeof of a VLA, a label's attribute, array compound literals,
# gcc's ffs and overflow builtins), each checked: it exits with the number
# that fail. It needs no part of glibc but the builtins, so it is built
# against a folder of them alone, with a _start of its own (c2ff --start)
# on every target, and as every check with gcc + libc.a; generic-roundtrip
# writes its ff back as C and compares the ASTs, as for a milestone.
# progs/stdbit.c, the same way: C23's bit functions (gcc's type-generic
# __builtin_stdc_*, stdbit.ff.txt's) on each unsigned type, against plain
# counts of the bits, on every target (arm too: stdbit-check).
# progs/textcount.c, the same way: a string literal's prefix and a
# variable-length array's count, which c2ff reads from clang's text, on every
# target, with its round trip.
# progs/globsize.c, the same way: a global whose value is sizeof or alignof
# of a type, alone or a field's, which csema writes in a : (not in
# c2ff-crosscheck: the frozen c2ff.pl writes it bare, which ttpc takes for a
# function).
# (stdbit128.ff.txt, mkstdbit.pl --u128: the same of unsigned __int128, where
# ttpc has it: riscv64, x86_64, aarch64; stdlib's tst-stdbit-builtins)
STDBIT = stdbit.ff.txt $(if $(filter arm,$(GTARGET)),,stdbit128.ff.txt)
OWNSTART := generic stdbit textcount roundnames globsize
$(OWNSTART:%=$(FF)/%.ff): $(FF)/%.ff: builtins.ff.txt $(X87B) $(ARMB) $(STDBIT) $(wildcard builtins-$(GTARGET).ff.txt) $(ATOMICS) license.ff.txt | $(FFTEXTT)
	mkdir -p $(FF)
	{ cat license.ff.txt; $(BUILTINS); cat $(STDBIT) $(wildcard builtins-$(GTARGET).ff.txt) $(ATOMICS); } > $(FF)/$*.ff.txt
	$(FFTEXT) ff $(FF)/$*.ff.txt > $@
$(eval $(call check,generic))
$(eval $(call check,stdbit))
$(eval $(call check,textcount))
$(eval $(call check,roundnames))
$(eval $(call check,globsize))
GENERIC_FNS := main levels second add2 via_comma two_paths vla_size label_attr count arrlit arrlit_op const_counts leaf tag_names many many_sum specials_bad text_ptr back_to ret_addr_bad frame_bad
# (the round trip of a program of its own: progs/textcount.c's on every target)
define progrt
$(1)-roundtrip: $$(FF)/$(1)-prog.ff $$(FF)/$(1)-prog.json roundtrip.pl | $$(HEADERST) $$(FF2CT) $$(ROUNDTRIPT)
	$$(RUN) -v 9000000 -t 120 $$(CPRUN) $$(CSEMA) -l $$(CSFLAGS) -n $$(FF)/$(1)-prog.i $$(FF)/$(1)-prog.i $(2) > $$(FF)/$(1)-unit.ff.txt
	$$(RUN) -n -t 120 $$(FF2C) --target $$(GTARGET) $$(FF)/$(1)-unit.ff.txt $$(FF)/$(1).rt.c $$(FF)/$(1).rt.names
	$$(RUN) -t 120 $$(C2FF_CLANG) -x c -include clang-prelude.h -Xclang -ast-dump=json -fsyntax-only --target=$$(CTARGET) $$(PROGFLAGS) -std=gnu11 -w \
	    -Wno-error=incompatible-function-pointer-types -Wno-error=int-conversion $$(FF)/$(1).rt.c > $$(FF)/$(1).rt.json
	$$(RUN) -t 300 $$(ROUNDTRIP) --target $$(GTARGET) $$(FF)/$(1).rt.names $$(FF)/$(1).rt.json $$(FF)/$(1)-prog.json
	$$(RUN) -n -t 120 $$(HEADERS) $$(FF)/$(1).rt.c $$(FF)/$(1).rt.names
.PHONY: $(1)-roundtrip
endef
PROGRT_generic := $(GENERIC_FNS)
PROGRT_textcount := main
PROGRT_roundnames := main
$(foreach p,generic textcount roundnames,$(eval $(call progrt,$(p),$(PROGRT_$(p)))))

# ---- every check at once --------------------------------------------------------
# make -jN all-checks: what the ports branch is checked with on GTARGET, the
# checks that do not need each other at once, each heavy step in a slot of
# its own (RUN). On riscv64 and aarch64 each milestone's check and round
# trip (aarch64's and x86_64's milestones: LINKED); on each,
# the generic program's check and round trip. What they all read is made
# first, once (units-ready): the .i csema reads, the ASTs the round trips
# read, the asm parts of the milestones' objects and the asm check. (The make
# that reads this Makefile has made its milestones' objs.mk. The asm check
# comes after the asm parts it reads.)
CHECK_MS_riscv64 := $(MILESTONES)
CHECK_MS_aarch64 := $(LINKED_aarch64)
CHECK_MS_x86_64 := $(LINKED_x86_64)
CHECK_MS_arm := $(LINKED_arm)
CHECK_MS := $(or $(CHECK_MS_$(GTARGET)),ldouble)
ALLCHECKS_riscv64 := $(MILESTONES:%=%-check) $(MILESTONES:%=%-roundtrip)
ALLCHECKS_aarch64 := $(LINKED_aarch64:%=%-check) $(LINKED_aarch64:%=%-roundtrip)
ALLCHECKS_x86_64 := $(LINKED_x86_64:%=%-check) $(LINKED_x86_64:%=%-roundtrip)
ALLCHECKS_arm := $(LINKED_arm:%=%-check) $(LINKED_arm:%=%-roundtrip)
# (no generic program on arm: progs/generic.c takes a long for 64 bits)
ALLCHECKS := $(or $(ALLCHECKS_$(GTARGET)),ldouble-check) $(if $(filter arm,$(GTARGET)),,generic-check generic-roundtrip)
CHECK_OBJS = $(sort $(foreach m,$(CHECK_MS),$(OBJS_all_$(m))))
CHECK_ASMS = $(sort $(foreach m,$(CHECK_MS),$(ASMS_all_$(m))))
# (c2ff-crosscheck's targets of CHECK_MS, above)
c2ff-passes: $(CHECK_OBJS:%=$(I)/%.json)
	$(RUN) -t 1800 perl ../compiler/gen/c2ff.pl --pass --target $(GTARGET) $(foreach o,$(CHECK_OBJS),$(I)/$(o).json=$(I)/$(o).i)
c2ff-pages: $(CHECK_MS:%=c2ff-page-%)
C2FF_OWN = $(filter-out globsize $(if $(filter arm,$(GTARGET)),generic),$(OWNSTART))
c2ff-progs: $(CHECK_MS:%=c2ff-prog-%) $(C2FF_OWN:%=c2ff-prog-%) $(patsubst %,c2ff-unit-%,$(filter generic textcount roundnames,$(C2FF_OWN)))
c2ff-crosscheck: c2ff-pages c2ff-progs clayer-check units-crosscheck
	@echo "c2ff-crosscheck ($(GTARGET)): c2ff.pl and csema -l give the same pages: $(words $(CHECK_MS)) milestones, their programs and units"
.PHONY: c2ff-passes c2ff-pages c2ff-progs c2ff-crosscheck
units-ready: $(call csdeps,$(CHECK_OBJS)) $(CHECK_OBJS:%=$(I)/%.json) $(CHECK_OBJS:%=$(I)/%.rtn) $(CHECK_ASMS:%=$(I)/%.dump) $(if $(filter csu/crti,$(CHECK_ASMS)),$(I)/csu/crtn.dump)
	$(if $(filter riscv64 aarch64,$(GTARGET)),@$(MAKE) --no-print-directory asm-check)
all-checks:
	@$(MAKE) --no-print-directory units-ready
	@$(MAKE) --no-print-directory -k $(ALLCHECKS)
.PHONY: units-ready all-checks

# ---- all of glibc --------------------------------------------------------------
# Every object of the static libraries glibc installs for GTARGET
# (allobjs.pl: libc.a, libm.a, libmvec.a where there is one, libresolv.a,
# libBrokenLocale.a, libg.a, libmcheck.a, and crt1.o's parts, crti.o and
# crtn.o; libutil.a, libanl.a, libpthread.a, librt.a and libdl.a are
# empty), each C object as c2ff's pass of its AST (tu.c2ff), each asm
# object as its .s and what glibc's compiler made of it.
#
#   make all-units       the .i or .s of each, and each C object's pass
#
# A C object's AST is made for its pass and then deleted (all of glibc's
# take some 16 GB): c2ff takes its pass while the .i is the same, and the
# pass is made again only where c2ff's pass itself changed (c2ff exits 3:
# the AST is made again; unit.sh). Each object's heavy step runs in one of
# the machine's shared slots (slot.sh), make -j3 at most.
SLOT := $(RUN)
ALLOBJS = $(shell perl allobjs.pl $(OBJ) | cut -d' ' -f2)
# (worked out once, where a target needs it)
ALLFILES = $(eval ALLFILES := $(shell $(MKID) $(OBJ) $(GLIBC_SRC) $(ALLOBJS:%=%.o)))$(ALLFILES)
# (and long double's soft-fp, as the ldouble milestone has it: libgcc's on
# a gcc build, glibc's own code, which ttpc's long double calls)
# (not libmvec's vector functions on aarch64 yet: their C is gcc's arm_neon.h
# and arm_sve.h, __Float32x4_t, __SVFloat32_t and gcc's __builtin_aarch64_*,
# which clang does not read and ttpc's vector, x86_64's alone, does not take)
ALLCSKIP_aarch64 := mathvec/advsimd/% mathvec/sve/%
ALL_C = $(filter-out $(ALLCSKIP_$(GTARGET)),$(patsubst $(I)/%.i,%,$(filter %.i,$(ALLFILES)))) $(filter soft-fp/%,$(OBJS_ldouble))
ALL_ASM = $(patsubst $(I)/%.s,%,$(filter %.s,$(ALLFILES)))
# crt1.o's parts, crti.o and crtn.o, which a program links before libc.a:
# their definitions are the ones of a name libc.a defines too
# (_dl_relocate_static_pie, static-reloc's, not static PIE's)
ALL_CRT = $(shell perl allobjs.pl $(OBJ) crt | cut -d' ' -f2)

CLANG_AST = $(C2FF_CLANG) -x c -include clang-prelude.h -Xclang -ast-dump=json \
	-fsyntax-only --target=$(CTARGET) $(PROGFLAGS) -std=gnu11 -fgnu89-inline -w

$(I)/%.c2ff: $(I)/%.i clang-prelude.h ../compiler/gen/c2ff.pl unit.sh
	@$(if $(CLANGFIX),$(CLANGFIX) $< $(call vecfix,$*) > $(I)/$*.clang.i;) \
	sh unit.sh $(GTARGET) $< $(I)/$*.json $(if $(CLANGFIX),$(I)/$*.clang.i,$<) $(CLANG_AST) $(call vecflag,$*)
	@touch $@

all-units: $(call csdeps,$(ALL_C)) $(ALL_ASM:%=$(I)/%.dump)
	@echo "all-units: $(words $(ALL_C)) C objects, $(words $(ALL_ASM)) asm objects"
all-passes: $(ALL_C:%=$(I)/%.c2ff) $(LIBGCC_glibc:%=$(LI)/%.c2ff)
	@echo "all-passes: c2ff.pl's pass of $(words $(ALL_C)) C objects (for c2ff-glibc)"
.PHONY: all-units all-passes

# Each C object alone (all-survey): c2ff of its pass, from the names its
# object defines (nm), as what c2ff makes of it ($(I)/x.one.ff.txt) or why
# it cannot yet ($(I)/x.one.err, its last line c2ff's message); the names
# it takes from other objects are left out (c2ff says so). A count of the
# objects done and the reasons of the others, most first.
# An object that defines nothing (riscv64's dirent/readdir.o: readdir64's
# object defines readdir too) has nothing to translate.
$(I)/%.one: $(I)/%.i $(CSEMA) $(CSVIEW)
	@roots=$$($(XPRE)nm --defined-only -g $(OBJ)/$*.o | awk 'NF == 3 { print $$3 }'); s=0; \
	if test -z "$$roots"; then echo "all-survey: $*: defines nothing" > $(I)/$*.one.err; : > $(I)/$*.one.ff.txt; \
	else $(SLOT) -v 9000000 -t 300 $(CPRUN) $(CSEMA) -l $(CSFLAGS) -n $(I)/$*.i $(if $(filter $*,$(CLANGVEC)),$(I)/$*.vec.i,$(I)/$*.i) \
	    $$roots > $(I)/$*.one.ff.txt 2> $(I)/$*.one.err || s=$$?; fi; \
	echo $$s > $@

all-survey: $(CLANGVEC:%=$(I)/%.vec.i) $(ALL_C:%=$(I)/%.one)
	@cd $(I) && n=0; ok=0; for o in $(ALL_C); do n=$$((n + 1)); test "$$(cat $$o.one)" = 0 && ok=$$((ok + 1)); done; \
	echo "all-survey: $$ok of $$n C objects in ff"; \
	for o in $(ALL_C); do test "$$(cat $$o.one)" = 0 || { tail -n 1 $$o.one.err | sed -e 's/ (at .*//' -e 's/^c2ff: //' -e 's/^csema: //'; }; done | sort | uniq -c | sort -rn | head -60
.PHONY: all-survey

# Each asm object's check (all-asm, with make -k): how many agree, and the
# others.
all-asm:
	-@$(MAKE) -k --no-print-directory $(ALL_ASM:%=$(I)/%.asmok) > $(I)/all-asm.log 2>&1
	@n=0; ok=0; for a in $(ALL_ASM); do n=$$((n + 1)); if test -e $(I)/$$a.asmok; then ok=$$((ok + 1)); else echo "all-asm: $$a: not yet"; fi; done; \
	echo "all-asm: $$ok of $$n asm objects byte for byte (make's output in $(I)/all-asm.log)"
.PHONY: all-asm

# All of glibc in ff (glibc.ff, and the folder glibc/ a program includes):
# c2ff's of every C object, from every name the objects define (nm) and
# what the asm objects name from elsewhere, then s2ff's of every asm
# object, then the builtins and libatomic's functions, as a milestone's
# (its license at its root, each page's files' headers). The roots are in
# $(FF)/glibc.roots, one per line, the units in $(FF)/glibc.units, crt's
# first (ALL_CRT: a name two units define is the first's). What c2ff cannot
# translate yet is left out (--keep-going): its reasons are in
# $(FF)/glibc.csema.err, "csema: left out: name" after why.
# (the asm page, with its headers more than 255 items, in layers: LAYERS)
LAYERS := perl -I../compiler/gen -MFF=node,layers,read_txt,write_txt -0777 -ne \
	'print write_txt(map { node($$_->{content}, layers(@{ $$_->{children} })) } read_txt($$_, $$ARGV))'
# (s2ff --zero too, on every target: of labels on one .zero the first of
# these is the object, the others its aliases; dl-debug-symbols.S's
# _r_debug: and _r_debug_extended:, of which csema makes _r_debug_extended,
# a root, and _r_debug, which tests read, is an alias of it)
ZEROS_glibc := $(ZEROS_stdio) $(ZEROS_start) _r_debug
# libgcc_eh's unwinder, which a static program has from gcc (glibc's
# __pthread_unwind, backtrace): on riscv64 and x86_64 libgcc's own in ff (src/libgcc,
# as the milestone unwind has it), its units after glibc's, as gcc links
# libgcc_eh.a after libc.a, the tree's root license with libgcc's
# (license-libgcc.ff.txt), and _Unwind_Resume and __gcc_personality_v0 among
# the roots, which ttpc's landing pads and LSDAs name (ehtable.pl): with the
# unwinder in the program ttpc writes its .eh_frame, -g or not (the tests
# keep -g, TTPCFLAGS_tests); elsewhere not in ff yet, its names weak
# (address 0), as for a program that never unwinds
LIBGCC_TARGETS := riscv64 x86_64 aarch64 arm
UNWIND_glibc := $(if $(filter $(LIBGCC_TARGETS),$(GTARGET)),,_Unwind_ForcedUnwind _Unwind_GetCFA _Unwind_Backtrace _Unwind_GetIP)
# and libgcc's conversions of _Float16 and __bf16, which gcc calls where the
# target has no instruction for them and ttpc where it names them
# (cc_sfnames: __extendhfsf2, __truncsfbf2, ...): a program's, as coreutils'
# od -t fH and fB (ttpc stopped there: cannot compile, its helper in no
# tree); roots of their own (ROOTS_hf), as nothing of glibc calls them. On
# aarch64 those of bfloat and of a long double (its _Float16 and float or
# double convert by fcvt); none on arm, where gcc has no _Float16 and no
# conversion to __bf16 by default ("not supported on this target")
LIBGCC_HF_riscv64 := extendhfsf2 extendhfdf2 extendhftf2 extendbfsf2 trunctfhf2 truncdfhf2 truncsfhf2 trunctfbf2 \
	truncdfbf2 truncsfbf2 trunchfbf2 truncbfhf2 fixhfsi fixhfdi fixunshfsi fixunshfdi floatsihf floatdihf floatunsihf \
	floatundihf floatsibf floatdibf floatunsibf floatundibf fixhfti fixunshfti floattihf floatuntihf floattibf floatuntibf
LIBGCC_HF_x86_64 := extendhfsf2 extendhfdf2 extendhftf2 extendhfxf2 extendbfsf2 trunctfhf2 truncxfhf2 truncdfhf2 \
	truncsfhf2 trunctfbf2 truncxfbf2 truncdfbf2 truncsfbf2 trunchfbf2 fixhfti fixunshfti floattihf floatuntihf floattibf \
	floatuntibf eqhf2
LIBGCC_HF_aarch64 := extendhftf2 extendbfsf2 trunctfhf2 trunctfbf2 truncdfbf2 truncsfbf2 trunchfbf2 fixhfti fixunshfti \
	floattihf floatuntihf floatdibf floatundibf floattibf floatuntibf
LIBGCC_HF := $(if $(filter $(LIBGCC_TARGETS),$(GTARGET)),$(LIBGCC_HF_$(GTARGET)))
ROOTS_hf := $(LIBGCC_HF:%=__%)
# (and on aarch64 libgcc's sfp-exceptions, __sfp_handle_exceptions, which
# soft-fp's conversions there call and glibc's units define not: on x86_64
# glibc has it, riscv64's soft-fp raises its flags inline)
LIBGCC_HFEXC_aarch64 := sfp-exceptions
# and libgcc's complex multiply and divide (_mulsc3 ... _divtc3, each of the
# target's floating types), which csema calls for C's complex * and / as gcc
# does (__muldc3 ...): roots of their own (CXROOTS), no glibc code calls them
LIBGCC_CX_riscv64 := _mulsc3 _muldc3 _multc3 _divsc3 _divdc3 _divtc3
LIBGCC_CX_aarch64 := $(LIBGCC_CX_riscv64)
LIBGCC_CX_x86_64 := _mulsc3 _muldc3 _mulxc3 _multc3 _divsc3 _divdc3 _divxc3 _divtc3
LIBGCC_CX_arm := _mulsc3 _muldc3 _divsc3 _divdc3
LIBGCC_CX := $(LIBGCC_CX_$(GTARGET))
CXROOTS = $(patsubst _%,__%,$(LIBGCC_CX))
# and on x86_64 libgcc's cpuinfo (__cpu_model, __cpu_features2,
# __cpu_indicator_init), which builtins-x86_64.ff.txt's __builtin_cpu_supports
# reads, as gcc's does (csema's of xz's, gnulib's and coreutils' CRCs): roots
# of their own, as the complex ones
LIBGCC_CPU_x86_64 := cpuinfo
CPUROOTS_x86_64 := __cpu_model __cpu_features2 __cpu_indicator_init
# and libgcc's TImode runtime, which ttpc calls for i128 and u128 where the
# target has no instruction (cc_sfnames: __divti3 __udivti3 __modti3
# __umodti3, the conversions __floattisf ... __fixunsxfti): a program's, as
# rustc's u128 arithmetic (ttpc stopped there: no definition of the runtime
# function __udivti3, with glibc included lazily); roots of their own
# (ROOTS_ti), as nothing of glibc calls them. On 64-bit targets libgcc2's
# DImode units define them (_udivdi3.o is __udivti3, _fixdfdi.o __fixdfti:
# its word is 64 bits) and soft-fp's TF ones (floattitf ...); on riscv64 the
# division's count of leading zeros too (_clzdi2, _clz: __clzdi2,
# __clz_tab); the x87 ones (XF) on x86_64 alone; none on arm, which has no
# i128 (ttpc refuses it there)
LIBGCC_TI_aarch64 := _divdi3 _udivdi3 _moddi3 _umoddi3 _floatdisf _floatundisf _floatdidf _floatundidf floattitf floatuntitf \
	_fixsfdi _fixunssfdi _fixdfdi _fixunsdfdi fixtfti fixunstfti
LIBGCC_TI_riscv64 := $(LIBGCC_TI_aarch64) _clzdi2 _clz
LIBGCC_TI_x86_64 := $(LIBGCC_TI_aarch64) _floatdixf _floatundixf _fixxfdi _fixunsxfdi
LIBGCC_TI := $(if $(filter $(LIBGCC_TARGETS),$(GTARGET)),$(LIBGCC_TI_$(GTARGET)))
ROOTS_ti_aarch64 := __divti3 __udivti3 __modti3 __umodti3 __floattisf __floatuntisf __floattidf __floatuntidf __floattitf \
	__floatuntitf __fixsfti __fixunssfti __fixdfti __fixunsdfti __fixtfti __fixunstfti
ROOTS_ti_riscv64 := $(ROOTS_ti_aarch64)
ROOTS_ti_x86_64 := $(ROOTS_ti_aarch64) __floattixf __floatuntixf __fixxfti __fixunsxfti
ROOTS_ti := $(if $(LIBGCC_TI),$(ROOTS_ti_$(GTARGET)))
LIBGCC_glibc := $(if $(filter $(LIBGCC_TARGETS),$(GTARGET)),$(LIBGCC_EH) $(LIBGCC_HF) $(LIBGCC_TI) $(LIBGCC_HFEXC_$(GTARGET)) $(LIBGCC_CX) $(LIBGCC_CPU_$(GTARGET)))
WEAKS_glibc := $(WEAKS_stdio) $(WEAKS_start) $(UNWIND_glibc) $(WEAKS_unwind_$(GTARGET))
WITH_glibc := $(if $(LIBGCC_glibc),$(WITH_unwind_$(GTARGET)))
# (glibc's asm that s2ff takes: all of it; but on riscv64, crtn is the end
# of crti's _init and _fini, s2ff --then, as in a milestone)
GLIBC_THEN = $(if $(filter-out riscv64,$(GTARGET)),$(filter csu/crtn,$(ALL_ASM)))
GLIBC_ASM = $(filter-out $(GLIBC_ASMSKIP_$(GTARGET)) $(GLIBC_THEN),$(ALL_ASM)) $(if $(LIBGCC_glibc),$(LIBGCC_EH_ASM:%=libgcc/%))
# the roots the lists add, beside what glibc's objects define
GLIBC_ROOTLIST = $(if $(filter arm,$(GTARGET)),,$(ROOTS_ldouble)) $(ROOTS_hf) $(ROOTS_ti) $(if $(LIBGCC_glibc),_Unwind_Resume __gcc_personality_v0 $(CXROOTS) $(CPUROOTS_$(GTARGET)))
# (the lists glibc.roots, glibc.units and glibc.asmnames are made of, a file
# written only when one of them changes (glibc.lists.new each time): a name
# added to a list, whose file is older than the roots, made nothing again.
# LIBGCC_TI's libgcc/_udivdi3.i was the libgcc milestone's since 11-17, so
# ROOTS_ti and LIBGCC_TI reached no built folder, and the ports-check of
# 59661f31 passed without them, 2026-12-29)
# (EHROOTS_glibc: the libgcc_eh objects, C and asm, whose global names are all
# roots, below; in the lists so that the folders are made again where it is new)
EHROOTS_glibc = $(if $(LIBGCC_glibc),$(LIBGCC_EH) $(LIBGCC_EH_ASM))
GLIBC_LISTS = ALL_C ALL_CRT GLIBC_ASM GLIBC_THEN LIBGCC_glibc GLIBC_ROOTLIST ZEROS_glibc WEAKS_glibc WITH_glibc EHROOTS_glibc
$(FF)/glibc.lists: FORCE
	$(shell mkdir -p $(FF))$(file >$@.new,$(foreach v,$(GLIBC_LISTS),$(v): $(strip $($(v)))$(nl)))
	@cmp -s $@.new $@ || cp $@.new $@
# (and every global name of libgcc_eh's objects, as gccrt roots libgcc's (libgcc.roots): Rust's std calls
# _Unwind_FindEnclosingFunction, a frame registry __register_frame_info; F-37's batch, 2026-12-30)
$(FF)/glibc.roots: $(FF)/glibc.lists $(call csdeps,$(ALL_C)) $(GLIBC_ASM:%=$(I)/%.dump) $(GLIBC_THEN:%=$(I)/%.dump) $(LIBGCC_glibc:%=$(I)/libgcc/%.i)
	mkdir -p $(FF)
	{ for o in $(ALL_C); do $(XPRE)nm --defined-only -g $(OBJ)/$$o.o | awk 'NF == 3 { print $$3 }'; done; \
	  for a in $(GLIBC_ASM); do $(XPRE)objdump -t $(I)/$$a.ref.o | awk '/\*UND\*/ { print $$NF }'; done; \
	  $(foreach o,$(EHROOTS_glibc),$(XPRE)nm --defined-only -g $(LOBJ)/$(o).o | awk 'NF == 3 { print $$3 }';) \
	  for r in $(GLIBC_ROOTLIST); do echo $$r; done; } | sort -u > $@
	for o in $(filter $(ALL_CRT),$(ALL_C)) $(filter-out $(ALL_CRT),$(ALL_C)); do echo "$(I)/$$o.json=$(I)/$$o.i"; done > $(FF)/glibc.units
	for o in $(LIBGCC_glibc); do echo "$(I)/libgcc/$$o.json=$(I)/libgcc/$$o.i"; done >> $(FF)/glibc.units

# The globals glibc's asm defines, csema -X each: a C tag of one takes its kind word,
# struct flock's flock struct beside syscall-template's flock, which a program's
# flock (fd, op) reached (misc's test-errno-linux; fault 40)
$(FF)/glibc.asmnames: $(FF)/glibc.lists $(GLIBC_ASM:%=$(I)/%.dump)
	mkdir -p $(FF)
	for a in $(GLIBC_ASM); do $(XPRE)objdump -t $(I)/$$a.ref.o | awk '$$2 ~ /[gw]/ && $$4 != "*UND*" && NF >= 6 { print $$NF }'; done | sort -u | awk '{ print "-X"; print }' > $(FF)/glibc.asmnames

$(FF)/glibc.ff: $(FF)/glibc.roots $(FF)/glibc.asmnames $(CSEMA) $(CSVIEW) $(GLIBC_ASM:%=$(I)/%$(SSRC)) builtins.ff.txt $(X87B) $(ARMB) $(STDBIT) $(wildcard builtins-$(GTARGET).ff.txt) $(ATOMICS) license.ff.txt license-libgcc.ff.txt $(S2FFDEPS) | $(FFTEXTT)
	cp $(if $(LIBGCC_glibc),license-libgcc.ff.txt,license.ff.txt) $(FF)/glibc.ff.txt
	$(file >$(FF)/glibc.csunits,$(foreach o,$(filter $(ALL_CRT),$(ALL_C)) $(filter-out $(ALL_CRT),$(ALL_C)) $(LIBGCC_glibc:%=libgcc/%),$(call csread,$(o))$(nl)))
	$(call cslock,glibc) $(SLOT) $(call csmem,glibc) -t $(call cstime,glibc,3600) $(call cstrans,glibc) -k @$(FF)/glibc.asmnames -K $(FF)/glibc.statics $(foreach z,$(ZEROS_glibc),-Z $(z)) $(foreach w,$(WEAKS_glibc),-W $(w)) $(foreach w,$(WITH_glibc),--with $(w)) \
	    @$(FF)/glibc.csunits -- @$(FF)/glibc.roots >> $(FF)/glibc.ff.txt 2> $(FF)/glibc.csema.err \
	    || { tail -5 $(FF)/glibc.csema.err; exit 1; }
	@# (each asm object's s2ff, a tenth of a second, in no slot: slot.sh -n; through the slots
	@# x86_64's 373 waited some 6 hours behind the other lanes' long steps, 2026-11-17)
	echo 'glibc asm:' > $(FF)/glibc.asm.page.txt
	$(S2FFH) $(GLIBC_ASM:%=$(I)/%.s) > $(FF)/glibc.asm.hdr && sed 's/^/  /' $(FF)/glibc.asm.hdr >> $(FF)/glibc.asm.page.txt
	for a in $(GLIBC_ASM); do \
	    then=; test $$a = csu/crti && test -n "$(GLIBC_THEN)" && then="--then $(I)/csu/crtn$(SSRC) $(I)/csu/crtn.dump"; \
	    $(RUN) -n -t 60 $(S2FF) --items $(foreach p,$(PLT_$(GTARGET)),--plt $(p)) $(foreach z,$(ZEROS_glibc),--zero $(z)) $(I)/$$a$(SSRC) $(I)/$$a.dump $$then > $(FF)/glibc.asm.txt || exit 1; \
	    sed 's/^/  /' $(FF)/glibc.asm.txt >> $(FF)/glibc.asm.page.txt; \
	done
	$(LAYERS) $(FF)/glibc.asm.page.txt >> $(FF)/glibc.ff.txt
	{ $(BUILTINS); cat $(STDBIT) $(wildcard builtins-$(GTARGET).ff.txt) $(ATOMICS); } >> $(FF)/glibc.ff.txt
	$(FFTEXT) ff $(FF)/glibc.ff.txt > $@

# the list of a kind of object, for a look at it: make print-ALL_ASM
print-%:
	@echo $($*)

# ---- libgcc in ff -----------------------------------------------------------------
# libgcc, gcc's runtime (src/libgcc), as glibc above: gcc 16's own source as
# flake.nix pins it (nixpkgs' gcc16, the derivation of GLIBC_CC, its
# patches applied), libgcc.a and libgcc_eh.a built for GTARGET as gcc's
# are, with GLIBC_CC itself and the C library's headers gcc's libgcc was
# built with (LIBGCC_HEADERS), in a folder of its own, LBUILD (not under
# glibc's BUILD: one libgcc for all of them). Every object's .text is the
# same as gcc's own libgcc.a's (../libgcc/mkref.sh checks it). build.log
# keeps each command, which ../libgcc/mki.pl runs again with -E: the .i of
# each object in $(I)/libgcc (a .S's .s), whose AST clang makes of a copy
# (../libgcc/clangfix.pl: gcc's modes of libgcc's own, HF, HC and BF) as
# gnu23, the C gcc 16 compiles libgcc's C as.
#
#   make libgcc-ref      gcc's source, configured; libgcc built -> LOBJ
#
# The tree, $(FF)/libgcc.ff (pages gcc libgcc: and gcc asm:, as glibc.ff's
# glibc string: ...): c2ff of every C object of libgcc.a and libgcc_eh.a,
# from every name they define, and s2ff of the asm objects, then the
# builtins, as a milestone's; its license at its root
# (../libgcc/license.ff.txt), each page with its files' headers. What c2ff
# cannot translate yet is left out (--keep-going), with why, in
# $(FF)/libgcc.csema.err: riscv64's syscall_5_args (feature_bits.c's ecall),
# arm's __floatbitintdf (an asm of two register outputs) and
# __gcc_personality_v0 (no __builtin_eh_return_data_regno there); x86_64
# and aarch64 none. clang reads neither atomic.c (it redefines gcc's
# __sync builtins) nor strub.c (__builtin_stack_address, which clang lacks).
# x86_64 (gcc's libgcc built with -mlong-double-80): its long double is
# x87's, as ttpc's there, and __float128 (TF) ff's float128; clang does
# not read the decimal float of libbid and dfp-bit.c (LIBGCC_DFP: clang has
# no _Decimal32, _Decimal64, _Decimal128). Its asm: the ms_abi register
# saves of i386/cygming's stubs and the split stack's morestack.S.
# the shared reference (the user, 2026-10-28), as glibc-gcc16: built once with
# make libgcc-ref, then only read by the checks of every lane
export LIBGCC_SRC := $(LBUILD)/gcc-16.2.0
LI := $(I)/libgcc
# The objects of libgcc.a and libgcc_eh.a: its C and asm (LIBGCC_C and
# LIBGCC_ASM, above) and what clang cannot read (libgcc.roots checks the
# list against them)
LIBGCC_NOCLANG_riscv64 := atomic strub
LIBGCC_DFP := bid_decimal_globals bid_decimal_data bid_binarydecimal bid_convert_data _isinfd32 _isinfd64 _isinfd128 \
	bid64_noncomp bid128_noncomp bid128_fma bid_round bid_from_int bid64_add bid128_add bid64_div bid128_div bid64_mul \
	bid128_mul bid64_compare bid128_compare bid128 bid32_to_bid64 bid32_to_bid128 bid64_to_bid128 bid64_to_int32 \
	bid64_to_int64 bid64_to_uint32 bid64_to_uint64 bid128_to_int32 bid128_to_int64 bid128_to_uint32 bid128_to_uint64 \
	_addsub_sd _div_sd _mul_sd _eq_sd _ne_sd _lt_sd _gt_sd _le_sd _ge_sd _sd_to_si _sd_to_di _sd_to_usi _sd_to_udi \
	_si_to_sd _di_to_sd _usi_to_sd _udi_to_sd _sd_to_sf _sd_to_df _sd_to_xf _sd_to_tf _sf_to_sd _df_to_sd _xf_to_sd \
	_tf_to_sd _sd_to_dd _sd_to_td _unord_sd _hf_to_sd _sd_to_hf _addsub_dd _div_dd _mul_dd _eq_dd _ne_dd _lt_dd _gt_dd \
	_le_dd _ge_dd _dd_to_si _dd_to_di _dd_to_usi _dd_to_udi _si_to_dd _di_to_dd _usi_to_dd _udi_to_dd _dd_to_sf _dd_to_df \
	_dd_to_xf _dd_to_tf _sf_to_dd _df_to_dd _xf_to_dd _tf_to_dd _dd_to_sd _dd_to_td _unord_dd _hf_to_dd _dd_to_hf \
	_addsub_td _div_td _mul_td _eq_td _ne_td _lt_td _gt_td _le_td _ge_td _td_to_si _td_to_di _td_to_usi _td_to_udi \
	_si_to_td _di_to_td _usi_to_td _udi_to_td _td_to_sf _td_to_df _td_to_xf _td_to_tf _sf_to_td _df_to_td _xf_to_td \
	_tf_to_td _td_to_sd _td_to_dd _unord_td _hf_to_td _td_to_hf fixsdbitint floatbitintsd fixsdti fixunssdti floattisd \
	floatuntisd fixddbitint floatbitintdd fixddti fixunsddti floattidd floatuntidd fixtdbitint floatbitinttd fixtdti \
	fixunstdti floattitd floatuntitd
LIBGCC_NOCLANG_x86_64 := strub $(LIBGCC_DFP)
LIBGCC_NOCLANG_aarch64 := strub $(LIBGCC_DFP)
# (arm's: fixed-bit.c's fixed point, _Fract and _Accum (ISO/IEC TR 18037),
# which ttpc has no type of: 1602 objects, by their source in build.log)
# (libgcc2.c's four of AEABI's base procedure call standard, pcs
# ("aapcs"), are ff's base pcs functions)
LIBGCC_NOCLANG_arm = $(LIBGCC_ASMWEAK_arm) strub $(LIBGCC_FIXEDE)
LIBGCC_NOCLANG = $(LIBGCC_NOCLANG_$(GTARGET))

libgcc-ref: $(LOBJ)/libgcc.a
$(LOBJ)/libgcc.a:
	$(RUN) -t 3600 sh ../libgcc/mkref.sh $(LBUILD) $(abspath ../..) $(TRIPLE) $(JOBS)
	mkdir -p $(LBUILD)/gcroots
	nix build --out-link $(LBUILD)/gcroots/HEADERS $$(echo $(LIBGCC_HEADERS) | cut -d/ -f1-4)
	nix build --out-link $(LBUILD)/gcroots/CC $$(echo $(GLIBC_CC) | cut -d/ -f1-4)

.NOTINTERMEDIATE: $(LI)/%.i $(LI)/%.s $(LI)/%.json
$(LI)/%.i: $(LOBJ)/libgcc.a | $(MKIT) $(CPP) $(PREDEF)
	$(RUN) -t 120 $(MKI) --libgcc --cpp $(CPPE) $(LOBJ) $(LI) $*.o > /dev/null
$(LI)/%.s: $(LOBJ)/libgcc.a | $(MKIT) $(CPP) $(PREDEF)
	$(RUN) -t 120 $(MKI) --libgcc --cpp $(CPPE) $(LOBJ) $(LI) $*.o > /dev/null
#pccache< ljson
# (x86_64's: the shadow stack's builtins (-mshstk, as gcc's
# -fcf-protection -mshstk), the casts of longlong.h's asm
# outputs, which gcc takes as their lvalues; unwind-dw2's intrinsics
# headers as glibc's SSE4.2 units have them, clangvec.pl)
LCLANG_x86_64 := -mshstk -Wno-invalid-gnu-asm-cast
LCLANGVEC_x86_64 := unwind-dw2
# (aarch64's: aarch64.h, the unwinder's builtins of gcc that clang has not)
LCLANG_aarch64 := -include ../libgcc/aarch64.h
# (arm's: soft-fp's casts of asm outputs, as x86_64's)
LCLANG_arm := -Wno-invalid-gnu-asm-cast
$(LI)/%.json: $(LI)/%.i ../libgcc/clangfix.pl ../libgcc/aarch64.h clangvec.pl clang-prelude.h
	perl ../libgcc/clangfix.pl --target $(GTARGET) $< $(if $(filter $*,$(LCLANGVEC_$(GTARGET))),| perl clangvec.pl) > $(LI)/$*.clang.i
	$(if $(filter $*,$(LIBGCC_FIXEDC)),$(RUNN),$(RUN)) -t 300 $(C2FF_CLANG) -x c $(if $(filter $*,$(LIBGCC_FIXEDC)),-ffixed-point,-include clang-prelude.h $(LCLANG_$(GTARGET))) -Xclang -ast-dump=json \
	    -fsyntax-only --target=$(CTARGET) -std=gnu23 -fgnu89-inline -w $(LI)/$*.clang.i > $@
	$(if $(filter arm,$(GTARGET)),sed -i 's/"__Sync_/"__sync_/g' $@)
#pccache> ljson
# (c2ff-crosscheck's pass of a libgcc object, c2ff-passes and c2ff-libgcc:
# from its AST, which stays; a static pattern, so that a unit whose AST is not
# made yet does not take glibc's rule, $(I)/%.c2ff, of the .i alone)
$(LIBGCC_C:%=$(LI)/%.c2ff): $(LI)/%.c2ff: $(LI)/%.json ../compiler/gen/c2ff.pl
	$(if $(filter $*,$(LIBGCC_FIXEDC)),$(RUNN),$(RUN)) -t 300 perl ../compiler/gen/c2ff.pl --pass --target $(GTARGET) $<=$(LI)/$*.i
	@touch $@

# (the lists themselves: libgcc.roots checks them against gcc's archives,
# so it is made again when one changes, a file touched only then)
$(FF)/libgcc.lists: FORCE
	@mkdir -p $(FF); echo '$(LIBGCC_C) / $(LIBGCC_ASM) / $(LIBGCC_NOCLANG)' | cmp -s - $@ || echo '$(LIBGCC_C) / $(LIBGCC_ASM) / $(LIBGCC_NOCLANG)' > $@
FORCE:
.PHONY: FORCE
$(FF)/libgcc.roots $(FF)/libgcc.units &: $(FF)/libgcc.lists $(LIBGCC_C:%=$(LI)/%.i) $(LIBGCC_ASM:%=$(LI)/%.dump)
	mkdir -p $(FF)
	test "$$(for a in libgcc.a libgcc_eh.a; do $(XPRE)ar t $(LOBJ)/$$a; done | sed 's/\.o$$//' | sort)" = "$$(echo $(LIBGCC_C) $(LIBGCC_ASM) $(LIBGCC_NOCLANG) | tr ' ' '\n' | sort)" \
	    || { echo "libgcc: LIBGCC_C, LIBGCC_ASM and LIBGCC_NOCLANG are not the objects of $(LOBJ)/libgcc.a and libgcc_eh.a"; exit 1; }
	for o in $(LIBGCC_C); do $(XPRE)nm --defined-only -g $(LOBJ)/$$o.o | awk 'NF == 3 { print $$3 }'; done | sort -u > $(FF)/libgcc.roots
	for o in $(LIBGCC_C); do echo "$(LI)/$$o.json=$(LI)/$$o.i"; done > $(FF)/libgcc.units

$(FF)/libgcc.ff: $(FF)/libgcc.roots $(FF)/libgcc.units $(CSEMA) $(CSVIEW) builtins.ff.txt $(X87B) $(ARMB) $(STDBIT) $(wildcard builtins-$(GTARGET).ff.txt) $(ATOMICS) ../libgcc/license.ff.txt $(S2FFDEPS) | $(FFTEXTT)
	cp ../libgcc/license.ff.txt $(FF)/libgcc.ff.txt
	$(file >$(FF)/libgcc.csunits,$(foreach o,$(LIBGCC_C),$(LI)/$(o).i$(nl)))
	$(call cslock,libgcc) $(RUN) $(call csmem,libgcc) -t $(call cstime,libgcc,900) $(call cstrans,libgcc) -k -p gcc @$(FF)/libgcc.csunits -- @$(FF)/libgcc.roots \
	    >> $(FF)/libgcc.ff.txt 2> $(FF)/libgcc.csema.err || { tail -5 $(FF)/libgcc.csema.err; exit 1; }
	echo 'gcc asm:' > $(FF)/libgcc.asm.page.txt
	@# (s2ff --header's stop stops the page, as in the milestones' and glibc's: through
	@# a pipe into sed it did not, and a page without the asm's license was written)
	$(S2FFH) $(LIBGCC_ASM:%=$(LI)/%.s) > $(FF)/libgcc.asm.hdr && sed 's/^/  /' $(FF)/libgcc.asm.hdr >> $(FF)/libgcc.asm.page.txt
	for a in $(LIBGCC_ASM); do \
	    $(RUN) -t 60 $(S2FF) --items $(LI)/$$a$(SSRC) $(LI)/$$a.dump > $(FF)/libgcc.asm.txt || exit 1; \
	    sed 's/^/  /' $(FF)/libgcc.asm.txt >> $(FF)/libgcc.asm.page.txt; \
	done
	$(LAYERS) $(FF)/libgcc.asm.page.txt >> $(FF)/libgcc.ff.txt
	{ $(BUILTINS); cat $(STDBIT) $(wildcard builtins-$(GTARGET).ff.txt) $(ATOMICS); } >> $(FF)/libgcc.ff.txt
	$(FFTEXT) ff $(FF)/libgcc.ff.txt > $@
	@echo "libgcc.ff: $$(grep -c '^csema: left out' $(FF)/libgcc.csema.err) names left out, why in $(FF)/libgcc.csema.err"
# (and its cross-check, c2ff.pl's page from each unit's pass, as csema's)
c2ff-libgcc: $(LIBGCC_C:%=$(LI)/%.c2ff) $(FF)/libgcc.ff
	@mkdir -p $(C2FFOUT)
	@$(RUN) -t 900 perl ../compiler/gen/c2ff.pl --keep-going --page gcc --target $(GTARGET) @$(FF)/libgcc.units -- @$(FF)/libgcc.roots > $(C2FFOUT)/libgcc.page 2> $(C2FFOUT)/libgcc.err
	@sh ../compiler/gen/pageprefix.sh "c2ff-libgcc ($(GTARGET))" ../libgcc/license.ff.txt $(C2FFOUT)/libgcc.page $(FF)/libgcc.ff.txt $(GTARGET)
.PHONY: c2ff-libgcc

# The tree's own check: libgcc-licenses, its license at its root and each
# page's files' headers (also of its folder, the files a program includes).
# Its functions are checked by the milestones gccrt and unwind (above),
# against gcc's libgcc.a and libgcc_eh.a, and their round trip is
# gccrt-roundtrip's (libgcc-roundtrip), with glibc's C, which they call.
$(FF)/gccrt.ff: $(FF)/libgcc.roots
libgcc-roundtrip: gccrt-roundtrip
libgcc-licenses: $(FF)/libgcc.ff $(FF)/libgcc/index.ff | $(LICENSEST)
	$(LICENSES) --pages $(FF)/libgcc.ff $(FF)/libgcc/*.ff
# (and its asm, as glibc's: ttpc makes each object's bytes, asm-check's way)
LIBGCC_ASMCHECK = $(LIBGCC_ASM) $(LIBGCC_ASMWEAK_$(GTARGET))
libgcc-asm-check: $(LIBGCC_ASMCHECK:%=$(LI)/%.asmok)
	@for a in $(LIBGCC_ASMCHECK); do cat $(LI)/$$a.asmok; done
libgcc-checks: libgcc-roundtrip libgcc-licenses libgcc-asm-check
.PHONY: libgcc-ref libgcc-checks libgcc-licenses libgcc-roundtrip libgcc-asm-check

# ---- s2ff, the Perl's cross-check (here: it needs ALL_ASM and LIBGCC_ASMCHECK) ----
# s2ff-crosscheck: tools/s2ff.ff (S2FF) against the Perl (S2FFPL) on every
# asm object of glibc (x86_64's libmvec too) and
# libgcc's (LIBGCC_ASMCHECK), each run as the build runs it (s2ffcheck.sh:
# --facts, --items, --size, the page, --items with the pages' --zero and
# --plt; aarch64's --skip and --locals, x86_64's --align; crti with crtn's
# --then), then --header of glibc's and libgcc's lists: output, messages,
# status and facts byte for byte. Run it before ports goes into main, with
# mki-crosscheck and cpp-crosscheck.
S2FFCHECK = $(filter-out $(GLIBC_ASMSKIP_$(GTARGET)),$(ALL_ASM))
S2FFX := $(BUILD)/s2ffcheck
s2ff-crosscheck: $(S2FFCHECK:%=$(I)/%.dump) $(LIBGCC_ASMCHECK:%=$(LI)/%.dump) $(S2FFDEPS)
	$(file >$(S2FFX).stems,$(S2FFCHECK:%=$(I)/%) $(LIBGCC_ASMCHECK:%=$(LI)/%))
	@$(RUN) -t 36000 sh s2ffcheck.sh -t $(GTARGET) -p "perl $(S2FFPL)" -f "$(S2FF)" -o $(S2FFX) -s $(SSRC) \
	    -z "$(ZEROS_glibc)" -l "$(PLT_$(GTARGET))" $$(cat $(S2FFX).stems)
	@set -e; d=$(S2FFX)/h; mkdir -p $$d; for l in glibc libgcc; do \
	    if test $$l = glibc; then fs="$(GLIBC_ASM:%=$(I)/%.s)"; else fs="$(LIBGCC_ASM:%=$(LI)/%.s)"; fi; \
	    s=0; perl ../compiler/gen/s2ff.pl --header $$fs > $$d/p.out 2> $$d/p.err || s=$$?; echo "exit $$s" >> $$d/p.err; \
	    s=0; $(S2FFH) $$fs > $$d/f.out 2> $$d/f.err || s=$$?; echo "exit $$s" >> $$d/f.err; \
	    cmp -s $$d/p.out $$d/f.out && cmp -s $$d/p.err $$d/f.err || { echo "s2ff-crosscheck: --header of $$l's asm differs ($$d)"; exit 1; }; \
	    echo "s2ff-crosscheck: --header of $$l's $$(echo $$fs | wc -w) asm files the same"; done
.PHONY: s2ff-crosscheck

# ---- glibc's own tests -----------------------------------------------------------
# The tests of an area of glibc (AREA: one of its directories, string,
# stdlib, ...), its programs tst-*, built two ways and run, as a
# milestone's program is: what glibc's build makes of each, linked
# statically with gcc against libc.a and libsupport (glibc's library for its
# tests), and through c2ff, the test's C and libsupport's in ff, with ttpc
# against all of glibc in ff (the folder glibc, above). Each runs with V and
# without (CPUS); a test is equal where every run exits with the same status
# and prints the same, on stdout and stderr. The table, TBUILD/AREA.table:
# a line of counts, then each test, equal (and glibc's word for its
# status: PASS, UNSUPPORTED, FAIL), differ (how) or not yet (the step and
# why).
#
#   make tests-ref AREA=string
#
# glibc's build makes the tests: make check of the area with
# run-built-tests=no compiles and links them and runs none (its own checks
# of the headers fail without a run, and are not ours). make check writes
# into its build, so the tests have a glibc-ref of their own, TBUILD
# (BUILD/tests, some 1 GB, minutes; BUILD's obj may be another build's),
# whose libsupport (libsupport_nonshared.a) they take too. The area's log,
# TOBJ/AREA.log, has each test's link command, and so its objects
# (tests.pl mk, TBUILD/AREA.mk); the .i of each, and of libsupport's
# objects (build.log), is its command again with cpp (mki --log --cpp), its
# c2ff pass as for all of glibc. Each test's steps (gcc's link, c2ff,
# ttpc, the runs) go on where one fails, and its result says which did:
# TFF/test.result, the steps' logs next to it.
TESTS_PATTERN ?= tst-*
TBUILD := $(BUILD)/tests
TOBJ := $(TBUILD)/obj
TI := $(TBUILD)/i
TFF := $(TBUILD)/ff/$(AREA)
TLOGS := --log $(TOBJ)/build.log --log $(TOBJ)/$(AREA).log
# All the tests' units of a tests build, for make predef and
# cpp-tests-crosscheck: every object the logs of its areas (those of TAREAS
# made, make tests-ref AREA=x) compile, and libsupport's
TXAREAS = $(foreach a,$(TAREAS),$(if $(wildcard $(TOBJ)/$(a).log),$(a)))
TXLOGS = --log $(TOBJ)/build.log $(TXAREAS:%=--log $(TOBJ)/%.log)
TXUNITS = $(eval TXUNITS := $(sort $(if $(TXAREAS),$(shell perl -ne 'print "$$1\n" if / -c / && m{ -o (?:\Q$(TOBJ)\E|\Q$(realpath $(TOBJ))\E)/(\S+)\.o[sS]? }' $(TXAREAS:%=$(TOBJ)/%.log)) \
	$(shell ar t $(TOBJ)/support/libsupport_nonshared.a | sed 's/\.oS$$//; s/^/support\//'))))$(TXUNITS)

# The inner make builds glibc alone, with AREA empty: AREA would come down
# in MAKEFLAGS, and with it the -include below, whose .mk needs a libc.a of
# TBUILD's own tests, one folder deeper, and so on without end (on
# 2026-10-20 that froze the machine). A tests build within a tests build,
# or a make nested past MAKELEVEL 8, stops (the guards below).
$(TOBJ)/libc.a:
	$(RUN) -t 3600 $(MAKE) --no-print-directory BUILD=$(TBUILD) AREA= glibc-ref

# Some tests a subdir's Makefile lists only with run-built-tests=yes:
# localedata's (all but its test-srcs) and stdio-common's mtrace ones. The
# area's subdir make builds them by name with run-built-tests=yes, and runs
# none (only the programs are its goals); its commands go into the area's
# log too, after make check's.
TGATED_localedata = tst_iswalnum tst_iswalpha tst_iswcntrl tst_iswctype tst_iswdigit tst_iswgraph tst_iswlower \
	tst_iswprint tst_iswpunct tst_iswspace tst_iswupper tst_iswxdigit tst_mblen tst_mbrlen tst_mbrtowc tst_mbsrtowcs \
	tst_mbstowcs tst_mbtowc tst_strcoll tst_strfmon tst_strxfrm tst_swscanf tst_towctrans tst_towlower tst_towupper \
	tst_wcrtomb tst_wcscat tst_wcschr tst_wcscmp tst_wcscoll tst_wcscpy tst_wcscspn tst_wcslen tst_wcsncat tst_wcsncmp \
	tst_wcsncpy tst_wcspbrk tst_wcsrtombs tst_wcsspn tst_wcsstr tst_wcstod tst_wcstok tst_wcstombs tst_wcswidth \
	tst_wcsxfrm tst_wctob tst_wctomb tst_wctrans tst_wctype tst_wcwidth \
	bug-iconv-trans bug-setlocale1 bug-usesetlocale tst-bz12701-lc tst-bz13988 tst-c-utf8-consistency tst-digits \
	tst-iconv-emojis-trans tst-iconv-math-trans tst-leaks tst-locale-loadlocale tst-mbswcs1 tst-mbswcs2 tst-mbswcs3 \
	tst-mbswcs4 tst-mbswcs5 tst-mbswcs6 tst-scanf-width-digit tst-scanf-width-point tst-setlocale tst-setlocale2 \
	tst-setlocale3 tst-sscanf tst-strfmon1 tst-wctype tst-xlocale1 tst-xlocale2 bug-setlocale1-static
TGATED_stdio-common = tst-printf-bz18872 tst-printf-bz25691 tst-printf-fp-free tst-printf-fp-leak tst-vfprintf-width-prec
TGATED = $(TGATED_$(AREA))
# (a make that finds a test's program or object up to date logs no command
# of it: the area's test files, their names from the area's own make beside
# tests-env.mk, go first, so the log is whole even when it is made again)
$(TOBJ)/$(AREA).log: | $(TOBJ)/libc.a
	@$(call refguard,$(TOBJ)) true
	$(call refguard,$(TOBJ)) if test -d $(TOBJ)/$(AREA); then for t in $$($(MAKE) -s --no-print-directory -C $(GLIBC_SRC)/$(AREA) ..=../ subdir=$(AREA) \
	    objdir=$(abspath $(TOBJ)) run-built-tests=yes -f Makefile -f $(abspath tests-env.mk) ttp-print-tests); do \
	    rm -f $(TOBJ)/$(AREA)/$$t $(TOBJ)/$(AREA)/$$t.o $(TOBJ)/$(AREA)/$$t.o.dt $(TOBJ)/$(AREA)/$$t.os $(TOBJ)/$(AREA)/$$t.so; done; fi
	-$(call refguard,$(TOBJ)) $(RUN) -t 3600 $(MAKE) -C $(TOBJ) -k -j$(JOBS) subdirs=$(AREA) check run-built-tests=no > $@.tmp 2>&1
	$(if $(TGATED),-$(call refguard,$(TOBJ)) $(RUN) -t 3600 $(MAKE) -C $(GLIBC_SRC)/$(AREA) ..=../ subdir=$(AREA) objdir=$(abspath $(TOBJ)) -k -j$(JOBS) run-built-tests=yes $(TGATED:%=$(abspath $(TOBJ))/$(AREA)/%) >> $@.tmp 2>&1)
	mv $@.tmp $@

$(TBUILD)/$(AREA).mk: $(TOBJ)/$(AREA).log tests.pl | $(TESTST)
	$(TESTS_FF) mk $(TOBJ) $(AREA) '$(TESTS_PATTERN)' > $@.tmp
	mv $@.tmp $@

# glibc's own environment of each test, its <test>-ENV (-ENV-only), as the
# area's subdir make gives it beside tests-env.mk, which prints it as make
# lines: TENVG_<test>, on the run line before the tests build's own TAENV
$(TBUILD)/$(AREA).env: $(TOBJ)/$(AREA).log tests-env.mk
	@$(call refguard,$(TOBJ)) true
	$(RUN) -t 600 $(MAKE) -s --no-print-directory -C $(GLIBC_SRC)/$(AREA) ..=../ subdir=$(AREA) objdir=$(abspath $(TOBJ)) run-built-tests=yes \
	    -f Makefile -f $(abspath tests-env.mk) TTP_LOCDIR=$(TLOCDIR) TTP_TZDATA=$(TZDATA) ttp-print-env > $@.tmp
	mv $@.tmp $@

ifneq ($(AREA),)
ifneq ($(filter %/tests,$(BUILD)),)
$(error AREA=$(AREA) in a tests build ($(BUILD)): its tests would be one folder deeper, without end)
endif
-include $(TBUILD)/$(AREA).mk
-include $(TBUILD)/$(AREA).env
endif

.NOTINTERMEDIATE: $(TI)/%.i $(TI)/%.c2ff $(TFF)/%-prog.ff $(TFF)/%.ref $(TFF)/%-prog

# (cpp's, as glibc's units': the tests' option sets are in predef, TKEYS;
# cpp-tests-crosscheck compares them with gcc -E's)
$(TI)/%.i: | $(MKIT) $(CPP) $(PREDEF) $(TOBJ)/$(AREA).log
	$(RUN) -t 120 $(MKI) $(TLOGS) --cpp $(CPPE) $(TOBJ) $(GLIBC_SRC) $*.o > /dev/null

# (a test's .i for clang: on riscv64 the suffixes of gcc's _FloatN literals,
# f32 f64 f32x f64x f128, which clang lacks, as the C types they are there,
# each the same length, so that the offsets stay: strtod's and strfrom's
# tests; glibc's own units have none that it translates)
TCLANGFIX_riscv64 := sed $(call LITSUF,32x,    ) $(call LITSUF,64x,L   ) \
	$(call LITSUF,32,f  ) $(call LITSUF,64,   ) $(call LITSUF,128,L   )
# (x86_64: its CLANGFIX, and the same _FloatN suffixes but f64x, its long
# double the x87's as gcc's _Float64x is there)
TCLANGFIX_x86_64 = $(CLANGFIX) $(call LITSUF,32x,    ) $(call LITSUF,64x,L   ) \
	$(call LITSUF,32,f  ) $(call LITSUF,64,   )
# (aarch64: as riscv64's, long double binary128 on both)
TCLANGFIX_aarch64 := $(TCLANGFIX_riscv64)
# (arm: the same, its _Float32x and _Float64 double)
TCLANGFIX_arm := $(TCLANGFIX_riscv64)
TCLANGFIX = $(or $(TCLANGFIX_$(GTARGET)),$(CLANGFIX))
# (and on x86_64 a test of gcc's intrinsics headers, <x86intrin.h>: the
# tst-*-rtm tests' _xbegin and _xend, through clangvec.pl as glibc's
# units of them, clang with -msse4.2 -mrtm)
TVEC_x86_64 = grep -q 'intrin\.h"' $< && vec=1;
$(TI)/%.c2ff: $(TI)/%.i clang-prelude.h ../compiler/gen/c2ff.pl unit.sh clangvec.pl
	@vec=; $(TVEC_$(GTARGET)) src=$<; \
	if test -n "$(if $(TCLANGFIX),1)$$vec"; then $(or $(TCLANGFIX),cat) $< | if test -n "$$vec"; then perl clangvec.pl; else cat; fi > $(TI)/$*.clang.i; src=$(TI)/$*.clang.i; fi; \
	sh unit.sh $(GTARGET) $< $(TI)/$*.json $$src $(CLANG_AST) $${vec:+-msse4.2 -mrtm}
	@touch $@

# libsupport's .i, once for all tests (one that fails is the translation
# step's reason of each test that needs it); tests-passes: c2ff.pl's pass of
# each object of the area's tests and libsupport's, which clayer-tests reads
# (c2ff.pl beside csema -l, the cross-check)
$(TI)/support.ready: $(TBUILD)/$(AREA).mk
	-@$(MAKE) --no-print-directory -k $(SUPPORT:%=$(TI)/%.i)
	@touch $@
tests-passes: $(sort $(foreach t,$(TESTS),$(patsubst %,$(TI)/%.c2ff,$(filter-out $(TNOTFF_$(GTARGET)),$(TOBJS_$(t)))))) $(SUPPORT:%=$(TI)/%.c2ff)
.PHONY: tests-passes

# gcc's: glibc's objects of the test, glibc's startup, libsupport, and the
# libraries of glibc it is linked with as static ones (BUILD's: the glibc
# in ff is made of them). A name of libc's that the test defines too
# (tst-strerror-fail's malloc) is the test's, as in glibc's own run of it,
# where it interposes (the linker takes the first definition).
$(TFF)/%.ref: $(OBJ)/libc.a $(TBUILD)/$(AREA).mk
	mkdir -p $(TFF)
	$(RUN) -t 120 $(GLIBC_CC) -static -nostdlib -Wl,--allow-multiple-definition -o $@ $(OBJ)/csu/crt1.o $(OBJ)/csu/crti.o $(CRTBEGIN) \
	    $(TFILES_$*:%=$(TOBJ)/%) $(TOBJ)/support/libsupport_nonshared.a \
	    -Wl,--start-group $(TLIBS_$*:%=$(OBJ)/%.a) $(OBJ)/libc.a -lgcc -lgcc_eh -Wl,--end-group $(CRTEND) $(OBJ)/csu/crtn.o

# ttpc's: c2ff of the test's objects and libsupport's, from main, the
# program including glibc in ff (TFF/glibc, a link to FF/glibc), whose
# index says which of the program's weak names glibc defines
# (a test's object of gcc's link that ttpc's program has no use for, and
# no .i: arm's csu/libc-do-syscall, the Thumb syscall helper of the .S
# Makefiles add to some links (nss's tst-rfc3484*), which glibc in ff,
# not Thumb, never calls)
TNOTFF_arm = csu/libc-do-syscall
.SECONDEXPANSION:
$(TFF)/%-prog.ff: $$(foreach o,$$(filter-out $(TNOTFF_$(GTARGET)),$$(TOBJS_$$*)),$(TI)/$$(o).i) $(SUPPORT:%=$(TI)/%.i) $(FF)/glibc/index.ff $(CSEMA) $(CSVIEW) | $$(FFTEXTT)
	mkdir -p $(TFF)
	ln -sfn $(abspath $(FF))/glibc $(TFF)/glibc
	$(RUN) -v 9000000 -t 300 $(CPRUN) $(CSEMA) -l $(CSFLAGS) -P glibc -I $(FF)/glibc/index.ff -J $(FF)/glibc.statics $(if $(GLIBC_START),,-T) \
	    $(foreach o,$(filter-out $(TNOTFF_$(GTARGET)),$(TOBJS_$*)),-O $(TI)/$(o).i) $(SUPPORT:%=$(TI)/%.i) -- main > $(TFF)/$*-prog.ff.txt
	$(FFTEXT) ff $(TFF)/$*-prog.ff.txt > $@

TTPCFLAGS_tests := $(if $(LIBGCC_glibc),-g)
$(TFF)/%-prog: $(TFF)/%-prog.ff $(FF)/glibc/index.ff $(TTPC) $(SHARED)
	$(RUN) -t 900 $(TTPC_RUN) $(TTPCFLAGS_tests) $(SHARED) $< $@ > $@.lst

# a test's result: its steps, each to its log, the first that fails the
# result's reason; then the runs (tests.pl run), stdin the test's .input
# where glibc's source has one; under qemu on each of CPUS, or natively
# where the machine is GTARGET (an x86_64 machine's x86_64: one run each)
TRUN = $(if $(filter $(shell uname -m),$(GTARGET)),native native,qemu-$(GTARGET) $(CPUS))

# Both builds of a test run in the environment glibc's make check gives
# it, run-program-env: LOCPATH the locales the area's tests use, made as
# make check makes them (its LOCALES, by glibc's gen-locale.sh from glibc's
# localedata with the reference build's localedef), GCONV_PATH a folder
# of the reference build's gconv modules (TGCONV, below), LC_ALL=C.
# Without them a test of a locale failed alike in both builds and was
# "equal". (The tests' own -ENV of the
# three areas are libc_malloc_debug.so's MALLOC_TRACE, LD_PRELOAD, which a
# static program does not read: not set.) Each area its own locales, as
# make check subdirs=AREA has them, TBUILD/loc/AREA/localedata; localedef
# runs through a copy of the reference's ld.so without the RUNPATH nix's
# gcc gave it (ld.so asserts it has none), under qemu where GTARGET is not
# the machine's. The locales are the same on all four targets, byte for
# byte (each little-endian; localedef writes 32-bit words whatever the
# word size): each target makes its own all the same.
TLOCDIR = $(abspath $(TBUILD))/loc/$(AREA)
# (read as the Makefile is: through tests.pl, its twin, where tests in ff is not made yet)
TLOCALES = $(if $(AREA),$(shell if test -x $(TESTST); then $(TESTS_FF) locales $(GLIBC_SRC)/$(AREA)/Makefile; else $(TESTS_PL) locales $(GLIBC_SRC)/$(AREA)/Makefile; fi)) $(TXLOCALES_$(AREA))
# (and those a test needs that its area's LOCALES leaves to another area's:
# glibc's whole make check has every area's locales in one folder; intl's
# tst-gettext-c-utf8 sets LC_ALL=C.UTF-8, which localedata's list makes)
TXLOCALES_intl = C.UTF-8
TLOCLD = $(abspath $(TBUILD))/loc/ld.so
TNOTHING :=
TLIBPATH = $(subst $(TNOTHING) $(TNOTHING),:,$(foreach d,. math elf dlfcn nss nis rt resolv support nptl,$(abspath $(OBJ))/$(d)))
TENV = GCONV_PATH=$(TGCONV) LOCPATH=$(TLOCDIR)/localedata LC_ALL=C
TLOCQEMU = $(if $(filter $(shell uname -m),$(GTARGET)),,qemu-$(GTARGET))
# The tests (and localedef) have GCONV_PATH a folder of gconv modules as
# make check has one (the reference's iconvdata has no gconv-modules: make
# check copies it there), TBUILD/loc/gconv: glibc's gconv-modules and
# gconv-modules.d beside links to the reference's modules. A static program
# reads the aliases there (setlocale's codeset names: fr_FR.ISO8859-1) and
# loads a module by dlopen; the libc.so.6 the module needs comes from its
# RUNPATH, the toolchain's glibc of the target (nix's, the same release).
TGCONV = $(abspath $(TBUILD))/loc/gconv
$(TGCONV)/gconv-modules: $(GLIBC_SRC)/iconvdata/gconv-modules $(OBJ)/libc.a
	rm -rf $(TGCONV)
	mkdir -p $(TGCONV)/gconv-modules.d
	cp $(GLIBC_SRC)/iconvdata/gconv-modules-extra.conf $(TGCONV)/gconv-modules.d/
	for f in $(abspath $(OBJ))/iconvdata/*.so; do ln -s $$f $(TGCONV)/; done
	cp $< $@
# Some areas' tests read data that make check makes before it runs them,
# with glibc's own programs, and name in their -ENV: timezone's TZDIR (zic's
# zones of glibc's timezone files, and its testdata), catgets' NLSPATH and
# LANG (gencat's de/libc.cat of po/de.po, in de_DE.ISO-8859-1). They are
# made the same way here, by the reference's programs (run as localedef
# above), into TBUILD/loc/AREA, and the tests run with that environment
# too: TAENV_AREA for each test of the area, TAENV_AREA_TEST for one; the
# data TADATA_AREA; the arguments TARGS_AREA_TEST. (Their MALLOC_TRACE,
# LD_PRELOAD: as above, not set.)
TBPROG = $(SHELL) $(abspath ../compiler/gen/slot.sh) -n -v 8000000 -t 600 $(TLOCQEMU) $(TLOCLD) --library-path $(TLIBPATH) $(abspath $(OBJ))
TZDATA = $(abspath $(TBUILD))/loc/timezone/testdata
TAENV_timezone = TZDIR=$(TZDATA)
TADATA_timezone = $(TZDATA)/stamp
$(TZDATA)/stamp: $(TLOCLD) $(OBJ)/timezone/zic
	rm -rf $(TZDATA)
	mkdir -p $(TZDATA)
	cd $(GLIBC_SRC)/timezone && for f in northamerica etcetera simplebackw europe australasia southamerica asia; do \
	    $(TBPROG)/timezone/zic -d $(TZDATA) -y ./yearistype $$f || exit 1; done
	ln -s America/New_York $(TZDATA)/posixrules
	cp $(GLIBC_SRC)/timezone/testdata/XT[1-46] $(TZDATA)/
	$(SHELL) $(GLIBC_SRC)/timezone/testdata/gen-XT5.sh > $(TZDATA)/XT5
	touch $@
TCATDIR = $(abspath $(TBUILD))/loc/catgets
TAENV_catgets_tst-catgets = NLSPATH=$(TCATDIR)/%l/%N.cat LANG=de
TADATA_catgets = $(TCATDIR)/de/libc.cat
$(TCATDIR)/de/libc.cat: $(TLOCLD) $(OBJ)/catgets/gencat $(TLOCDIR)/localedata/de_DE.ISO-8859-1/LC_CTYPE | $(TGCONV)/gconv-modules
	mkdir -p $(@D)
	LC_ALL=C awk -f $(GLIBC_SRC)/catgets/xopen-msg.awk $(GLIBC_SRC)/po/de.po > $(TCATDIR)/de.msg
	env $(TENV) LC_ALL=de_DE.ISO-8859-1 $(TBPROG)/catgets/gencat $@.tmp $(TCATDIR)/de.msg
	mv $@.tmp $@
# (dlfcn's and elf's: a test that dlopens its own modules, the tests
# build's, finds them by LD_LIBRARY_PATH, as glibc's static-dlopen
# environment gives tststatic and the others; their libc.so.6 by their
# RUNPATH, as the gconv modules', not this path, which has no libc)
TAENV_dlfcn = LD_LIBRARY_PATH=$(abspath $(TOBJ))/dlfcn:$(abspath $(TOBJ))/elf
TAENV_elf = $(TAENV_dlfcn)
# (nss's, resolv's and iconvdata's: the same for the modules a test loads,
# libnss_files.so.2 and libnss_dns.so.2, resolv's tst-no-libidn2.so,
# libpthread.so.0, all the tests build's)
TAENV_nss = LD_LIBRARY_PATH=$(abspath $(TOBJ))/nss:$(abspath $(TOBJ))/resolv:$(abspath $(TOBJ))/nptl:$(abspath $(TOBJ))/dlfcn:$(abspath $(TOBJ))/elf
TAENV_resolv = $(TAENV_nss)
TAENV_iconvdata = $(TAENV_nss)
# (catgets' test-gencat: make check's test-gencat.sh runs it with NLSPATH
# its sample.SJIS.cat, gencat's of sample.SJIS, in ja_JP.SJIS)
TAENV_catgets_test-gencat = NLSPATH=$(TCATDIR)/%N.%c.cat LC_ALL=ja_JP.SJIS
TADATA_catgets += $(TCATDIR)/sample.SJIS.cat
$(TCATDIR)/sample.SJIS.cat: $(TLOCLD) $(OBJ)/catgets/gencat | $(TGCONV)/gconv-modules
	mkdir -p $(@D)
	env $(TENV) $(TBPROG)/catgets/gencat -H $(TCATDIR)/test-gencat.h < $(GLIBC_SRC)/catgets/sample.SJIS > $@.tmp
	mv $@.tmp $@
# (iconv's tst-translit-mchar: tst-translit-mchar.sh makes the locale
# tst-translit of iconv's tst-translit-locale by localedef, which may warn
# (exit 1), and runs the test with LOCPATH its folder)
TICONVL = $(abspath $(TBUILD))/loc/iconv/translit
TAENV_iconv_tst-translit-mchar = LOCPATH=$(TICONVL)
TADATA_iconv = $(TICONVL)/tst-translit/LC_CTYPE
$(TICONVL)/tst-translit/LC_CTYPE: $(TLOCLD) $(OBJ)/locale/localedef | $(TGCONV)/gconv-modules
	mkdir -p $(TICONVL)
	cd $(GLIBC_SRC)/iconv && { env $(TENV) I18NPATH=../localedata $(TBPROG)/locale/localedef --quiet -i tst-translit-locale -f UTF-8 $(TICONVL)/tst-translit; test $$? -le 1; }
	test -e $@
# (localedata's tst-digits: the locale test7 of tests/test7.cm and
# test7.def, as tst-locale.sh makes it, I18NPATH its folder; localedef may
# warn, exit 1)
TADATA_localedata = $(TLOCDIR)/localedata/test7/LC_CTYPE
$(TLOCDIR)/localedata/test7/LC_CTYPE: $(TLOCLD) $(OBJ)/locale/localedef | $(TGCONV)/gconv-modules
	mkdir -p $(TLOCDIR)/localedata
	cd $(GLIBC_SRC)/localedata && { env $(TENV) I18NPATH=. $(TBPROG)/locale/localedef --quiet -c -f tests/test7.cm -i tests/test7.def $(TLOCDIR)/localedata/test7; test $$? -le 1; }
	test -e $@
# (intl's: what its scripts make before they run its tests, tst-gettext.sh
# and the others: the message catalogs (msgfmt) and the locales' copies, in
# the folder its tests name at build time too, OBJPFX "domaindir", the
# tests build's own; and the scripts' environment and arguments,
# TARGS_AREA_TEST)
TINTL = $(abspath $(TOBJ))/intl
TINTLD = $(TINTL)/domaindir
TADATA_intl = $(TINTLD)/stamp
TAENV_intl_tst-gettext = LOCPATH=$(TINTL)/localedir:$(TLOCDIR)/localedata
TARGS_intl_tst-gettext = $(TINTLD)
TARGS_intl_tst-translit = $(TINTLD)
TAENV_intl_tst-gettext2 = LOCPATH=$(TINTLD)
TARGS_intl_tst-gettext2 = $(TINTLD)
TARGS_intl_tst-plural-eval = $(TINTLD)
TLC = ADDRESS COLLATE CTYPE IDENTIFICATION MEASUREMENT MONETARY NAME NUMERIC PAPER TELEPHONE TIME
$(TINTLD)/stamp: $(TLOCDIR)/localedata/de_DE.UTF-8/LC_CTYPE $(TLOCDIR)/localedata/de_DE.ISO-8859-1/LC_CTYPE
	rm -rf $(TINTLD) $(TINTL)/localedir
	mkdir -p $(TINTLD)/de_DE/LC_MESSAGES $(TINTLD)/fr_FR/LC_MESSAGES $(TINTLD)/ja_JP/LC_MESSAGES \
	    $(TINTLD)/existing-locale/LC_MESSAGES $(TINTLD)/existing-locale/LC_TIME $(TINTLD)/ll/LC_MESSAGES \
	    $(TINTLD)/lang1/LC_MESSAGES $(TINTLD)/lang2/LC_MESSAGES $(TINTL)/localedir/existing-locale/LC_MESSAGES
	for f in $(TLC); do cp $(TLOCDIR)/localedata/de_DE.UTF-8/LC_$$f $(TINTL)/localedir/existing-locale/ && \
	    cp $(TLOCDIR)/localedata/de_DE.ISO-8859-1/LC_$$f $(TINTLD)/lang1/ && \
	    cp $(TLOCDIR)/localedata/de_DE.ISO-8859-1/LC_$$f $(TINTLD)/lang2/ || exit 1; done
	cp $(TLOCDIR)/localedata/de_DE.UTF-8/LC_MESSAGES/SYS_LC_MESSAGES $(TINTL)/localedir/existing-locale/LC_MESSAGES/
	cp $(TLOCDIR)/localedata/de_DE.ISO-8859-1/LC_MESSAGES/SYS_LC_MESSAGES $(TINTLD)/lang1/LC_MESSAGES/
	cp $(TLOCDIR)/localedata/de_DE.ISO-8859-1/LC_MESSAGES/SYS_LC_MESSAGES $(TINTLD)/lang2/LC_MESSAGES/
	LC_ALL=C awk '!/^"POT-Creation-Date: [0-9-]+ [0-9:+-]+\\n"$$/' $(GLIBC_SRC)/po/de.po > $(TINTLD)/tst-gettext-de.po
	LC_ALL=C awk -v DEPTH=5000 -f $(GLIBC_SRC)/intl/plural-depth.awk > $(TINTLD)/plural-depth.po
	sed -n '/^cat > .*plural-divzero.po <<EOF$$/,/^EOF$$/p' $(GLIBC_SRC)/intl/tst-plural-eval.sh | sed '1d;$$d' > $(TINTLD)/plural-divzero.po
	cd $(GLIBC_SRC)/intl && msgfmt -o $(TINTLD)/de_DE/LC_MESSAGES/codeset.mo tstcodeset.po && \
	    msgfmt -o $(TINTLD)/de_DE/LC_MESSAGES/multithread.mo tst-gettext4-de.po && \
	    msgfmt -o $(TINTLD)/fr_FR/LC_MESSAGES/multithread.mo tst-gettext4-fr.po && \
	    msgfmt -o $(TINTLD)/ja_JP/LC_MESSAGES/tstgettext6.mo ../po/ja.po && \
	    msgfmt -o $(TINTLD)/existing-locale/LC_MESSAGES/translit.mo translit.po && \
	    msgfmt -o $(TINTLD)/existing-locale/LC_MESSAGES/existing-domain.mo -f $(TINTLD)/tst-gettext-de.po && \
	    msgfmt -o $(TINTLD)/existing-locale/LC_TIME/existing-time-domain.mo -f $(TINTLD)/tst-gettext-de.po && \
	    msgfmt -o $(TINTLD)/lang1/LC_MESSAGES/tstlang.mo tstlang1.po && \
	    msgfmt -o $(TINTLD)/lang2/LC_MESSAGES/tstlang.mo tstlang2.po && \
	    msgfmt -o $(TINTLD)/ll/LC_MESSAGES/plural-depth.mo $(TINTLD)/plural-depth.po && \
	    msgfmt -o $(TINTLD)/ll/LC_MESSAGES/plural-divzero.mo $(TINTLD)/plural-divzero.po
	touch $@
$(TLOCLD): $(OBJ)/elf/ld.so
	mkdir -p $(@D)
	cp $< $@.tmp
	patchelf --remove-rpath $@.tmp
	mv $@.tmp $@
$(TLOCDIR)/localedata/%/LC_CTYPE: $(TLOCLD) $(OBJ)/locale/localedef | $(TGCONV)/gconv-modules
	mkdir -p $(TLOCDIR)/localedata
	cd $(GLIBC_SRC)/localedata && $(SHELL) gen-locale.sh $(TLOCDIR)/ env '$(TENV)' \
	    '$(SHELL) $(abspath ../compiler/gen/slot.sh) -n -v 8000000 -t 600 $(TLOCQEMU) $(TLOCLD) --library-path $(TLIBPATH) $(abspath $(OBJ))/locale/localedef' $@
tests-locales: $(TLOCALES:%=$(TLOCDIR)/localedata/%/LC_CTYPE)
.PHONY: tests-locales
TSTEP = $(MAKE) --no-print-directory $(TFF)/$*$(1) > $(TFF)/$*.$(2).log 2>&1 || \
	{ echo "not yet: $(3): $$($(TESTS_FF) why $(TFF)/$*.$(2).log)" > $@; exit 0; }
# The runs' slot command: RUN's; or a pool of their own beside the machine's
# slots, where the master allows it (lane tests2, 2026-11-18: two at a time,
# TRUNSLOT='env TTP_SLOTS=<dir> TTP_NSLOTS=2 sh ../compiler/gen/slot.sh -v 4000000'),
# csema, ttpc and gcc's link still in the machine's slots
TRUNSLOT ?= $(RUN)
# Each run's files capped at 256 MiB (ulimit -f, in sh 512-byte blocks),
# for the slot command and all it starts (a soft cap: io's test-lfs raises
# its own past 2 GiB); and the test's environment given by env to the test
# (or its qemu) only, never to the sh, slot.sh and timeout before it: on
# 2026-12-19 elf's LD_AUDIT=tst-auditmod1.so of tst-audit1 and tst-audit2
# went into the runs' own shells too, whose every call the module then
# printed, and one such sh, past its test and outside timeout's reach,
# wrote 103 and 65 GB into the .ref.native.out files until the disk was full
TCAP = sh -c 'ulimit -S -f 524288 && exec "$$@"' tcap
# (gmon's tests of gprof's profiling, an object of gcc's -pg, mcount's
# calls, or a link of -profile, gcrt1's monstartup: ttpc's build has no
# such instrumentation, so the area's log's tests made so are "not yet",
# after their steps, not run)
TPROF = $(if $(AREA),$(if $(wildcard $(TOBJ)/$(AREA).log),$(shell perl -ne 'print "$$1\n" if (/ -c / && / -pg\b/ || !/ -c / && / -profile\b/) && m{ -o \S*/\Q$(AREA)\E/([^/\s.]+)(?:\.o)?\s}' $(TOBJ)/$(AREA).log | sort -u)))
# (and what its steps' outputs depend on, ttpc's and csema's: each step is
# a make of its own, so that one that fails is the result's reason)
$(TFF)/%.result: $(TBUILD)/$(AREA).mk $(TI)/support.ready $(FF)/glibc/index.ff $(TTPC) $(SHARED) $(CSEMA) $(CSVIEW) tests.pl $(TLOCALES:%=$(TLOCDIR)/localedata/%/LC_CTYPE) | $(TESTST) $(TGCONV)/gconv-modules $(TADATA_$(AREA))
	@mkdir -p $(TFF)
	@if test -n "$(filter $*,$(TBROKEN))"; then echo "not yet: glibc's build did not make it (TOBJ/$(AREA).log)" > $@; exit 0; fi; \
	$(call TSTEP,.ref,ref,gcc's link); \
	$(call TSTEP,-prog.ff,c2ff,c2ff); \
	$(call TSTEP,-prog,ttpc,ttpc); \
	if test -n "$(filter $*,$(TPROF))"; then echo "not yet: no profiling instrumentation in ttpc (gcc's build has -pg or -profile)" > $@; exit 0; fi; \
	in=$(GLIBC_SRC)/$(AREA)/$*.input; test -e $$in || in=/dev/null; \
	$(TESTS_FF) run $(TFF) $* $$in $(TCAP) $(TRUNSLOT) -t 600 env $(TENV) $(TENVG_$*) $(TAENV_$(AREA)) $(TAENV_$(AREA)_$*) -- $(TRUN) $(if $(TARGS_$(AREA)_$*),-- $(TARGS_$(AREA)_$*)) > $@

# (the .mk first: where glibc's tests build failed, it stops here, before
# a make of each test would try that build again)
tests-ref: $(if $(AREA),$(TBUILD)/$(AREA).mk) | $(TESTST)
	@test -n "$(AREA)" || { echo "tests-ref: which area? make tests-ref AREA=string"; exit 1; }
	@test -s $(TBUILD)/$(AREA).mk || { echo "tests-ref: no $(TBUILD)/$(AREA).mk"; exit 1; }
	@$(MAKE) --no-print-directory tests-locales
	@$(MAKE) --no-print-directory $(TESTS:%=$(TFF)/%.result)
	@$(TESTS_FF) table $(AREA) $(GTARGET) $(TFF) $(TESTS) > $(TBUILD)/$(AREA).table
	@cat $(TBUILD)/$(AREA).table
.PHONY: tests-ref

# tests-selfcheck: tests run on two programs of its own (sh scripts, run
# natively), through tests.pl and tests in ff alike: a test's environment
# (NAME=VALUE) and arguments (after a second --) reach both builds; equal
# where both print the same, differ where one takes no arguments.
TSC := $(BUILD)/tests-selfcheck
TSCWANT = equal: exit 3 (FAIL)|differ: ttpc's on native: other output|args: one two words|probe: p1
tests-selfcheck: | $(TESTST)
	@set -e; mkdir -p $(TSC); d=$(TSC); \
	printf '#!/bin/sh\necho "args: $$*"\necho "probe: $$TPROBE"\nexit 3\n' > $$d/a.ref; \
	printf '#!/bin/sh\necho "args:"\necho "probe: $$TPROBE"\nexit 3\n' > $$d/b-prog; \
	cp $$d/a.ref $$d/a-prog; cp $$d/a.ref $$d/b.ref; chmod +x $$d/a.ref $$d/a-prog $$d/b.ref $$d/b-prog; \
	for x in pl ff; do \
	    if test $$x = pl; then T="$(TESTS_PL)"; else T="$(TESTS_FF)"; fi; \
	    { $$T run $$d a /dev/null TPROBE=p1 env -- native native -- one 'two words'; \
	      $$T run $$d b /dev/null TPROBE=p1 env -- native native -- one 'two words'; \
	      cat $$d/a.prog.native.out; } | tr '\n' '|' | sed 's/|$$//' > $$d/$$x.txt; \
	    test "$$(cat $$d/$$x.txt)" = "$(TSCWANT)" || { echo "tests-selfcheck: tests.$$x run gave $$(cat $$d/$$x.txt)"; exit 1; }; \
	done; \
	echo "tests-selfcheck: tests.pl and tests in ff run a test with its environment and arguments"
.PHONY: tests-selfcheck

# tests-crosscheck: tests in ff (TESTS_FF) against tests.pl, its twin, on
# this BUILD's tests build (TBUILD, as cpp-tests-crosscheck: make tests-ref
# AREA=x for each of TAREAS, or its obj a link to another BUILD's tests
# obj, read only): for each area mk (of TESTS_PATTERN and of *), locales,
# table and why on each step's log; and run on a copy of the area's first
# test of an equal result (each CPU's run of gcc's build and of ttpc's
# again); output, messages and exit status byte for byte.
TSX := $(BUILD)/tests-crosscheck
TSXCMP = s=0; $(1) > $$d/$(2).out 2> $$d/$(2).err || s=$$?; echo "exit $$s" >> $$d/$(2).err; sed -i '/^slot\.sh: /d' $$d/$(2).err
TSXSAME = $(call TSXCMP,$(TESTS_PL) $(1),p); $(call TSXCMP,$(TESTS_FF) $(1),f); \
	cmp -s $$d/p.out $$d/f.out && cmp -s $$d/p.err $$d/f.err || { echo "tests-crosscheck: tests $(1) is not tests.pl's ($$d)"; exit 1; }; n=$$((n + 1))
tests-crosscheck: tests-selfcheck | $(TESTST) $(TGCONV)/gconv-modules
	@test -n "$(TXAREAS)" || { echo "tests-crosscheck: no tests build in $(TBUILD) (none of $(TAREAS)): make tests-ref AREA=x first"; exit 1; }
	@set -e; rm -rf $(TSX); mkdir -p $(TSX); d=$(TSX); n=0; r=0; \
	for a in $(TXAREAS); do \
	    for p in '$(TESTS_PATTERN)' '*'; do $(call TSXSAME,mk $(TOBJ) $$a "$$p"); done; \
	    $(call TSXSAME,locales $(GLIBC_SRC)/$$a/Makefile); \
	    if test -e $(TBUILD)/$$a.mk; then ts=$$(sed -n 's/^TESTS := //p' $(TBUILD)/$$a.mk); $(call TSXSAME,table $$a $(GTARGET) $(TBUILD)/ff/$$a $$ts); fi; \
	    for l in $$(ls $(TBUILD)/ff/$$a/*.log 2> /dev/null); do $(call TSXSAME,why $$l); done; \
	    t=$$(grep -l '^equal' $(TBUILD)/ff/$$a/*.result 2> /dev/null | head -1); \
	    if test -n "$$t"; then t=$$(basename $$t .result); mkdir -p $$d/run/$$a; cp $(TBUILD)/ff/$$a/$$t.ref $(TBUILD)/ff/$$a/$$t-prog $$d/run/$$a/; \
	        in=$(GLIBC_SRC)/$$a/$$t.input; test -e $$in || in=/dev/null; \
	        $(call TSXSAME,run $$d/run/$$a $$t $$in GCONV_PATH=$(TGCONV) LOCPATH=$(abspath $(TBUILD))/loc/$$a/localedata LC_ALL=C $(TRUNSLOT) -t 600 -- $(TRUN)); r=$$((r + 1)); fi; \
	done; \
	echo "tests-crosscheck: tests as tests.pl on the tests build of $(TXAREAS) ($(GTARGET)): $$n commands by both, $$r of them a test's run"
.PHONY: tests-crosscheck

# ---- programs against all of glibc in ff ------------------------------------
# A program of one or more units (ALLPROG_<name>: progs/<unit>.c), built as
# glibc's tests' programs are, csema -l of its units against FF/glibc and
# ttpc, and by gcc against libc.a; both must print what progs/<name>.expect
# (or progs/<name>.<target>.expect: arm's ovf) says (its first line: exit N). Needs all of glibc in ff (make
# FF/glibc/index.ff), so targets of their own, not ports-check steps:
#   locale  setlocale (LC_ALL, "C.UTF-8"), MB_CUR_MAX and the multibyte
#           conversions in it; run with LOCPATH a folder of C.utf8, made from
#           glibc's own locale source by nixpkgs' localedef of glibc 2.44
#           (LOCALEDEF, nix develop's)
#   enums   two units with a function's own enum constant of one name and
#           two values (vfprintf-internal.c's buf_length, 256 and 64)
#   tagenum a struct's tag that is an enum constant's name too (gnulib's
#           exclude.c's exclude_pattern, grep)
#   nss     getpwnam, getpwuid, getgrgid of root (this machine's /etc/passwd
#           and /etc/group): nss's tables of names and per_database_defaults
#   typename  a variable named type under sizeof (coreutils' stat.c)
#   ovf     the overflow builtins of gnulib's ckd_add, ckd_sub, ckd_mul in
#           findutils, grep, coreutils, at the edges of their types
#   extown  a program's external global and function, named as a static of
#           glibc's (state, pop), defined in one unit and used in another
#   typefn  a program's function named as a type of glibc's (yyalloc)
#   fnptr   a global pointer to a function, only called through, in another unit
#   charenum  a local char set from an enum constant (gnulib's modechange.c)
#   chararr a local byte array whose items are variables (grep's eolbytes)
#   ifuncjmp  glibc's asm branches to an ifunc (aarch64 rawmemchr's bl __strlen,
#           x86_64 __memcpy_chk's jmp memcpy): through a stub (s2ff --plt)
#   gencond _Generic of a conditional (gnulib's string.h strchr, time_rz.c)
#   gsizeof a global whose first item is a sizeof (gnulib's quotearg.c slotvec0)
#   structlit  a struct set from a compound literal (gnulib's parse-datetime.y)
#   condchain  a table of items each a chain of 64 conditionals (gnulib's base64.c)
#   statkind  two units' statics of one name, a function and a global (coreutils)
#   enumown two units' named enums of one tag, other constants (coreutils' ls.c, copy.h)
#   structitem  a local struct's field set from a struct variable (coreutils' timeout.c)
#   structcall  a local array of structs set from calls that return them (coreutils' cp, touch)
#   localtag  a struct's tag that another unit has as a local's name (coreutils' hash_entry)
#   ptrsum  a global's item, an address plus or minus numbers (coreutils cat.c's line_buf + 20 - 8)
#   statics two units each with a writable static of one name and text (a
#           counter each, glibc's locks) and a const one, which may be shared
#   anonrec one macro that makes anonymous records of other fields on one
#           line (tst-strtod4.c's TEST_STRTOD): each its own type
#
#   x87math x86_64's libm where glibc's C has x87 asm and gcc's x87 builtins
#           (exp, pow ... at their special cases, the x87's exception masks,
#           floorl, the narrowing functions, sqrtl, powl) and those forms in
#           its own C; gcc's with libm.a too (ALLPROGLIBS); x86_64 only
#
#   sincosf sinf, cosf and sincosf, whose x86_64 C has v2df_t's arithmetic
#           and subscripts (sincosf_poly.h, ttpc's vecops.pl); gcc's with
#           libm.a too
#
#   cxops   C's complex + - * / == !=, unary -, the compound assignments
#           and the conversions on each complex type (csema writes them of
#           the parts and calls libgcc's __mulXc3 and __divXc3, as gcc does)
#
#   fltinc  ++ and -- of float, double and long double, prefix and postfix,
#           their values, a field and an element, and coreutils seq's loop
#           (for (long double i = 1; ; i++), which ttpc kept at 1: it added
#           1 to the bits; gen/patches/fltinc.pl); every target
#
#   insnames C names that are instruction words of a target (glibc's brk
#           and setns, the program's add, ret, b, str ...): csema writes
#           them name', and s2ff the asm's definitions of them so too
#
#   ffwords C names that are words ttpc takes by their name alone
#           (license, a comment to ttpc: gzip's license (); frame, program,
#           origin, elf_header, ascii, align, reserve, bss, bits, rel, with,
#           packed, cleanup, alloca): functions of one unit, called from
#           another, globals of a third: csema writes them name'
#
#   duff    Duff's device, a switch whose cases stand inside its other
#           statements (liblzma's lzma_decode): a switch of gotos to labels
#
#   textcolon texts ending in a colon, a char array's (coreutils expand's
#           shortopts) and in expressions: csema writes them as bytes
#
#   varfixed a variadic declaration of a function of fixed parameters (glibc's
#           syscall, riscv64's of 7) called with fewer: through a pointer
#
#   innerenum two units' anonymous enums of a struct's field, of one name and
#           the same constants, of other values (liblzma's stream coders):
#           each unit's own, its constants named with it
#
#   extmember an external of one name in two archive members of one text
#           (coreutils' expand-common.c twice: exit_status, a name glibc's tree
#           has too): the first member's, as the linker takes it
#
#   fnptrptr a call through a pointer to a function's pointer, (*pp) (...)
#           (gnulib's exclude.c call_addfn): the pointer loaded first
#
#   fnparen a function's address in parentheses in a global's item (make's
#           FT_ENTRY): the function's address
#
#   tentdef a static const struct declared before its definition (tar's
#           sparse.c optabs): the definition's value
#
#   ownenum a unit's own record (a tag another unit has as a typedef's name)
#           with an anonymous enum in a field (liblzma's stream_decoder_mt.c):
#           the enum its own too, its constants there
#
#   tdenum  two units' typedefs of an anonymous enum of one name, of other
#           constants (liblzma's worker_state): the second unit's its own
#
#   agginit a struct's, union's or complex local's value written as a lone :
#           or several items, (x), ?:, ({ ... }), (a, b): assigned after its
#           declaration (glibc's math_check_force_underflow_complex)
#
#   weakref a weak reference pulls nothing in (ld and an archive member):
#           _nl_current_LC_TIME_used 0, _nl_current_LC_CTYPE_used not, which
#           lc-ctype.c's unit brings with printf's _nl_current_LC_CTYPE (with)
#
#   asmlabel a function and a variable defined under an asm label (gnulib's
#           printf __asm__ ("rpl_printf"), optarg as rpl_optarg beside glibc's
#           optarg), the label on the header's declaration: the other unit
#           uses them by the label, which csema follows to them
#
#   ifuncglob an ifunc's address in global items (a pointer, a table as
#           glibc's string tests have): its IRELATIVE relocation, on arm
#           an Elf32_Rel with the resolver in the word
#
#   regnames globals named as some target's registers (gp, sp, tp, ra, fp,
#           lr, pc, zero, x5, r12): function pointers called by their names,
#           which csema reached only as values (fault 37), and plain ints
#
#   cancelsig a thread cancelled in read, unwound through the SIGCANCEL
#           handler's signal frame and a cleanup local's frame to its
#           cleanup handler (x86_64: the restorer's nop,
#           builtins-x86_64.ff.txt, tst-setvbuf2; arm: get_eit_entry
#           with glibc's exidx finder, WITH_unwind_arm, tst-freopen7)
#
#   asmmulti GNU asm statements of two and three register outputs ("+&r",
#           "=&r") and clobbers: csema's asm function of the operands'
#           addresses (x86_64, aarch64; the others in C)
#   arrfield a leaf after an array in a path, both readings: arr->f (the first
#           element's field) and arr[i].f, a local i named as a field of the
#           element (fault 41: csema's arr / 0 / f and its index in a :)
#   withalias a with that names an alias (pthread_create's
#           __pthread_mutex_trylock): its target placed, mtx_trylock's weak
#           call reaches it (fault 51)
#   svmlentry asm that reads a data label of another asm function whose
#           words begin in a layer (libmvec's tanhf, fault 50; x86_64's)
#   tlsalign a thread local of a struct whose field is aligned to 512, in
#           main and in a thread (fault 46: the TLS image aligned to its
#           largest thread local, PT_TLS's p_align and the thread pointer's
#           offset of each target's TLS variant)
#   asmnamed x86_64 asm as xz's range decoder writes it: named operands, "n"
#           constants, %b %w %k %q %c, a numeric label repeated, instructions
#           of s2ff's translation (tools/dev/s2ff/asmx.c; the others in C)
#
#   structval a struct by value between the program and glibc (div, ldiv,
#           lldiv, imaxdiv, inet_ntoa): the program's record from glibc's
#           headers is the tree's own type; one of its own under a name of
#           the tree stays prog (stdlib's testdiv)
#
#   fortify _FORTIFY_SOURCE's always_inline wrappers (bits/stdio2.h's sprintf
#           ...): the unit's own function each, __builtin___sprintf_chk as
#           glibc's __sprintf_chk, __builtin_object_size where csema sees the
#           object (libio's tst-sprintf-chk-ub)
#
#   asmtag  a C tag named as a function only glibc's asm defines (struct flock
#           beside syscall-template's flock, struct sysinfo): the tree's
#           flock struct (csema -X), so the call reaches the function (fault 40)
#
#   csround8 what csema got wrong in tests4's round 8: &(int){0x20} (an
#           int literal's address), a second designator into a union's
#           member that is not its first, __alignof__ of an aligned (2)
#           typedef of char, two overflow builtins of u32 and int
#
#   csround9 what csema got wrong on arm in round 8: a function one unit
#           declares under an asm label (twin as twin64, as support's
#           timespec_sub in the -time64 units) and another defines plainly;
#           a program's anonymous member named as a record of its tree
#           (__mbstate_t __value, as fts.h's FTS fts_cycle on arm)
#
#   csround10 what csema did not take in round 8: a VLA count reading an
#           array's element (tst-interpose), an asm line with a C comment,
#           .inst 0x... /* subp ... */ (support's MTE address_diff, aarch64)
#
#   csround11 C23's bit functions of unsigned __int128 (stdbit128.ff.txt)
#           where ttpc has the type; arm: none (csround11.arm.expect)
#
#   csround12 aarch64's inline asm through the shared translator's text reader
#           (asmx.c's asmx_a64_line): a local label, add, cmp, bne, b.ne,
#           cbz, and register variables as operands (SME's load_za)
#
#   objsize gcc's __builtin_object_size in debug's tst-fortify's forms: an
#           array plus a constant, a member array (type 0: the variable's rest,
#           1: the member's), & of an element or a record
#
#   inlbody _FORTIFY_SOURCE's wrappers of more than one return, which csema
#           now inlines as one value (?: of the rest down each branch):
#           inet_pton, wcscpy, fgets, fread_unlocked, an argument named like
#           the wrapper's local; each failing check caught as gcc's
#
#   anonlit a struct's compound literal, not constant, holding an
#           anonymous union (arm's PTHREAD_MUTEX_INITIALIZER in resolv's
#           tests): one item, its first member's, as ttpc takes the place;
#           assigned through a pointer, declared, passed by value
#
#   csround18 what csema did not take in tests4's round 18: a VLA counted
#           by a field, of a record and through a pointer (rt's tst-mqueue3)
#
#   csround15 what csema did otherwise than gcc in tests4's round 14:
#           __PRETTY_FUNCTION__ in C, gcc's the function's name (nptl's
#           tst-stack4); a tag that a typedef of an anonymous struct names too,
#           of other fields (nptl's tst-guard1's struct stack_t beside
#           signal.h's typedef struct { ... } stack_t)
#
#   prefetch __builtin_prefetch, a hint: nothing but its address's effects
#           (OpenSSL's hashtable.c)
#
#   bodyroom functions whose bodies of 246 to 254 statements fit a node, but
#           not beside the type, parameters and comment (OpenSSL's
#           curve25519.c fe51_tobytes): the body in one layer, 0:
#
#   progenum two units' named enums of one tag and other constants, none of
#           another value than the other's (OpenSSL's apps' enum
#           OPTION_choice): the second unit's its own, named with it
#
#   callmem  a field of what a call without arguments through a pointer
#           returns, b ()->id, ((**b) ())->id (OpenSSL's pmeth_func_cmp):
#           the call one node in a :, then the path
#
#   unioninit a union in a global's item set by two designators into one of
#           its members (xz's option_map .u.range.min, .u.range.max): both kept
#
#   vecinl  a vector local set from an always_inline wrapper's call (xz's
#           dict_repeat, x86_64's _mm_loadu_si128): assigned after its
#           declaration, not taken as its items
#
#   fieldenum two units' enums with a constant of one name, other values: an
#           anonymous one of a field and a tagged one declared in a field
#           (xz's SEQ_COPY of lzma_decoder.c and lzma2_decoder.c): each its own
#
#   ownrec  two functions' own struct vet of one tag, a list through next and
#           prev (libtasn1's coding.c): each record's fields its own vet
#
#   dotcall a call without arguments through a field reached from an address,
#           (&s->ssl)->method->get_timeout () (OpenSSL's ssl_sess.c)
#
#   atomxchg gcc's generic __atomic_exchange, by address (stdatomic.h's
#           atomic_exchange_explicit of an atomic_bool: curl's
#           curl_simple_lock_lock), of 1, 2, 4 and 8 bytes
#   enumtag a typedef of an anonymous enum and a struct tag of one name, both
#           orders (curl's h1_tunnel_state: one name in ff, the struct had
#           itself for a field and ttpc's layout of it never ended)
#   c23attr C23's attributes after a declarator's name, before its [] or ()
#           too (GnuTLS's crau.h, *stack [[__maybe_unused__]]), and at a
#           declaration's and a statement's start
#   ovfmix __builtin_add_overflow u32 int u32, __builtin_mul_overflow u32
#           int u64 and u64 u32 u64 (GnuTLS's): builtins.ff.txt's, all targets;
#           __builtin_add_overflow u64 int int and long int u64 (bash's
#           printf_builtin and mkseq; arm's u32 int int and i64 int u32)
#   idxswap C's i[p], the index before the array (bash's parse_dparen,
#           compoundcmd_top[compoundcmd_lineno]): read, written, its address,
#           a global's initializer; csema puts the pointer first
#   manyargs calls of more than 64 arguments (curl's lib557, curl_msnprintf of
#           131): snprintf of 130, a varargs function of 71 (csema had 64 at
#           most; ttpc 64 too, until its fault F-6)
#
#   athreads two threads alloca at once (fault 53: alloca on the machine
#           stack, allocasp.pl; the shared page's one region was not per
#           thread)
#   alongjmp alloca then longjmp out, 40 times 1 MiB: freed by the jump
#   allocadepth tst-pthread-getattr's alloca (mem - target) from a local's
#           address ends near target
#
#   atomshr an atomic load and exchange of an unsigned type as wide as the
#           word, shifted right: a logical shift (fault 52: csema casts it,
#           an asm function's value being a signed word)
#   atomneg an unsigned atomic's value compared with a negative int (fault 56:
#           csema casts every atomic's value to its type; glibc's start_thread
#           missed a futex_wake, setgroups with a second thread hung)
#   typelocal locals and a parameter named as their types (gnulib's
#           fdutimens: struct timeval timeval[2]; struct timeval *t): csema's
#           local timeval', so t: timeval * pointer stays a declaration
#   vecinit an array of vectors initialized by brace elision (gzip's __m128i
#           in256[4] = {0}): the items fill one vector's lanes after the other
#   iatext  an always_inline wrapper's argument with effects (a call without
#           arguments, *pp++), kept in a temporary of char * pointer
#           (coreutils' error (): fprintf (stderr, "%s: ", getprogname ())
#           printed "getprogname: "): its item in a :, not text
#
#   simdpcl SIMD step 1: x86_64's 128-bit intrinsics of the pclmul CRCs
#           (builtins-x86_64.ff.txt) each once and __builtin_cpu_supports
#           (libgcc's cpuinfo); another target prints only its line
#   typecall a parameter and locals named as a type (glibc's tsearch:
#           trecurse's parameter action, a type's name in another unit):
#           a call through them and a local declared then assigned are
#           action' too (ttpc: "unknown function: action")
#   typeuse every use of a local and a parameter named as their types:
#           value, address, path, argument, sizeof, assignment, a call
#
#   make GTARGET=x86_64 BUILD=... locale-check enums-check tagenum-check nss-check typename-check ovf-check extown-check typefn-check fnptr-check charenum-check gencond-check gsizeof-check structlit-check condchain-check statkind-check enumown-check statics-check anonrec-check structitem-check structcall-check localtag-check ptrsum-check x87math-check sincosf-check cxops-check fltinc-check insnames-check ffwords-check duff-check textcolon-check varfixed-check innerenum-check extmember-check fnptrptr-check fnparen-check tentdef-check agginit-check weakref-check chararr-check ifuncjmp-check asmlabel-check ifuncglob-check regnames-check structval-check fortify-check cancelsig-check asmmulti-check asmnamed-check arrfield-check asmtag-check csround8-check csround9-check csround10-check csround11-check tlsalign-check csround15-check ownenum-check tdenum-check prefetch-check bodyroom-check progenum-check callmem-check unioninit-check vecinl-check fieldenum-check withalias-check svmlentry-check athreads-check alongjmp-check allocadepth-check atomshr-check atomneg-check typelocal-check vecinit-check iatext-check simdpcl-check typecall-check typeuse-check csround18-check ownrec-check dotcall-check atomxchg-check enumtag-check c23attr-check ovfmix-check manyargs-check idxswap-check objsize-check inlbody-check anonlit-check
ALLPROGS := locale enums tagenum nss typename ovf extown typefn fnptr charenum chararr ifuncjmp gencond gsizeof structlit condchain statkind enumown statics anonrec structitem structcall localtag ptrsum x87math sincosf cxops fltinc insnames ffwords duff textcolon varfixed innerenum extmember fnptrptr fnparen tentdef agginit weakref asmlabel ifuncglob regnames structval fortify cancelsig asmmulti asmnamed arrfield asmtag csround8 csround9 csround10 csround11 csround12 tlsalign csround15 ownenum tdenum prefetch bodyroom progenum callmem unioninit vecinl fieldenum withalias svmlentry athreads alongjmp allocadepth atomshr atomneg typelocal vecinit iatext simdpcl typecall typeuse csround18 ownrec dotcall atomxchg enumtag c23attr ovfmix manyargs idxswap objsize inlbody anonlit
ALLPROG_prefetch := prefetch
ALLPROG_callmem := callmem
ALLPROG_unioninit := unioninit
ALLPROG_vecinl := vecinl
ALLPROG_fieldenum := fieldenum-a fieldenum-b
ALLPROG_ownrec := ownrec
ALLPROG_dotcall := dotcall
ALLPROG_atomxchg := atomxchg
ALLPROG_manyargs := manyargs
ALLPROG_enumtag := enumtag
ALLPROG_idxswap := idxswap
ALLPROG_c23attr := c23attr
ALLPROG_ovfmix := ovfmix
ALLPROG_progenum := progenum-a progenum-b
ALLPROG_bodyroom := bodyroom
ALLPROG_regnames := regnames
ALLPROG_cancelsig := cancelsig
ALLPROG_asmmulti := asmmulti
ALLPROG_asmnamed := asmnamed
ALLPROG_arrfield := arrfield
ALLPROG_tlsalign := tlsalign
ALLPROG_withalias := withalias
ALLPROG_svmlentry := svmlentry
ALLPROG_athreads := athreads
ALLPROG_alongjmp := alongjmp
ALLPROG_allocadepth := allocadepth
ALLPROG_atomshr := atomshr
ALLPROG_atomneg := atomneg
ALLPROG_typelocal := typelocal
ALLPROG_vecinit := vecinit
ALLPROG_iatext := iatext
ALLPROG_simdpcl := simdpcl
ALLPROG_typecall := typecall
ALLPROG_typeuse := typeuse
# (gcc's runs the cleanup local in the forced unwind with -fexceptions, as glibc's libio is built)
ALLPROGCFLAGS_cancelsig := -fexceptions
ALLPROG_ifuncglob := ifuncglob
ALLPROG_asmlabel := asmlabel-a asmlabel-b
ALLPROG_agginit := agginit
ALLPROGLIBS_agginit = $(OBJ)/math/libm.a
ALLPROG_cxops := cxops
ALLPROG_insnames := insnames
ALLPROG_ffwords := ffwords-a ffwords-b ffwords-c
ALLPROG_duff := duff
ALLPROG_textcolon := textcolon
ALLPROG_varfixed := varfixed
ALLPROG_innerenum := innerenum-a innerenum-b innerenum-c
ALLPROG_extmember := extmember
ALLPROGAR_extmember := extmember-b extmember-c
ALLPROG_fnptrptr := fnptrptr
ALLPROG_fnparen := fnparen
ALLPROG_tentdef := tentdef
ALLPROG_ownenum := ownenum-a ownenum-b
ALLPROG_tdenum := tdenum-a tdenum-b
ALLPROG_ptrsum := ptrsum
ALLPROG_fltinc := fltinc
ALLPROG_weakref := weakref
ALLPROG_structval := structval
ALLPROG_fortify := fortify
ALLPROG_asmtag := asmtag
ALLPROG_csround8 := csround8
ALLPROG_csround9 := csround9-a
ALLPROGAR_csround9 := csround9-b csround9-c
ALLPROG_csround10 := csround10
ALLPROG_csround11 := csround11
ALLPROG_csround12 := csround12
ALLPROG_csround15 := csround15
ALLPROG_csround18 := csround18
ALLPROG_objsize := objsize
ALLPROG_inlbody := inlbody
ALLPROG_anonlit := anonlit
ALLPROG_x87math := x87math
ALLPROGLIBS_x87math = $(OBJ)/math/libm.a
ALLPROG_sincosf := sincosf
ALLPROGLIBS_sincosf = $(OBJ)/math/libm.a
ALLPROG_localtag := localtag-a localtag-b
ALLPROG_structitem := structitem
ALLPROG_structcall := structcall
ALLPROG_statics := statics-a statics-b
ALLPROG_anonrec := anonrec
ALLPROG_enumown := enumown-a enumown-b
ALLPROG_statkind := statkind-a statkind-b
ALLPROG_condchain := condchain
ALLPROG_gsizeof := gsizeof
ALLPROG_structlit := structlit
ALLPROG_gencond := gencond
ALLPROG_charenum := charenum
ALLPROG_chararr := chararr
ALLPROG_ifuncjmp := ifuncjmp
ALLPROG_fnptr := fnptr-a fnptr-b
ALLPROG_typefn := typefn
ALLPROG_extown := extown-a extown-b
ALLPROG_ovf := ovf
ALLPROG_typename := typename
ALLPROG_nss := nss
ALLPROG_locale := locale
ALLPROG_enums := enums-a enums-b
ALLPROG_tagenum := tagenum
ALLPROGENV_locale = LOCPATH=$(BUILD)/locales
ALLPROGDEPS_locale = $(BUILD)/locales/C.utf8/LC_CTYPE
LOCALEDEF ?= $(error LOCALEDEF is not set: run this in `nix develop`)
$(BUILD)/locales/C.utf8/LC_CTYPE:
	mkdir -p $(BUILD)/locales
	I18NPATH=$(GLIBC_SRC)/localedata $(LOCALEDEF) -c --no-archive -i C -f UTF-8 $(BUILD)/locales/C.utf8 || test -e $@
# (ALLPROGAR_<name>: units more, each an archive's member, in that order, as a
# program's archives: csema takes them as far as the roots reach, gcc's link
# the first that defines a name)
define allprog
$$(FF)/$(1)-all.ff: $$(ALLPROG_$(1):%=$$(FF)/%-prog.i) $$(ALLPROGAR_$(1):%=$$(FF)/%-prog.i) $$(FF)/glibc/index.ff $$(CSEMA) $$(CSVIEW) | $$(FFTEXTT)
	$$(RUN) -v 9000000 -t 300 $$(CPRUN) $$(CSEMA) -l $$(CSFLAGS) -P glibc -I $$(FF)/glibc/index.ff -J $$(FF)/glibc.statics $$(if $$(GLIBC_START),,-T) \
	    $$(foreach u,$$(ALLPROG_$(1)),-O $$(FF)/$$(u)-prog.i) $$(foreach u,$$(ALLPROGAR_$(1)),$$(FF)/$$(u)-prog.i) -- main > $$(FF)/$(1)-all.ff.txt
	$$(FFTEXT) ff $$(FF)/$(1)-all.ff.txt > $$@
$$(FF)/$(1)-all: $$(FF)/$(1)-all.ff $$(FF)/glibc/index.ff $$(TTPC) $$(SHARED)
	$$(RUN) -t 900 $$(TTPC_RUN) $$(TTPCFLAGS_tests) $$(SHARED) $$< $$@ > $$@.lst
$$(FF)/$(1)-all.ref: $$(ALLPROG_$(1):%=progs/%.c) $$(ALLPROGAR_$(1):%=progs/%.c) $$(OBJ)/libc.a
	mkdir -p $$(FF)
	for u in $$(ALLPROG_$(1)) $$(ALLPROGAR_$(1)); do $$(RUN) -t 120 $$(GLIBC_CC) -O2 -fno-builtin $$(PROGFLAGS) $$(ALLPROGCFLAGS_$(1)) -c progs/$$$$u.c -o $$(FF)/$$$$u.ref.o || exit 1; done
	for u in $$(ALLPROGAR_$(1)); do $$(XPRE)ar rc $$(FF)/$$$$u.ref.a $$(FF)/$$$$u.ref.o || exit 1; done
	$$(RUN) -t 120 $$(GLIBC_CC) -static -nostdlib -o $$@ $$(OBJ)/csu/crt1.o $$(OBJ)/csu/crti.o $$(CRTBEGIN) \
	    $$(ALLPROG_$(1):%=$$(FF)/%.ref.o) $$(ALLPROGAR_$(1):%=$$(FF)/%.ref.a) -Wl,--start-group $$(OBJ)/libc.a $$(ALLPROGLIBS_$(1)) -lgcc -lgcc_eh -Wl,--end-group $$(CRTEND) $$(OBJ)/csu/crtn.o
$(1)-check: $$(FF)/$(1)-all.ref $$(FF)/$(1)-all $$(call expect,$(1)) $$(ALLPROGDEPS_$(1))
	@want=$$$$(head -n 1 $$(call expect,$(1)) | cut -d" " -f2); tail -n +2 $$(call expect,$(1)) > $$(FF)/$(1)-all.want; \
	for b in $(1)-all.ref $(1)-all; do \
	    s=0; $$(ALLPROGENV_$(1)) $$(RUN) -t 60 qemu-$$(GTARGET) $$(FF)/$$$$b > $$(FF)/$$$$b.out || s=$$$$?; \
	    test $$$$s -eq $$$$want || { echo "$(1)-check: $$$$b: exit status $$$$s, not $$$$want"; exit 1; }; \
	    cmp -s $$(FF)/$$$$b.out $$(FF)/$(1)-all.want || { echo "$(1)-check: $$$$b: wrong output"; diff $$(FF)/$$$$b.out $$(FF)/$(1)-all.want | head; exit 1; }; \
	done
	@echo "$(1)-check: gcc + libc.a and ttpc + all of glibc in ff agree on $$(GTARGET)"
.PHONY: $(1)-check
endef
$(foreach p,$(ALLPROGS),$(eval $(call allprog,$(p))))

# ---- a C call of an asm function that returns a floating value ---------------
# progs/asmcall.c against the asm functions of progs/asmcall-GTARGET.ff.txt
# (no glibc: csema -l as glibc's units are translated, _start the page's,
# where what no unit defines in C is asm; a program's, -P, would need its
# tree's index to know that): csema calls them through a pointer of the
# declaration's type, so the result is taken where the target's ABI returns
# it. Each target's exit status is progs/asmcall(.GTARGET).expect's, on each
# of its CPUS.
#   make GTARGET=riscv64|x86_64|aarch64|arm asmcall-check
$(FF)/asmcall.ff: progs/asmcall.c progs/asmcall-$(GTARGET).ff.txt $(CSEMA) | $(CPP) $(PREDEF)
	mkdir -p $(FF)
	$(RUN) -t 60 $(CPRUN) $(CPPI) --predef=$(PREDEF) -E $(PROGFLAGS) progs/asmcall.c -o $(FF)/asmcall.i
	$(RUN) -t 60 $(CPRUN) $(CSEMA) -l -t $(GTARGET) -S ../compiler/shared.ff $(FF)/asmcall.i -- main > $(FF)/asmcall.c.ff.txt
	cat $(FF)/asmcall.c.ff.txt progs/asmcall-$(GTARGET).ff.txt > $(FF)/asmcall.ff.txt
	perl ../compiler/gen/fftext.pl ff $(FF)/asmcall.ff.txt > $@
$(FF)/asmcall: $(FF)/asmcall.ff $(TTPC) $(SHARED)
	$(RUN) -t 300 $(TTPC_RUN) $(SHARED) $< $@ > $@.lst
asmcall-check: $(FF)/asmcall $(call expect,asmcall)
	@want=$$(head -n 1 $(call expect,asmcall) | cut -d" " -f2); \
	for cpu in $(CPUS); do \
	    s=0; $(RUN) -t 60 qemu-$(GTARGET) -cpu $$cpu $(FF)/asmcall || s=$$?; \
	    test $$s -eq $$want || { echo "asmcall-check: on $$cpu: exit status $$s, not $$want"; exit 1; }; \
	done; \
	echo "asmcall-check: a C call of an asm function's floating value as the ABI returns it, on $(GTARGET) ($(CPUS)): exit $$want"
.PHONY: asmcall-check

# ---- two library folders with the same statics, beside glibc (F-34) ---------
# The compiler's progs/cfolda and progs/cfoldb (impl, pick, tv and keep, statics
# under the same names in both) with glibc's main: glibc's _start runs apply_irel,
# which calls each ifunc's resolver from irelbody's table, so each folder's static
# pick, its alias's tv and its with's keep must be that folder's own (libfold.pl's
# dfold, cfas), in both include orders: exit 63 (each right one a bit). The
# folders are linked beside the program in FF, as an include names a folder from
# the tree's own. The compiler's cfolds is the same with a C _start (ifinit).
#   make GTARGET=riscv64|x86_64|aarch64|arm folds-check   (all of glibc in ff)
CFOLDS := $(wildcard ../compiler/progs/cfolda/*.ff ../compiler/progs/cfoldb/*.ff)
$(FF)/cfolds-%: progs/cfolds-%.ff.txt $(CFOLDS) $(FF)/glibc/index.ff $(TTPC) $(SHARED)
	mkdir -p $(FF)
	ln -sfn $(abspath ../compiler/progs/cfolda) $(FF)/cfolda
	ln -sfn $(abspath ../compiler/progs/cfoldb) $(FF)/cfoldb
	perl ../compiler/gen/fftext.pl ff $< > $@.ff
	$(RUN) -t 1800 $(TTPC_RUN) $(SHARED) $@.ff $@ > $@.lst
folds-check: $(FF)/cfolds-ab $(FF)/cfolds-ba
	@for p in ab ba; do \
	    s=0; $(RUN) -t 60 qemu-$(GTARGET) $(FF)/cfolds-$$p || s=$$?; \
	    test $$s -eq 63 || { echo "folds-check: cfolds-$$p: exit status $$s, not 63"; exit 1; }; \
	done; \
	echo "folds-check: two folders' statics of the same names each their own folder's beside glibc on $(GTARGET), both include orders: exit 63"
.PHONY: folds-check

# The inputs of the steps ports-check takes from its cache (pccache.mk)
include pccache.mk

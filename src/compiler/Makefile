# ttpc is plain RISC-V assembly, no libc: a static Linux riscv64 executable
# that only makes raw syscalls, built from hex0 (the hex seed, lane H, see
# HEXHOSTS) or with SEED=gnu assembled and linked by the bare-metal cross
# binutils, which also check the hex seed. On riscv64 it runs natively,
# elsewhere under qemu-riscv64. Without the cross binutils (no Nix) a
# host's own as and ld do for it.
ARCH := $(shell uname -m)
have = $(shell command -v $(1) 2>/dev/null)
native_or = $(if $(call have,$(2)as),$(2),$(if $(filter $(1),$(ARCH)),,$(2)))
CROSS   ?= $(call native_or,riscv64,riscv64-none-elf-)
AS      := $(CROSS)as
LD      := $(CROSS)ld
OBJCOPY := $(CROSS)objcopy
ASFLAGS ?= -march=rv64imac -mabi=lp64 -mno-arch-attr
QEMU    ?= $(if $(filter riscv64,$(ARCH)),,qemu-riscv64)

# The GNU twins of the ff programs (progs/riscv64/*.s): every extension ff
# encodes, no relaxation, linked with ff64.ld into ttpc's layout.
TWIN_ASFLAGS := -march=rv64imafdcv -mabi=lp64 -mno-relax
TWIN_LDFLAGS := --no-relax --no-warn-rwx-segments -T ff64.ld

# The Nix ld-wrapper injects -z relro / -z now hardening, which this static
# no-libc binary has no use for (ld warns). A non-Nix ld ignores this.
export NIX_HARDENING_ENABLE :=

# Everything built goes under the build folder of the repository.
BUILD ?= ../../build/compiler

BIN := $(BUILD)/ttpc

# ttpc -j N: every compile by a ttpc that has -j (stage1 and stage2, each
# host's, and what they build) runs its second pass on TTPCJ processes;
# the bytes are those of one. TTPCJ=1 turns it off. Never for the frozen
# links (stage0, ttpc1, ttpc2, ttpc3), which have no -j. Each process runs
# in the slot of its command (8G, ttp.slice 18G for all): 4 with 3 slots.
TTPCJ ?= 4
J := -j$(TTPCJ)

# The ff sources, edited in sicompass. ttpc is a program of only its own,
# ttpc.ff, with its constants in ttpc.defs.ff, on the shared page
# (shared.ff, from tools/mkff.ff: make refresh): ttpc --target riscv64 shared.ff ttpc.defs.ff
# ttpc.ff out. A C program is its program alone too: ttpc shared.ff prog.ff
# out. ttpc1.ff (the frozen ttpc of the chain) and the asm programs in
# progs/riscv64/ are whole trees (the shared pages of then, their own; the
# last page is what ttpc assembles); progs/riscv64/<name>.s is the GNU twin
# of one.
TTPC_FF := ttpc.ff
TTPC_SRC := shared.ff ttpc.defs.ff ttpc.ff
TTPC1_FF := ttpc1.ff
TTPC2_SRC := ttpc2.defs.ff ttpc2.ff
TTPC3_SRC := ttpc3.defs.ff ttpc3.ff
PROGS := exit42 hello wide
CPROGS := cexit cfib cloop chello cexpr cstruct cnow cct cct2 cunroll ctasm ctmix celse casm casm2 casmfail cstring cscope cint cint64 ci128 cf16 cfixed cflow ctypes cself cunion cbits cinit ccalls cvarargs ctls clib cifunc cifuncaddr cifunclib cifuncbare ccomplit casmfn cincdec cparen cdot cgroups ccast caddrc cweak cifvalue cvapack cfloat cfloats cfloats32 cgnu cpath ccond clabels calloca caddrlit canon casmentry cloopsp cvamem cnullary clayers clayerslib clazy ctlstp cpair cpaircall cpairmul cpairjmp cchar cfnaddr cvlasize carraylit clicense calign cldlit cgroupdot casmalign ccomplex cbodylayers cgeneric csection creach cldneg ctextitem cemptyitem cctor cnarrowret cdatasep cenumtype ctlitstmt calignattr ccleanup ccleanupeh chexinf cvaptr cmanyargs cdeclcolon ccomplexq cdebug cline cldalign cglobroom cwidestmt clocalign32 cenumbits cempty cvlaglob cctemit canonlit cunionld carrayop clocaltype clibscope cprogroups cjitdata cenum ctsize cflexinit cenumtext cselfinit cpacked cgsizeof cenumchar cselfcl caggitem cstartparam casmaddr ctlslate cvalgroup cvecops casmlayers clocalpath ctextdef casmalignpage cfltinc cweakref clocalpathlib cvalpath caddrname casmdata ccasescope cldend ccharitem cdecay clocaltext cvalrec cmanytexts cbraces cctlong ccomplexlit cvoidcast cgtextoff cfcmpsig ccharsole cstructlazy cparamscope clocaltype2 ccmpdcvt cctldlit casmlib csetjmp cjitpair cvapackstk cvapackstkd cdeclzero cpwlocal cenumlit cvapackarm cfltcond caggcopy carrindex cabiscope czerosize caliasoff ctyshare calignlit ctlsalign ccondtext cemptytext csufitem cpplanscope clabellocal cweakobj ctextname clocalabel cgfold casmsave cindex cloopsp2 cptrdiff cdotidx ccharlit calloca2 cweakfn cincdead cptrdecl cszofwide cwidegate cdotcut cstructarg callocabase ctlitaddr cselfret cfnres cfnroom2 cfnfield conefield cltab cwidefield cglobsmall cwidesum cwideops cfnmention cwidelocal cfnpath cfnget cgcond cstexpr cmanyargs2 cmanyargs3 cmanyargs4 cmanyparams cctorlayer crodata clonglist clitpath calalign cinitarray clitnest cdotsect cemptyres csecjvars csecscan cfpconst cu32ops cownbasic cownnest cownfield cownchain cownloop cownrealloc cvecabi cavx cstack celfflags cgcastarith csizeofvar csecro cwidelib ci8text cfnlayers cfnvar chexlit64 cmethods cctors ctemps crefs covl copers cconv cimpl cabicls ccasts cdflt cstatic cenumty caccess cnested cauto cauto2 clit128 clitdec clazyrt cbase cvirt cvdtor cvpure cenumdup cenumdup2 cmulti ctextleaf cfieldsum ctwofold ctwofold2 cfolds cfolds2 cjstate cvecitem cvecpair ccastsuf cctwide cfieldtext
SHARED := shared.ff
# the forms GNU as picks for x86_64, for its asm alone (gen/mkgnuff.pl)
X86GNU := x86_64gnu.ff
WHOLE := $(TTPC1_FF) $(PROGS:%=progs/riscv64/%.ff)
TREES := $(WHOLE) $(SHARED) ttpc.defs.ff $(TTPC_FF) $(TTPC2_SRC) $(TTPC3_SRC) $(filter-out $(WHOLE) progs/clazylib/never.ff progs/clazyrtlib/never.ff,$(wildcard progs/*/*.ff)) $(wildcard tools/*.ff) $(wildcard isa/*.ff) $(CPROGS:%=progs/%.ff) progs/cnowfail.ff progs/creserved.ff progs/cmisplaced.ff progs/cgfoldfail.ff \
	progs/cws.ff progs/cinclude.ff progs/cwsnofile.ff progs/cwsplace.ff progs/cincludelate.ff \
	progs/clibdefs.ff progs/cpathdefs.ff progs/cifuncdefs.ff progs/casmfndefs.ff progs/casmaligndefs.ff progs/casmentrydefs.ff progs/cweakdefs.ff progs/clayerslibdefs.ff progs/cuntyped.ff progs/citems.ff progs/cchartext.ff progs/ctypeout.ff progs/cbelow.ff progs/cargfew.ff progs/cargmany.ff progs/cctemitdefs.ff progs/creachdefs.ff progs/ctextitemdefs.ff progs/cctordefs.ff progs/cinitarraydefs.ff progs/clocaltypedefs.ff progs/cnoitems.ff progs/clibscopea.ff progs/clibscopeb.ff progs/cprogroupsdefs.ff progs/cenumdefs.ff progs/cenumtextdefs.ff progs/cselfclfail.ff progs/clitplacefail.ff progs/csfnamefail.ff language.ff progs/casmaddrdefs.ff progs/ctlslatedefs.ff progs/casmlayersdefs.ff progs/clocalpathdefs.ff progs/ctextdefdefs.ff progs/cfltincdefs.ff progs/cweakrefdefs.ff progs/clocalpathlibdefs.ff progs/casmdatadefs.ff progs/caddrnamefail1.ff progs/caddrnamefail2.ff progs/caddrnamefail3.ff progs/caddrnamefail4.ff progs/ccxopfail.ff progs/cfcmpsigdefs.ff progs/cgitemcall1.ff progs/cgitemcall2.ff progs/casmlibdefs.ff progs/csetjmpdefs.ff progs/cpwlocaldefs.ff progs/cenumlitdefs.ff progs/cvapackfixfail.ff progs/cvapackfixfail2.ff progs/cweakobjdefs.ff progs/caggcopyfail1.ff progs/caggcopyfail2.ff progs/caggcopyfail3.ff progs/clocalabeldefs.ff progs/caliasoffdefs.ff progs/caliasofffail1.ff progs/caliasofffail2.ff progs/casmsavedefs.ff progs/callocaaddr.ff progs/cptrdecldefs.ff progs/cleafdot.ff progs/cleafpc.ff progs/cstructargdefs.ff progs/cjcfadefs.ff progs/cselfretdefs.ff progs/cselffail1.ff progs/cselffail2.ff progs/csecjvarsdefs.ff progs/cowndefs.ff progs/cownchaindefs.ff progs/cownleak.ff progs/cavxfail.ff progs/cwidelibdefs.ff progs/cfnlayersdefs.ff progs/cenumambfail1.ff progs/cenumambfail2.ff progs/cenumambfail3.ff progs/cnestfail1.ff progs/cnestfail2.ff progs/cautofail1.ff progs/cautofail2.ff progs/cautofail3.ff progs/cautofail4.ff progs/cconstfail1.ff progs/cconstfail2.ff progs/cweakbodyfail1.ff progs/cweakbodyfail2.ff progs/cweakbodyfail3.ff progs/cweakbodyfail4.ff progs/cweakbodyfail5.ff progs/clit128fail1.ff progs/clit128fail2.ff progs/clit128fail3.ff progs/clibword.ff progs/clibwordwords.ff progs/cstructptrfail.ff progs/ctwofoldfail.ff progs/cjstatedefs.ff progs/cvecitemfail1.ff progs/cvecitemfail2.ff progs/cvecitemfail3.ff progs/cvecitemfail4.ff progs/cldctfail.ff progs/cfwalk.ff progs/cfwalkdefs.ff
P := $(BUILD)/progs

# The trees as the frozen ttpcs read them (stage0 and the seeds of the
# hosts, ttpc1, ttpc2, ttpc3): without their licenses, a word younger than
# they are, and in the C words of before (tools/unlicense.ff, as
# gen/unlicense.pl). A license emits nothing, so what they make is the same;
# stage1 makes stage2 from the trees with their licenses, and stage1 ==
# stage2 checks it. The unlicense that makes them is ttp's own, in ff:
# ttpc3 compiles it from tools/old/ (below), so no Perl is in the chain.
BOOT := $(BUILD)/boot
NL := $(BUILD)/nl
$(NL)/%.ff: %.ff $(BOOT)/unlicense
	@mkdir -p $(dir $@)
	$(QEMU) $(BOOT)/unlicense $< > $@.tmp && mv $@.tmp $@

# What the links before ttpc3 read, and ttpc3 reads the tools in, committed
# (each a copy of what ttp's tools make of a source, without its license
# root: its license is in LICENSES; copies-check checks that the ff tools and
# the Perl make each of them, and `make copies` makes them again after its
# source changed):
#   boot/riscv64/shared.ff  ttpc1's shared page (linking ttpc2): shared.ff
#                           unlicensed, trimmed to riscv64, frozen
#   boot/riscv64/shared1.ff ttpc2's (ttpc2.self, ttpc3) and ttpc3's when it
#                           compiles the tools: unlicensed, trimmed to riscv64
#   boot/<host>/shared1.ff  the same on a host: trimmed to riscv64 and it
#   boot/<host>/ttpc2.ff, ttpc2.defs.ff, ttpc3.ff, ttpc3.defs.ff
#                           ttpc2 and ttpc3 for a host (mkhost <host>), which
#                           the host's seed and ttpc2 read before its ttpc3
#   boot/<host>/whole.ff    the whole tree of the host's ttpc2 that its seed
#                           assembles (mkwhole <host> of mkhost's ttpc2)
#   tools/old/<tool>.ff     ttp's tools in the C words of before, which ttpc3
#                           reads (unlicense -t OLDTYPES tools/<tool>.ff)
HOSTBOOT := ttpc2.ff ttpc2.defs.ff ttpc3.ff ttpc3.defs.ff whole.ff
BOOTCOPY := boot/riscv64/shared.ff boot/riscv64/shared1.ff $(foreach h,x86_64 aarch64 arm,boot/$(h)/shared1.ff $(HOSTBOOT:%=boot/$(h)/%))
OLDTOOLS := rt sha256 fftree words unlicense mk mkhost
OLDLIB := $(foreach t,rt sha256 fftree words,tools/old/$(t).ff)
OLDMK := $(OLDLIB) tools/old/mk.ff
OLDTYPES := $(foreach t,rt sha256 fftree words mk,-t tools/$(t).ff)
COPIES := $(BOOTCOPY) $(OLDTOOLS:%=tools/old/%.ff)

all: $(BIN)

$(BUILD) $(P):
	mkdir -p $@

# Print the tree of ttpc.ff, or of FF=<file>.
FF ?= $(TTPC_FF)
test: $(BIN)
	$(QEMU) $(BIN) $(FF)

# ttpc assembles a program, its listing goes to <name>.lst.
$(P)/%.elf: $(NL)/progs/riscv64/%.ff $(BIN) | $(P)
	$(QEMU) $(BIN) $< $@ > $(P)/$*.lst

$(P)/%.twin.bin: progs/riscv64/%.s ff64.ld | $(P)
	$(AS) $(TWIN_ASFLAGS) $< -o $(P)/$*.twin.o
	$(LD) $(TWIN_LDFLAGS) $(P)/$*.twin.o -o $(P)/$*.twin
	$(OBJCOPY) -O binary $(P)/$*.twin $@

# Every file is kept once made (.SECONDARY, no intermediate is removed),
# but a recipe that fails or is stopped deletes its half-made target
# (.DELETE_ON_ERROR; a stage, a tool or a program that make would take as
# made otherwise). A listing (> $@.lst) and a failing test's output (ctime's
# .err files) are no target, and stay for the reader.
.SECONDARY:
.DELETE_ON_ERROR:

# Every tree must read back to the same bytes from its text form (which
# also checks its hashes).
roundtrip: | $(BUILD)
	@for t in $(TREES); do \
	    perl gen/fftext.pl txt $$t > $(BUILD)/roundtrip.ff.txt && \
	    perl gen/fftext.pl ff $(BUILD)/roundtrip.ff.txt | cmp - $$t || exit 1; \
	done
	@echo "roundtrip: $(TREES)"

# Every tree has its license at its root (license / SPDX expression / the
# notice, a line per child), its SPDX ids known to gen/spdx.txt; the frozen
# files, which stay as they are, have theirs in LICENSES. A tree with an
# unknown id fails. licenses is tools/licenses.ff, built by stage2 ($(CT),
# see TOOLLIB); gen/licenses.pl, the second implementation, gives the same
# in tools-check. The rules of decls and licenses are after CT.
LICENSED := $(TREES) $(COPIES) $(X86GNU) shared.ff.txt $(wildcard macros/*.ff.txt) language.ff.txt gen/license.ff.txt

# Every program, after its 120-byte ELF header, must be byte-identical to
# its GNU twin.
# The language's text: language.ff.txt makes language.ff (gen/fftext.pl)
# and comes back from it unchanged, and no line of it is over a node's 255
# bytes: a longer one goes on in children (the long-comment rule, never
# shortened), so a long line fails here rather than breaking language.ff.
langcheck:
	@LC_ALL=C awk '{ t = $$0; sub(/^ +/, "", t); if (length(t) > 255) { print "langcheck: language.ff.txt:" NR ": " length(t) " bytes (max 255): go on in children"; bad = 1 } } END { exit bad }' language.ff.txt
	@perl gen/fftext.pl ff language.ff.txt | cmp -s - language.ff || { echo "langcheck: language.ff is not language.ff.txt's (perl gen/fftext.pl ff language.ff.txt > language.ff)"; exit 1; }
	@perl gen/fftext.pl txt language.ff | cmp -s - language.ff.txt || { echo "langcheck: language.ff as text is not language.ff.txt"; exit 1; }
	@echo "langcheck: language.ff.txt and language.ff the same, no line over 255 bytes"
.PHONY: langcheck
# gen/slot.sh hands its slots out first come, first served
# (gen/slottest.sh, each case in a folder of its own): six waiters in order
# (one killed while it waits) get one slot in their order; a waiter of 2
# slots passes an older one of 1 for slot 2, never for slot 1; ticket
# numbers go on past an empty slotq/next; no ticket is left.
slot-check:
	@sh gen/slottest.sh
.PHONY: slot-check
# Only ccg compiles a definition (calls cc), with lib_grp its own group: one compiled by
# cc from anywhere else looks its names up as the program's, not its folder's, and so
# misses its folder's statics (F-34: ctplace's .preinit_array globals did, 2026-12-30).
# A call of cc (or a j to it) in any other function of ttpc.ff fails here.
ccgcheck:
	@perl gen/fftext.pl txt $(TTPC_FF) | LC_ALL=C awk ' \
	    /^ *[a-z][A-Za-z0-9_]*:$$/ { d = match($$0, /[^ ]/); if (d <= 9) { fn[d] = $$0; for (k in fn) if (k + 0 > d) delete fn[k] } } \
	    $$0 ~ /^ *cc$$/ && prev ~ /^ *(call|j|tail)$$/ && match($$0, /[^ ]/) == match(prev, /[^ ]/) + 2 { \
	      f = ""; for (k = 9; k >= 1; k--) if (k in fn) { f = fn[k]; break }; gsub(/[ :]/, "", f); n++; \
	      if (f != "ccg") { print "ccgcheck: $(TTPC_FF):" NR ": cc is called in " f ": only ccg compiles a definition (its folder its lib_grp)"; bad = 1 } } \
	    { prev = $$0 } END { if (!n) { print "ccgcheck: no call of cc in ccg"; bad = 1 }; exit bad }'
	@echo "ccgcheck: only ccg calls cc"
.PHONY: ccgcheck
# No name is defined twice in one group of ttpc.ff (its numbered layers are transparent): ttpc's
# assembler takes a name where it finds it first and says nothing, so a patch's second definition
# of a name another has in that group is never used, and its calls run the other's (cxxvtt.pl's
# cxyfix and cxy_s, cxxnest.pl's in the group cxmmeth: progs/cnested stopped, 2027-01-01). One
# name in two groups (cxv_s of cxmmeth and cc) is two names, each its group's.
namecheck:
	@perl gen/fftext.pl txt $(TTPC_FF) | LC_ALL=C awk ' \
	    function done(d) { while (sp > 0 && dep[sp] >= d) { if (!grp[sp] && nm[sp] !~ /^[0-9]+$$/) { k = sc[sp] "/" nm[sp]; \
	      if (k in at) { print "namecheck: $(TTPC_FF): " nm[sp] " is defined twice in " (sc[sp] == "" ? "the page" : sc[sp]) ", lines " at[k] " and " ln[sp]; bad = 1 } \
	      else { at[k] = ln[sp]; n++ } } sp-- } } \
	    { i = match($$0, /[^ ]/); d = (i - 1) / 2; t = substr($$0, i); done(d); \
	      if (t ~ /^[a-z0-9_][A-Za-z0-9_.]*:$$/) { if (sp > 0 && dep[sp] == d - 1) grp[sp] = 1; s = ""; \
	        for (j = 1; j <= sp; j++) if (nm[j] !~ /^[0-9]+$$/) s = s "/" nm[j]; \
	        sp++; dep[sp] = d; nm[sp] = substr(t, 1, length(t) - 1); grp[sp] = 0; sc[sp] = s; ln[sp] = NR } } \
	    END { done(0); if (n < 1000) { print "namecheck: only " n " definitions in $(TTPC_FF)"; bad = 1 }; exit bad }'
	@echo "namecheck: no name is defined twice in a group of $(TTPC_FF)"
.PHONY: namecheck
# No function of ttpc.ff writes an s register its enterN does not save: enterN saves ra and
# s4..s(3+N) (enter1 s4, enter8 s4..s11), so a write to one above them spoils its caller's
# (cxxrtti.pl's cxtjti, enter3 with s7: cxtidc's end lost, dynamic_cast<S1 *> (pa) != 0 without
# its !=, 2027-01-01). A function is a named node whose first instruction is enterN, with its
# labels after it (names not in lower case); a write is an instruction's last operand, but for
# stores, branches, jumps and calls. One inside another may write what the one around it saves
# (its helpers share its registers). Not covered: a function with a prologue by hand (addi -N sp sp
# first, 112 of them on 2027-01-01), and a leaf helper without enterN, which works in its caller's
# registers (abivaarg).
regcheck:
	@perl gen/fftext.pl txt $(TTPC_FF) | LC_ALL=C awk ' \
	    function flush() { if (ins != "" && sp > 0 && ins !~ /^(sd|sw|sh|sb|fsd|fsw|beq|bne|blt|bge|bltu|bgeu|beqz|bnez|bltz|bgez|blez|bgtz|j|jr|call|tail|ret|ecall)$$/ && last ~ /^s[0-9]+$$/) { \
	      r = substr(last, 2) + 0; m = 0; for (k = 1; k <= sp; k++) if (top[k] > m) m = top[k]; \
	      if (r > m && r >= 4) { print "regcheck: $(TTPC_FF): " fn[sp] " (line " fl[sp] ", enter" en[sp] " saves s4..s" top[sp] "): line " il ": " ins ops; bad++ } } \
	      ins = ""; ops = ""; last = "" } \
	    { i = match($$0, /[^ ]/); if (!i) next; d = (i - 1) / 2; t = substr($$0, i); \
	      if (incom && d > cd) next; incom = 0; \
	      if (ins != "" && d == id + 1) { ops = ops " " t; last = t; next } \
	      flush(); \
	      while (sp > 0 && (d < fd[sp] || d == fd[sp] && t ~ /^[a-z0-9_][A-Za-z0-9_.]*:$$/)) sp--; \
	      if (pend != "" && d == pd + 1) { \
	        if (t ~ /^enter[0-9]+$$/) { if (sp > 0 && fd[sp] == pd) sp--; sp++; fn[sp] = pend; fd[sp] = pd; fl[sp] = pl; en[sp] = substr(t, 6) + 0; top[sp] = 3 + en[sp]; nf++; pend = ""; next } \
	        if (t == "addi") { hp = 1; hd = d; next } if (t != "comment") pend = "" } \
	      if (hp) { if (d == hd + 1) { ha = ha " " t; if (++hn < 3) next; \
	          if (ha ~ /^ -[0-9]+ sp sp$$/) { if (sp > 0 && fd[sp] == pd) sp--; sp++; fn[sp] = pend; fd[sp] = pd; fl[sp] = pl; en[sp] = "-"; top[sp] = 11; nh++ } } \
	        hp = 0; ha = ""; hn = 0; pend = "" } \
	      if (t == "comment") { incom = 1; cd = d; next } \
	      if (t ~ /:$$/) { pend = substr(t, 1, length(t) - 1); pd = d; pl = NR; next } \
	      ins = t; id = d; il = NR } \
	    END { flush(); if (nf < 500) { print "regcheck: only " nf " functions with enterN in $(TTPC_FF)"; bad++ }; exit bad > 0 }'
	@echo "regcheck: no function of $(TTPC_FF) writes an s register its enterN does not save"
.PHONY: regcheck
# Every function of the ttpc of the fixed-width hosts (riscv64, aarch64, arm) starts on 4
# bytes (ttpc's own code has no compressed instructions): data among the code (an ascii)
# needs an align after it, or a call to what follows is cut (aarch64's bl, arm's b: the
# offset's low bits) or traps (riscv64). libfold.pl's msg_stin left lzlib and rtlazy at odd
# addresses (F-39's count, 2026-12-30); x86_64 runs such code, so only these hosts show it.
# Their -g builds (the cross's, stage2's for riscv64), each FUNC symbol's address; str_host
# is data (the ascii of the host_name macro), which -g types as a function, as any call's.
$(BOOT)/stage2.g: $(TTPC_SRC) $(BOOT)/stage2
	$(QEMU) $(BOOT)/stage2 $(J) -g --target riscv64 $(TTPC_SRC) $@ > $@.lst
ALIGNED := $(BOOT)/stage2.g $(BUILD)/aarch64/cross.g $(BUILD)/arm/cross.g
aligncheck: $(ALIGNED)
	@for f in $(ALIGNED); do readelf -sW $$f | LC_ALL=C awk -v f=$$f ' \
	    $$4 == "FUNC" && $$2 !~ /[048cC]$$/ && $$8 != "str_host" { print "aligncheck: " f ": " $$8 " at 0x" $$2 " is not on 4 bytes"; bad = 1 } \
	    $$4 == "FUNC" { n++ } END { if (!n) { print "aligncheck: " f ": no function symbols"; bad = 1 }; exit bad }' || exit 1; done
	@echo "aligncheck: every function of the riscv64, aarch64 and arm ttpc is on 4 bytes"
.PHONY: aligncheck
check: expects roundtrip decls langcheck ccgcheck namecheck regcheck aligncheck $(PROGS:%=$(P)/%.elf) $(PROGS:%=$(P)/%.twin.bin)
	@for p in $(PROGS); do \
	    tail -c +121 $(P)/$$p.elf | cmp - $(P)/$$p.twin.bin || exit 1; \
	    echo "check: $$p: ttpc and GNU as agree"; \
	done

# The programs that run do what they should.
run: $(P)/exit42.elf $(P)/hello.elf
	$(QEMU) $(P)/exit42.elf; s=$$?; echo "exit42: exit status $$s"; test $$s -eq 42
	$(QEMU) $(P)/hello.elf > $(P)/hello.out
	printf 'hello, ff\nhello, ff\nhello, ff\n' | cmp - $(P)/hello.out
	@echo "hello: prints its three lines"

# The bootstrap, a chain of versions. ttpc.s (hosts/riscv64/), as the hex
# seed makes it (or GNU as, SEED=gnu), is stage0. ttpc1.ff, frozen like ttpc.s, is ttpc in the
# language of stage0, a whole tree below its 1 MiB: stage0 assembles it
# into ttpc1, which must assemble itself into itself, assemble every asm
# program and print ttpc1.ff exactly as stage0 does. ttpc1 assembles ttpc2
# (TTPC2_SRC, ttpc.ff frozen when the seeds' 1 MiB got tight), which must
# assemble itself into itself; ttpc2 assembles ttpc3 (TTPC3_SRC, ttpc.ff
# frozen when it learnt layers, 0: 1: ..., before using them), which must
# assemble itself into itself; ttpc3 assembles ttpc (TTPC_SRC) into stage1,
# stage1 assembles it into stage2: they must be the same, the fixed point.
# ttpc1 gets shared.ff in its own language
# (frozen): without the comments, which it knows only in code, and
# without else if:, which it would take for a register. Neither emits
# anything: stage1 is the same. ttpc1 and ttpc2 get it with only the
# sections they assemble with (trim), for their 4 MiB of input, and
# insize (copies-check: tools/insize.ff, as gen/insize.pl) stops a link of
# theirs whose input passes 3.5 MiB.
# Both are committed copies (boot/riscv64/, above): they come before ttpc3,
# which is the first link to compile ttp's tools (tools/old/: unlicense,
# for the NL trees of stage1 and of ttpc3.self). Which link reads what:
#   stage0  ttpc1.ff (frozen, no license) -> ttpc1
#   ttpc1   boot/riscv64/shared.ff, TTPC2_SRC -> ttpc2
#   ttpc2   boot/riscv64/shared1.ff, TTPC2_SRC -> ttpc2.self; TTPC3_SRC -> ttpc3
#   ttpc3   boot/riscv64/shared1.ff, tools/old/ -> boot/unlicense
#   ttpc3   NL trees (boot/unlicense) -> ttpc3.self, stage1
#   stage1  the trees as they are -> stage2

$(BOOT):
	mkdir -p $@

$(BOOT)/ttpc1: $(TTPC1_FF) $(BIN) | $(BOOT)
	$(QEMU) $(BIN) $< $@ > $@.lst

$(BOOT)/ttpc1.self: $(TTPC1_FF) $(BOOT)/ttpc1
	$(QEMU) $(BOOT)/ttpc1 $< $@ > $@.lst

$(BOOT)/ttpc2: boot/riscv64/shared.ff $(TTPC2_SRC) $(BOOT)/ttpc1
	$(QEMU) $(BOOT)/ttpc1 --target riscv64 boot/riscv64/shared.ff $(TTPC2_SRC) $@ > $@.lst

# ttpc1 and ttpc2 read at most 4 MiB: they get shared.ff with only riscv64's
# section (trim), which is all that emits anything for them.
$(BOOT)/ttpc2.self: boot/riscv64/shared1.ff $(TTPC2_SRC) $(BOOT)/ttpc2
	$(QEMU) $(BOOT)/ttpc2 --target riscv64 boot/riscv64/shared1.ff $(TTPC2_SRC) $@ > $@.lst

$(BOOT)/ttpc3: $(TTPC3_SRC) $(BOOT)/ttpc2 boot/riscv64/shared1.ff
	$(QEMU) $(BOOT)/ttpc2 --target riscv64 boot/riscv64/shared1.ff $(TTPC3_SRC) $@ > $@.lst

# ttp's unlicense, compiled by ttpc3 from its copy in the words of before
$(BOOT)/unlicense: $(OLDLIB) tools/old/unlicense.ff boot/riscv64/shared1.ff $(BOOT)/ttpc3
	$(QEMU) $(BOOT)/ttpc3 --target riscv64 boot/riscv64/shared1.ff $(OLDLIB) tools/old/unlicense.ff $@ > $@.lst
	chmod +x $@

$(BOOT)/ttpc3.self: $(NL)/$(SHARED) $(TTPC3_SRC) $(BOOT)/ttpc3
	$(QEMU) $(BOOT)/ttpc3 --target riscv64 $(NL)/$(SHARED) $(TTPC3_SRC) $@ > $@.lst

$(BOOT)/stage1: $(TTPC_SRC:%=$(NL)/%) $(BOOT)/ttpc3
	$(QEMU) $(BOOT)/ttpc3 --target riscv64 $(TTPC_SRC:%=$(NL)/%) $@ > $@.lst

$(BOOT)/stage2: $(TTPC_SRC) $(BOOT)/stage1
	$(QEMU) $(BOOT)/stage1 $(J) --target riscv64 $(TTPC_SRC) $@ > $@.lst

bootstrap: $(BOOT)/ttpc1.self $(BOOT)/ttpc2.self $(BOOT)/ttpc3.self $(BOOT)/stage2 $(PROGS:%=$(P)/%.elf)
	cmp $(BOOT)/ttpc1 $(BOOT)/ttpc1.self
	@echo "bootstrap: ttpc1 assembles itself"
	cmp $(BOOT)/ttpc2 $(BOOT)/ttpc2.self
	@echo "bootstrap: ttpc2 assembles itself"
	cmp $(BOOT)/ttpc3 $(BOOT)/ttpc3.self
	@echo "bootstrap: ttpc3 assembles itself"
	cmp $(BOOT)/stage1 $(BOOT)/stage2
	@echo "bootstrap: stage1 == stage2"
	@for p in $(PROGS); do \
	    $(QEMU) $(BOOT)/ttpc1 $(NL)/progs/riscv64/$$p.ff $(BOOT)/$$p.elf > $(BOOT)/$$p.lst && \
	    cmp $(BOOT)/$$p.elf $(P)/$$p.elf && cmp $(BOOT)/$$p.lst $(P)/$$p.lst || exit 1; \
	done
	$(QEMU) $(BIN) $(TTPC1_FF) > $(BOOT)/tree0.txt
	$(QEMU) $(BOOT)/ttpc1 $(TTPC1_FF) | cmp - $(BOOT)/tree0.txt
	@echo "bootstrap: ttpc1 assembles and prints like stage0"

# The C programs (progs/c*.ff) use the C layer, which ttpc.s predates:
# stage2, ttpc as ttpc.ff makes it, assembles them. Each must exit with the
# status on the first line of progs/<name>.expect ("exit N") and print the
# rest of it. A C program is only its program: the shared pages come from
# shared.ff.
$(P)/%.celf: progs/%.ff $(SHARED) $(BOOT)/stage2 | $(P)
	$(QEMU) $(BOOT)/stage2 $(J) $(TTPCFLAGS) $(SHARED) $< $@ > $(P)/$*.lst

# The vector instructions (RVV 1.0), which ttpc.s predates: stage2
# assembles progs/riscv64/rvv.ff, a program-only tree that mkrvv.pl writes
# with its GNU twin rvv.s, every instruction unmasked and under v0.t. They
# must be byte-identical after the ELF header (as far as the twin goes: the
# frame's program headers follow the program).
$(P)/rvv.velf: progs/riscv64/rvv.ff $(SHARED) $(BOOT)/stage2 | $(P)
	$(QEMU) $(BOOT)/stage2 $(J) $(SHARED) $< $@ > $(P)/rvv.lst

rvv: $(P)/rvv.velf $(P)/rvv.twin.bin
	tail -c +121 $(P)/rvv.velf | head -c $$(wc -c < $(P)/rvv.twin.bin) | cmp - $(P)/rvv.twin.bin
	@echo "rvv: ttpc and GNU as agree on the vector instructions"

# The instructions of aarch64 that glibc's asm needs beyond the base
# (Advanced SIMD, SVE, SME, MTE, MOPS, the q registers, hints): stage2
# assembles progs/aarch64/simd.ff, which mksimd.pl writes with its GNU twin
# simd.s; byte-identical after the ELF header, as rvv.
$(P)/aarch64/simd.twin.bin: progs/aarch64/simd.s $(TLDS_aarch64) | $(P)/aarch64
	$(CROSS_aarch64)as -march=armv9.4-a+sve+sme+memtag+mops $< -o $(P)/aarch64/simd.twin.o
	$(CROSS_aarch64)ld --no-relax --no-warn-rwx-segments -T $(TLDS_aarch64) $(P)/aarch64/simd.twin.o -o $(P)/aarch64/simd.twin
	$(CROSS_aarch64)objcopy -O binary $(P)/aarch64/simd.twin $@

simd: $(P)/aarch64/simd.elf $(P)/aarch64/simd.twin.bin
	tail -c +121 $(P)/aarch64/simd.elf | head -c $$(wc -c < $(P)/aarch64/simd.twin.bin) | cmp - $(P)/aarch64/simd.twin.bin
	@echo "simd: ttpc and GNU as agree on aarch64's SIMD, SVE, SME, MTE and MOPS instructions"

ctest: $(CPROGS:%=$(P)/%.celf)
	@for p in $(CPROGS); do \
	    tail -n +2 progs/$$p.expect > $(P)/$$p.want; \
	    $(QEMU) $(P)/$$p.celf > $(P)/$$p.out; s=$$?; \
	    want=$$(head -n 1 progs/$$p.expect | cut -d" " -f2); \
	    test $$s -eq $$want || { echo "ctest: $$p: exit status $$s, not $$want"; exit 1; }; \
	    cmp $(P)/$$p.out $(P)/$$p.want || { echo "ctest: $$p: wrong output"; exit 1; }; \
	    echo "ctest: $$p"; \
	done

# compile time: cnow prints while it is compiled and none of that is in
# the program, ctasm does so by calling asm of its page, ctmix with asm
# and C mixed in one compile-time function, cct keeps only the branch its
# condition takes (a lambda with if, else and emit), cnowfail fails to
# compile with its message, and so do creserved, which declares a variable
# named * pointer, cmisplaced, with compile time on a while, cuntyped, a global declaration
# without a type, citems, several items on a long, cchartext, text in a
# char, ctypeout, type outside compile time, and cbelow, a local used
# above its declaration, cgfoldfail, an address in a global's item gval
# cannot work out, cargfew and cargmany, calls with fewer and
# more arguments than parameters (on every target; the message names the C function, argplace.pl), cnoitems, a struct
# type as a value with no items after it (on every target), cselfclfail, a union global from a compound literal of its type, clitplacefail, a literal's struct place of a number (on every target), csfnamefail, a runtime function ttpc calls (__addtf3) that nothing defines, named (on every target),
# caddrnamefail1-4, name / & address of a name defined nowhere (a local's item, after =, after a cast) and a goto to a
# label the function lacks: unknown name, ccxopfail, a complex operand of + (on every target). cavxfail, a direct call between plain code and code marked avx
# passing a 32-byte vector (gcc passes it in memory, its -mavx code in ymm0): stops on x86_64, naming the callee (avx.pl). cgitemcall1-2, a global's item calling
# a function of the program, defined before it and after it (on every target). cvapackfixfail and cvapackfixfail2, a va_arg_pack call whose arguments before it are not the function's own (on every target; on arm one of other parity). caggcopyfail1 .. caggcopyfail3, a local struct given a struct of another type: as its one item (a call, a variable) and as the item of an int field (on every target). cvecitemfail1, 2 and 4, a vector given where its type differs (a vector of other elements, a struct, a struct field) and cvecitemfail3, an operator of one vector (!v): stop, naming the place (on every target). cldctfail, a long double global of more than 8 bytes that only a run while compiling can work out (cast / long double / : 5): stops, naming the place (riscv64, x86_64, aarch64; on arm a long double is a double). caliasofffail1 and caliasofffail2, alias / target / n of a target that is no array and n 8, and of an array of i64 and n 4 (on every target). callocaaddr, alloca / & address: alloca has no address (on every target, allocasp.pl). cmanytypes, 70000 struct types and their globals (gen/mkmanytypes.pl), compiles and exits 42. clookups, 20000 long-named globals on layers read by 1000 functions (gen/mklookups.pl), compiles and exits 49. (cvecx64, x86_64's vector
# cleafdot (two . cuts in one node, fault 60) and cleafpc (pc, the location counter, on all but arm): a leaf of C that names no value stops (cleafasm.pl).
# test, no longer stops riscv64's ttpc: vectors are every target's, vecops.pl, cvecops.)
# cselffail1 and cselffail2, a struct that holds itself by value (directly, and through a struct and an array of it): stops, naming it (on every target, selfrec.pl).
# cenumambfail1 and cenumambfail2, a constant's own name that two enums of the page define with different values, used alone (a page of a few definitions, and one of over 32, the index): stops, naming both (on every target, cxxenum.pl). cenumambfail3, one enum once per unit whose third copy has another value: stops, naming the first and the third (on every target).
# cnestfail1, C++'s nested types that make the page more than 255 children when ttpc moves them out to it, and cnestfail2, a nested type's name with its
# struct's over 255 bytes: stop, naming the struct and the nested type (on every target, cxxnest.pl).
# cautofail1, a local's auto without a value, cautofail2, returns of different types where a function's result is auto, cautofail3, a parameter's auto
# (no type known for it), cconstfail1 and cconstfail2, a write to a constexpr global (=) and local (++): stop, naming the function or the name (on every target, cxxauto.pl).
# cautofail4, auto under * pointer of a value that is no address: stops, naming the function (on every target, cxxauto2.pl).
# cweakbodyfail1 .. 5, a weak declaration with more than its type (parameters and code, code, an item, a weak function's
# parameters and code, code under thread local): stops, naming it (on every target, weakdecl.pl). clit128fail1, a number
# past 128 bits (riscv64, x86_64, aarch64), clit128fail2, one past 64 bits on arm, clit128fail3, one past 64 bits in a
# global's value at compile time (every target): each stops, naming it (numwide.pl). clibword, a word declared on a page
# given before the program (progs/clibwordwords.ff, as the shared page) gives way to the lazily read library
# progs/clibwordlib's definition of its name (libword.pl): it compiles and exits 81 on every target.
# cstructptrfail, a struct given where its parameter is a * pointer (tagof / (p / * pointer)): stops, naming the
# function and the struct (on every target, structptr.pl).
# copmissfail, an operator with nothing after it (1 / +), and carritemfail, a local array of structs declared from a
# struct's array field (t 17 / _0): stop, naming the function, and the item and its line (on every target; before,
# "ttpc: cannot compile: " and no more).
# ctwofoldfail, a name that is only a static of a folder the program includes (ctwofoldgeo's pick): stops,
# unknown name: pick (static in progs/ctwofoldgeo), the folder as the include names it, on every target (libfold.pl).
# cmanyargs3 and cmanyargs4, calls of 600 and 10000 arguments in layers (manyargs3.pl): their stack arguments past what a load off sp holds go through a base of their own (rvfar2.pl, a64far.pl, armfar.pl).
ctime: $(P)/cnow.celf $(P)/cct.celf $(P)/ctasm.celf $(P)/ctmix.celf $(P)/cmanytypes.ff $(P)/clookups.ff
	grep -qx compiling $(P)/cnow.lst
	grep -qx "asm at compile time" $(P)/ctasm.lst
	grep -qx "asm and C at compile time" $(P)/ctmix.lst
	! grep -aq compiling $(P)/cnow.celf
	! grep -aq other $(P)/cct.celf
	! $(QEMU) $(BOOT)/stage2 $(J) $(SHARED) progs/cnowfail.ff $(P)/cnowfail.celf 2> $(P)/cnowfail.err
	grep -q "compile time: no" $(P)/cnowfail.err
	! $(QEMU) $(BOOT)/stage2 $(J) $(SHARED) progs/creserved.ff $(P)/creserved.celf 2> $(P)/creserved.err
	grep -q "a reserved word: \* pointer" $(P)/creserved.err
	! $(QEMU) $(BOOT)/stage2 $(J) $(SHARED) progs/cmisplaced.ff $(P)/cmisplaced.celf 2> $(P)/cmisplaced.err
	grep -q "compile time goes only first in a function or a lambda: while" $(P)/cmisplaced.err
	! $(QEMU) $(BOOT)/stage2 $(J) $(SHARED) progs/cuntyped.ff $(P)/cuntyped.celf 2> $(P)/cuntyped.err
	grep -q "needs a type: n$$" $(P)/cuntyped.err
	! $(QEMU) $(BOOT)/stage2 $(J) $(SHARED) progs/citems.ff $(P)/citems.celf 2> $(P)/citems.err
	grep -q "several items need array: n$$" $(P)/citems.err
	! $(QEMU) $(BOOT)/stage2 $(J) $(SHARED) progs/cchartext.ff $(P)/cchartext.celf 2> $(P)/cchartext.err
	grep -q "text needs char \* pointer: oops$$" $(P)/cchartext.err
	! $(QEMU) $(BOOT)/stage2 $(J) $(SHARED) progs/ctypeout.ff $(P)/ctypeout.celf 2> $(P)/ctypeout.err
	grep -q "type goes only in compile time: type$$" $(P)/ctypeout.err
	! $(QEMU) $(BOOT)/stage2 $(J) $(SHARED) progs/cbelow.ff $(P)/cbelow.celf 2> $(P)/cbelow.err
	grep -q "used before it is declared: x$$" $(P)/cbelow.err
	! $(QEMU) $(BOOT)/stage2 $(J) $(SHARED) progs/cgfoldfail.ff $(P)/cgfoldfail.celf 2> $(P)/cgfoldfail.err
	grep -q "a global's item holds an address ttpc cannot work out in an expression: oops (progs/cgfoldfail.ff line 15)$$" $(P)/cgfoldfail.err
	for t in riscv64 $(TARGETS); do for p in cargfew:add cargmany:one; do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/$${p%:*}.ff $(P)/$${p%:*}.$$t.celf 2> $(P)/$${p%:*}.$$t.err || exit 1; \
	    grep -q "wrong number of arguments: $${p#*:} (in _start)$$" $(P)/$${p%:*}.$$t.err || exit 1; done; done
	for t in riscv64 $(TARGETS); do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cnoitems.ff $(P)/cnoitems.$$t.celf 2> $(P)/cnoitems.$$t.err || exit 1; \
	    grep -q "cannot compile: node, in _start (progs/cnoitems.ff line 19)$$" $(P)/cnoitems.$$t.err || exit 1; done
	for t in riscv64 $(TARGETS); do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cselfclfail.ff $(P)/cselfclfail.$$t.celf 2> $(P)/cselfclfail.$$t.err || exit 1; \
	    grep -q "only for a struct of scalar fields; write its items instead: num$$" $(P)/cselfclfail.$$t.err || exit 1; done
	for t in riscv64 $(TARGETS); do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/clitplacefail.ff $(P)/clitplacefail.$$t.celf 2> $(P)/clitplacefail.$$t.err || exit 1; \
	    grep -q "cannot compile: 1, in _start (progs/clitplacefail.ff line 26)$$" $(P)/clitplacefail.$$t.err || exit 1; done
	for t in riscv64 $(TARGETS); do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/csfnamefail.ff $(P)/csfnamefail.$$t.celf 2> $(P)/csfnamefail.$$t.err || exit 1; \
	    grep -q "no definition of the runtime function __addtf3$$" $(P)/csfnamefail.$$t.err || exit 1; done
	for t in riscv64 $(TARGETS); do for p in 1:nosuch1 2:nosuch2 3:nosuch3 4:nolabel4; do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/caddrnamefail$${p%:*}.ff $(P)/caddrnamefail$${p%:*}.$$t.celf 2> $(P)/caddrnamefail$${p%:*}.$$t.err || exit 1; \
	    grep -q "unknown name: $${p#*:}$$" $(P)/caddrnamefail$${p%:*}.$$t.err || exit 1; done; done
	for t in riscv64 $(TARGETS); do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/ccxopfail.ff $(P)/ccxopfail.$$t.celf 2> $(P)/ccxopfail.$$t.err || exit 1; \
	    grep -q "a complex value as an operand: C's complex + - \* / == != are csema's" $(P)/ccxopfail.$$t.err || exit 1; done
	! $(QEMU) $(BOOT)/stage2 $(J) --target x86_64 $(SHARED) progs/cavxfail.ff $(P)/cavxfail.x86_64.celf 2> $(P)/cavxfail.x86_64.err
	grep -q "the caller's avx mark and the callee's pass it differently (gcc's -mavx and its default): no direct call of sum8$$" $(P)/cavxfail.x86_64.err
	for t in riscv64 $(TARGETS); do for p in 1 2; do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cgitemcall$$p.ff $(P)/cgitemcall$$p.$$t.celf 2> $(P)/cgitemcall$$p.$$t.err || exit 1; \
	    grep -q "a global's item may not call a function of the program at compile time: g calls f$$" $(P)/cgitemcall$$p.$$t.err || exit 1; done; done
	for t in riscv64 $(TARGETS); do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cvapackfixfail.ff $(P)/cvapackfixfail.$$t.celf 2> $(P)/cvapackfixfail.$$t.err || exit 1; \
	    grep -q "va_arg_pack goes last in a call whose arguments before it are its function's own (as many, of the same kinds; none on the stack): sum9$$" $(P)/cvapackfixfail.$$t.err || exit 1; done
	for t in riscv64 $(TARGETS); do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cvapackfixfail2.ff $(P)/cvapackfixfail2.$$t.celf 2> $(P)/cvapackfixfail2.$$t.err || exit 1; \
	    grep -q "va_arg_pack goes last in a call whose arguments before it are its function's own (as many, of the same kinds; none on the stack): sum$$" $(P)/cvapackfixfail2.$$t.err || exit 1; done
	for t in riscv64 $(TARGETS); do for i in 1 2 3; do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/caggcopyfail$$i.ff $(P)/caggcopyfail$$i.$$t.celf 2> $(P)/caggcopyfail$$i.$$t.err || exit 1; \
	    grep -q "a struct of another type is no copy, nor an item of a scalar type: d: pb, the value pa$$" $(P)/caggcopyfail$$i.$$t.err || exit 1; done; done
	for t in riscv64 $(TARGETS); do for k in "1:u: vector" "2:s: S" "4:w: W"; do i=$${k%%:*}; \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cvecitemfail$$i.ff $(P)/cvecitemfail$$i.$$t.celf 2> $(P)/cvecitemfail$$i.$$t.err || exit 1; \
	    grep -q "a vector of another type is no copy, nor an item of a scalar type: $${k#*:}, the value vector$$" $(P)/cvecitemfail$$i.$$t.err || exit 1; done; done
	for t in riscv64 $(TARGETS); do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cvecitemfail3.ff $(P)/cvecitemfail3.$$t.celf 2> $(P)/cvecitemfail3.$$t.err || exit 1; \
	    grep -q "an operator of one vector is not done (- ~ + !)$$" $(P)/cvecitemfail3.$$t.err || exit 1; done
	for t in riscv64 x86_64 aarch64; do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cldctfail.ff $(P)/cldctfail.$$t.celf 2> $(P)/cldctfail.$$t.err || exit 1; \
	    grep -q "a long double of more than 8 bytes has no value worked out while compiling (a literal, or - and one, has): cast (progs/cldctfail.ff line 12)$$" $(P)/cldctfail.$$t.err || exit 1; done
	for t in riscv64 $(TARGETS); do for i in 1 2; do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/caliasofffail$$i.ff $(P)/caliasofffail$$i.$$t.celf 2> $(P)/caliasofffail$$i.$$t.err || exit 1; \
	    grep -q "alias / target / n needs target an array and n a multiple of its element's size, or n 0: bad$$i$$" $(P)/caliasofffail$$i.$$t.err || exit 1; done; done
	for t in riscv64 $(TARGETS); do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/callocaaddr.ff $(P)/callocaaddr.$$t.celf 2> $(P)/callocaaddr.$$t.err || exit 1; \
	    grep -q "alloca has no address, each call of it is compiled in place: alloca$$" $(P)/callocaaddr.$$t.err || exit 1; done
	for t in riscv64 $(TARGETS); do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cleafdot.ff $(P)/cleafdot.$$t.celf 2> $(P)/cleafdot.$$t.err || exit 1; \
	    grep -q "a leaf of C names no value (pc, a register of the host, a word with no body): \.$$" $(P)/cleafdot.$$t.err || exit 1; done
	for t in riscv64 $(TARGETS); do for i in 1 2; do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cselffail$$i.ff $(P)/cselffail$$i.$$t.celf 2> $(P)/cselffail$$i.$$t.err || exit 1; \
	    grep -q "a struct that holds itself (a field of its own type, at any depth), which has no size: \(node\|pa\)$$" $(P)/cselffail$$i.$$t.err || exit 1; done; done
	for t in riscv64 $(TARGETS); do for i in 1 2; do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cenumambfail$$i.ff $(P)/cenumambfail$$i.$$t.celf 2> $(P)/cenumambfail$$i.$$t.err || exit 1; \
	    grep -q "ambiguous: red in Color and Light: write Color::red$$" $(P)/cenumambfail$$i.$$t.err || exit 1; done; done
	for t in riscv64 $(TARGETS); do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cenumambfail3.ff $(P)/cenumambfail3.$$t.celf 2> $(P)/cenumambfail3.$$t.err || exit 1; \
	    grep -q "ambiguous: ST_B in u1 state and u3 state: write u1 state::ST_B$$" $(P)/cenumambfail3.$$t.err || exit 1; done
	for t in riscv64 $(TARGETS); do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cnestfail1.ff $(P)/cnestfail1.$$t.celf 2> $(P)/cnestfail1.$$t.err || exit 1; \
	    grep -q "ttpc: more than 255 children on the page with the nested types of S$$" $(P)/cnestfail1.$$t.err || exit 1; \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cnestfail2.ff $(P)/cnestfail2.$$t.celf 2> $(P)/cnestfail2.$$t.err || exit 1; \
	    grep -q "ttpc: a nested type's name with its struct's is over 255 bytes: Inner$$" $(P)/cnestfail2.$$t.err || exit 1; done
	for t in riscv64 $(TARGETS); do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cautofail1.ff $(P)/cautofail1.$$t.celf 2> $(P)/cautofail1.$$t.err || exit 1; \
	    grep -q "ttpc: auto takes its type from one value, in _start$$" $(P)/cautofail1.$$t.err || exit 1; \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cautofail2.ff $(P)/cautofail2.$$t.celf 2> $(P)/cautofail2.$$t.err || exit 1; \
	    grep -q "ttpc: returns of different types in a function whose result is auto: half$$" $(P)/cautofail2.$$t.err || exit 1; \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cautofail3.ff $(P)/cautofail3.$$t.celf 2> $(P)/cautofail3.$$t.err || exit 1; \
	    grep -q "ttpc: auto with no type known for it (a global's or a parameter's auto, or a function's result that no compiled return gives)$$" $(P)/cautofail3.$$t.err || exit 1; \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cautofail4.ff $(P)/cautofail4.$$t.celf 2> $(P)/cautofail4.$$t.err || exit 1; \
	    grep -q "ttpc: auto under \* pointer, & reference or && moved of a value that is no address of as many, in _start$$" $(P)/cautofail4.$$t.err || exit 1; \
	    for i in 1 2; do ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cconstfail$$i.ff $(P)/cconstfail$$i.$$t.celf 2> $(P)/cconstfail$$i.$$t.err || exit 1; done; \
	    grep -q "ttpc: a write to the constexpr N$$" $(P)/cconstfail1.$$t.err || exit 1; \
	    grep -q "ttpc: a write to the constexpr k$$" $(P)/cconstfail2.$$t.err || exit 1; done
	$(QEMU) $(BOOT)/stage2 -j0 --target x86_64 $(SHARED) progs/cjcfa.ff $(P)/cjcfa.j0.celf > $(P)/cjcfa.j0.lst
	for t in riscv64 $(TARGETS); do $(QEMU) $(BOOT)/stage2 -j0 --target $$t $(SHARED) progs/csecjvars.ff $(P)/csecjvars.j0.$$t.celf > $(P)/csecjvars.j0.$$t.lst || exit 1; done
	for t in riscv64 x86_64 aarch64; do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cleafpc.ff $(P)/cleafpc.$$t.celf 2> $(P)/cleafpc.$$t.err || exit 1; \
	    grep -q "a leaf of C names no value (pc, a register of the host, a word with no body): pc$$" $(P)/cleafpc.$$t.err || exit 1; done
	for t in riscv64 $(TARGETS); do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cstructptrfail.ff $(P)/cstructptrfail.$$t.celf 2> $(P)/cstructptrfail.$$t.err || exit 1; \
	    grep -q "a struct as the argument of a \* pointer parameter: tagof: big$$" $(P)/cstructptrfail.$$t.err || exit 1; done
	for t in riscv64 $(TARGETS); do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/copmissfail.ff $(P)/copmissfail.$$t.celf 2> $(P)/copmissfail.$$t.err || exit 1; \
	    grep -q "^ttpc: an operand is missing, in f$$" $(P)/copmissfail.$$t.err || exit 1; \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/carritemfail.ff $(P)/carritemfail.$$t.celf 2> $(P)/carritemfail.$$t.err || exit 1; \
	    grep -q "^ttpc: a struct or an array given a value of another type (an array: copy its bytes): t 17, in f (progs/carritemfail.ff line 43)$$" $(P)/carritemfail.$$t.err || exit 1; done
	for t in riscv64 $(TARGETS); do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/ctwofoldfail.ff $(P)/ctwofoldfail.$$t.celf 2> $(P)/ctwofoldfail.$$t.err || exit 1; \
	    grep -q "unknown name: pick (static in progs/ctwofoldgeo)$$" $(P)/ctwofoldfail.$$t.err || exit 1; done
	for t in riscv64 $(TARGETS); do for i in 1:twice 2:three 3:five 4:twice 5:seven; do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/cweakbodyfail$${i%%:*}.ff $(P)/cweakbodyfail.$$t.celf 2> $(P)/cweakbodyfail.$$t.err || exit 1; \
	    grep -q "a weak declaration is no definition: only its type goes with it: $${i#*:}$$" $(P)/cweakbodyfail.$$t.err || exit 1; done; done
	for t in riscv64 x86_64 aarch64; do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/clit128fail1.ff $(P)/clit128fail1.$$t.celf 2> $(P)/clit128fail1.$$t.err || exit 1; \
	    grep -q "a number past 128 bits: 0x100000000000000000000000000000000$$" $(P)/clit128fail1.$$t.err || exit 1; \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/clit128fail3.ff $(P)/clit128fail3.$$t.celf 2> $(P)/clit128fail3.$$t.err || exit 1; \
	    grep -q "no value of them at compile time: 0x10000000000000000$$" $(P)/clit128fail3.$$t.err || exit 1; done
	for p in 2 3; do \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target arm $(SHARED) progs/clit128fail$$p.ff $(P)/clit128fail$$p.arm.celf 2> $(P)/clit128fail$$p.arm.err || exit 1; \
	    grep -q "a number past 64 bits on arm: 0x10000000000000000$$" $(P)/clit128fail$$p.arm.err || exit 1; done
	for t in riscv64 $(TARGETS); do \
	    $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) progs/clibwordwords.ff progs/clibword.ff $(P)/clibword.$$t.celf > $(P)/clibword.$$t.lst || exit 1; \
	    s=0; case $$t in riscv64) $(QEMU) $(P)/clibword.$$t.celf;; *) qemu-$$t $(P)/clibword.$$t.celf;; esac || s=$$?; test $$s -eq 81 || { echo "ctime: clibword on $$t: exit $$s, not 81"; exit 1; }; done
	timeout 600 $(QEMU) $(BOOT)/stage2 $(J) $(SHARED) $(P)/cmanytypes.ff $(P)/cmanytypes.celf > $(P)/cmanytypes.lst
	$(QEMU) $(P)/cmanytypes.celf; test $$? -eq 42
	timeout 600 $(QEMU) $(BOOT)/stage2 $(J) $(SHARED) $(P)/clookups.ff $(P)/clookups.celf > $(P)/clookups.lst
	$(QEMU) $(P)/clookups.celf; test $$? -eq 49
	@echo "ctime: compile time runs and stays out of the program"

# fault 44's tree (gen/mkmanytypes.pl): 70000 struct types and a global of
# each, some 210000 labels and 70000 owners of find_label's index; ctime
# compiles it (an old ttpc ran on without end) and runs it (exit 42)
$(P)/cmanytypes.ff: gen/mkmanytypes.pl | $(P)
	perl gen/mkmanytypes.pl 70000 > $(P)/cmanytypes.ff.txt
	perl gen/fftext.pl ff $(P)/cmanytypes.ff.txt > $@
# fault 49's tree (gen/mklookups.pl): 20000 globals named past 32 bytes on
# layers and 1000 functions that read 20 each, every name enumconst's
# question of the page; ctime compiles it (52 s on qemu; an old ttpc's walks
# of the page took more than its timeout) and runs it (exit 49)
$(P)/clookups.ff: gen/mklookups.pl | $(P)
	perl gen/mklookups.pl 20000 1000 20 > $(P)/clookups.ff.txt
	perl gen/fftext.pl ff $(P)/clookups.ff.txt > $@

# fault 48: find_label's walk of the program page's groups, where the index
# can't answer, is pgroups (gen/patches/clfwalk.pl). A ttpc whose index takes
# nothing (IDX_PROBES 0 in ttpc.defs.ff: every owner is walked) makes
# progs/cfwalk.ff, whose code calls a function of a group of the program page
# and whose library asm loads a global of it, into the bytes stage2 makes;
# before the fix it stopped (unknown function: add2)
$(P)/cfwalk.defs.ff: ttpc.defs.ff | $(P)
	perl gen/fftext.pl txt ttpc.defs.ff | awk '{ if (n == 2 && /^      256$$/) $$0 = "      0"; print; n = n ? n + 1 : 0 } /^  IDX_PROBES:$$/ { n = 1 }' > $(P)/cfwalk.defs.ff.txt
	grep -A2 "^  IDX_PROBES:$$" $(P)/cfwalk.defs.ff.txt | tail -1 | grep -qx "      0"
	perl gen/fftext.pl ff $(P)/cfwalk.defs.ff.txt > $@
$(P)/cfwalk.ttpc: $(P)/cfwalk.defs.ff $(SHARED) $(TTPC_FF) $(BOOT)/stage2 | $(P)
	$(QEMU) $(BOOT)/stage2 $(J) --target riscv64 $(SHARED) $(P)/cfwalk.defs.ff $(TTPC_FF) $@ > $@.lst
cfwalk: $(P)/cfwalk.celf $(P)/cfwalk.ttpc
	$(QEMU) $(P)/cfwalk.ttpc $(J) $(SHARED) progs/cfwalk.ff $(P)/cfwalk.i0.celf > $(P)/cfwalk.i0.lst
	cmp $(P)/cfwalk.celf $(P)/cfwalk.i0.celf
	$(QEMU) $(P)/cfwalk.celf; test $$? -eq 42
	@echo "cfwalk: without its index ttpc finds the names of the program page's groups"

# Build files. progs/cws.ff is one, run as ttpc progs/cws.ff with nothing
# else on the command line, here from the build folder (its paths are from
# its own folder): it includes ../shared.ff and makes three workspaces,
# chello for riscv64 and for x86_64 and cexit with the name it gets without
# set output (next to cws.ff), each the bytes the command line makes.
# cwsdebug.ff makes chello twice, with set debug (as -g) and without; run
# with -g, both as -g (gsame); cwsopt.ff so with set optimise (as -O) and
# cfib, run with -O both as -O. cwsjobs.ff so with set jobs (as -j 4: the same bytes),
# run with -j3 both the same again. cinclude is chello including its shared page,
# --print prints a tree as stage0 does, and cwsnofile, cwsplace and cincludelate fail to compile
# with their message. cws.ff writes into ../../../build/compiler/progs, the
# default BUILD.
# gsame A B: the -g file A is B up to B's .debug_abbrev (past the ELF
# header: its program, symbols and their names; the line table names the
# trees by their paths, which differ in a build file)
gsame = n=$$(readelf -SW $(2) | sed -n 's/.* \.debug_abbrev  *PROGBITS  *[0-9a-f]* \([0-9a-f]*\) .*/\1/p'); test -n "$$n" && cmp -i 64 -n $$((0x$$n - 64)) $(1) $(2) && readelf -SW $(1) | grep -q ' \.debug_line '
cws: $(P)/chello.celf $(P)/x86_64/chello.celf $(P)/cexit.celf $(P)/cfib.celf
	rm -f progs/cexit
	cd $(P) && $(QEMU) $(abspath $(BOOT))/stage2 $(J) $(CURDIR)/progs/cws.ff > cws.lst
	mv progs/cexit $(P)/cws-cexit
	cmp $(P)/cws-riscv64 $(P)/chello.celf
	cmp $(P)/cws-x86_64 $(P)/x86_64/chello.celf
	cmp $(P)/cws-cexit $(P)/cexit.celf
	cd $(P) && $(QEMU) $(abspath $(BOOT))/stage2 $(J) $(CURDIR)/progs/cwsdebug.ff > cwsdebug.lst
	$(QEMU) $(BOOT)/stage2 $(J) -g $(SHARED) progs/chello.ff $(P)/chello.g > $(P)/chello.g.lst
	cmp $(P)/cwsdebug $(P)/chello.celf
	$(call gsame,$(P)/cwsdebug-g,$(P)/chello.g)
	rm $(P)/cwsdebug $(P)/cwsdebug-g
	cd $(P) && $(QEMU) $(abspath $(BOOT))/stage2 $(J) -g $(CURDIR)/progs/cwsdebug.ff > cwsdebug.lst
	$(call gsame,$(P)/cwsdebug,$(P)/chello.g)
	$(call gsame,$(P)/cwsdebug-g,$(P)/chello.g)
	cd $(P) && $(QEMU) $(abspath $(BOOT))/stage2 $(J) $(CURDIR)/progs/cwsopt.ff > cwsopt.lst
	$(QEMU) $(BOOT)/stage2 $(J) -O $(SHARED) progs/cfib.ff $(P)/cfib.O > $(P)/cfib.O.lst
	! cmp -s $(P)/cfib.O $(P)/cfib.celf
	cmp $(P)/cwsopt $(P)/cfib.celf
	cmp $(P)/cwsopt-O $(P)/cfib.O
	rm $(P)/cwsopt $(P)/cwsopt-O
	cd $(P) && $(QEMU) $(abspath $(BOOT))/stage2 $(J) -O $(CURDIR)/progs/cwsopt.ff > cwsopt.lst
	cmp $(P)/cwsopt $(P)/cfib.O
	cmp $(P)/cwsopt-O $(P)/cfib.O
	cd $(P) && $(QEMU) $(abspath $(BOOT))/stage2 $(CURDIR)/progs/cwsjobs.ff > cwsjobs.lst
	cmp $(P)/cwsjobs $(P)/cfib.celf
	cmp $(P)/cwsjobs-j $(P)/cfib.celf
	rm $(P)/cwsjobs $(P)/cwsjobs-j
	cd $(P) && $(QEMU) $(abspath $(BOOT))/stage2 -j3 $(CURDIR)/progs/cwsjobs.ff > cwsjobs.lst
	cmp $(P)/cwsjobs $(P)/cfib.celf
	cmp $(P)/cwsjobs-j $(P)/cfib.celf
	$(QEMU) $(BOOT)/stage2 $(J) progs/cinclude.ff $(P)/cinclude.celf > $(P)/cinclude.lst
	cmp $(P)/cinclude.celf $(P)/chello.celf
	$(QEMU) $(BOOT)/stage2 --print progs/chello.ff > $(P)/chello.print
	$(QEMU) $(BIN) progs/chello.ff | cmp - $(P)/chello.print
	! $(QEMU) $(BOOT)/stage2 $(J) progs/cwsnofile.ff 2> $(P)/cwsnofile.err
	grep -q "a workspace needs a file" $(P)/cwsnofile.err
	! $(QEMU) $(BOOT)/stage2 $(J) $(SHARED) progs/cwsplace.ff $(P)/cwsplace.celf 2> $(P)/cwsplace.err
	grep -q "cannot compile: set target" $(P)/cwsplace.err
	! $(QEMU) $(BOOT)/stage2 $(J) progs/cincludelate.ff $(P)/cincludelate.celf 2> $(P)/cincludelate.err
	grep -q "include goes first" $(P)/cincludelate.err
	@echo "cws: a build file runs its workspaces, include reads a tree"

# The other targets ttpc builds for (--target). Per target: its asm
# programs (progs/<target>/*.ff, program-only trees) must be byte-identical
# to their GNU twins (progs/<target>/*.s) after the ELF header, exit42 and
# hello must run, and every C program that is not riscv64 asm must do what
# its .expect says (progs/<name>.<target>.expect where the target differs),
# compile time still running on riscv64.
TARGETS := x86_64 aarch64 arm
CPORTABLE := cfixed cexit cfib cloop chello cexpr cstruct cnow cct cct2 cunroll celse casm casm2 cstring cscope cint cint64 cflow ctypes cself cunion cbits cinit ccalls cvarargs ctls clib cifunc cifuncaddr cifunclib cifuncbare ccomplit cincdec cparen cdot cgroups ccast caddrc cweak cifvalue cvapack cfloat cfloats cfloats32 cgnu cpath ccond clabels calloca caddrlit canon cloopsp cvamem cnullary clayers clayerslib clazy cpair cpaircall cpairmul cpairjmp cchar cfnaddr cvlasize carraylit calign cldlit cgroupdot casmalign ccomplex cbodylayers cgeneric csection cglobcast creach cldneg ctextitem cemptyitem cctor cnarrowret cenumtype ctlitstmt calignattr ccleanup ccleanupeh chexinf cvaptr cmanyargs cdeclcolon ccomplexq cdebug cline cldalign cglobroom cwidestmt clocalign32 cenumbits cempty cvlaglob cctemit canonlit cunionld carrayop clocaltype clibscope cprogroups cjitdata cenum ctsize cflexinit cenumtext cselfinit cpacked cgsizeof cenumchar cselfcl caggitem cstartparam casmaddr ctlslate cvalgroup cvecops casmlayers clocalpath ctextdef casmalignpage cfltinc cweakref clocalpathlib cvalpath caddrname casmdata ccasescope cldend ccharitem cdecay clocaltext cvalrec cmanytexts cbraces ccomplexlit cvoidcast cgtextoff cfcmpsig ccharsole cstructlazy cparamscope clocaltype2 ccmpdcvt cctldlit casmlib csetjmp cjitpair cvapackstk cvapackstkd cdeclzero cpwlocal cenumlit cvapackarm cfltcond caggcopy carrindex cabiscope czerosize caliasoff ctyshare calignlit ctlsalign ccondtext cemptytext csufitem cpplanscope clabellocal cweakobj ctextname clocalabel cgfold casmsave cindex cloopsp2 cptrdiff cdotidx ccharlit calloca2 cweakfn cincdead cptrdecl cszofwide cwidegate cdotcut cstructarg callocabase ctlitaddr cselfret cfnres cfnroom2 cfnfield conefield cltab cwidefield cglobsmall cwidesum cwideops cfnmention cwidelocal cfnpath cfnget cgcond cstexpr cmanyargs2 cmanyargs3 cmanyargs4 cmanyparams cctorlayer crodata clonglist clitpath calalign cinitarray clitnest cdotsect cemptyres csecjvars csecscan cfpconst cu32ops cownbasic cownnest cownfield cownchain cownloop cownrealloc cvecabi cavx cstack celfflags cgcastarith csizeofvar csecro cwidelib ci8text cfnlayers cfnvar chexlit64 cmethods cctors ctemps crefs covl copers cconv cimpl cabicls ccasts cdflt cstatic cenumty caccess cnested cauto cauto2 clitdec cbase cvirt cvdtor cvpure cenumdup cenumdup2 cmulti ctextleaf cfieldsum ctwofold ctwofold2 cfolds cfolds2 cjstate cvecitem cvecpair ccastsuf cctwide cfieldtext
# cgnu has bitfields of u64, which arm does not have yet (a pair as the unit).
CSKIP_arm := cgnu
# x86_64's long double is the x87's (gen/patches/x87.pl): the tests of
# binary128's bits have their x87 twins there (cldlitx87 ...)
CSKIP_x86_64 := cldlit cldneg chexinf ccomplex
# C tests of one target only, beside the portable ones
CONLY_aarch64 := ctlsa64 ci128 cf16 clit128 clazyrt
CONLY_x86_64 := cjcfa ci128 cf16 ctlsx64 cfsx64 cfsrun cvecx64 cldlitx87 cldnegx87 chexinfx87 ccomplexx87 clit128 clazyrt
CONLY_arm := ctlsarm cwgate cctldarm cthumbitem
# Every C test has its .expect, before anything is built: a name of CPROGS
# or CPORTABLE its progs/<name>.expect, of CONLY_<target> that or its
# progs/<name>.<target>.expect (else ctest and chello stop only after the
# bootstraps).
EXPECTLESS = $(foreach p,$(sort $(CPROGS) $(CPORTABLE)),$(if $(wildcard progs/$(p).expect),,$(p))) \
    $(foreach t,$(TARGETS),$(foreach p,$(CONLY_$(t)),$(if $(wildcard progs/$(p).$(t).expect progs/$(p).expect),,$(p)/$(t))))
expects:
	@m="$(strip $(EXPECTLESS))"; test -z "$$m" || { echo "expects: no .expect in progs for $$m"; exit 1; }; \
	echo "expects: every C test of CPROGS, CPORTABLE and CONLY_<target> has its .expect"
.PHONY: expects

# clazy includes the folder progs/clazylib (its index.ff and a file per
# page), which it reads lazily: never.ff, which it must not read, is no tree.
CLAZY := $(wildcard progs/clazylib/*.ff)
$(P)/clazy.celf $(TARGETS:%=$(P)/%/clazy.celf): $(CLAZY)
# clazyrt includes the folder progs/clazyrtlib, which it reads lazily: the
# program reaches u128 and i128, so the runtime functions ttpc calls for them
# (__udivti3, __floattidf) are read from it (rtlazy.pl); never.ff, which it
# must not read, is no tree.
CLAZYRT := $(wildcard progs/clazyrtlib/*.ff)
$(P)/clazyrt.celf $(TARGETS:%=$(P)/%/clazyrt.celf): $(CLAZYRT)
# ctwofold includes the folders progs/ctwofoldgeo and progs/ctwofoldimg, which
# define the same names: each folder's code sees its own point, unit,
# static twice and twice tally (a function's static, which twice's with
# names, the mark first); bump, with linkage in both, is ctwofoldgeo's
# (libfold.pl). ctwofold2 includes them too: pick, pick v and pick tab, static
# in ctwofoldgeo and with linkage in ctwofoldimg, are ctwofoldimg's for the
# program (a call, a read, an index, an address, a global's item), a static
# being found only from its own folder; ctwofoldfail, which includes only
# ctwofoldgeo, stops on pick, naming it and its folder (lazypick, libfind)
CTWOFOLD := $(wildcard progs/ctwofoldgeo/*.ff progs/ctwofoldimg/*.ff)
$(P)/ctwofold.celf $(TARGETS:%=$(P)/%/ctwofold.celf) $(P)/ctwofold2.celf $(TARGETS:%=$(P)/%/ctwofold2.celf): $(CTWOFOLD)
# cfolds includes progs/cfolda and progs/cfoldb, which have the same statics
# (impl, pick, tv, keep): each folder's ifunc (its static resolver pick, called
# by ifinit at the program's C _start), alias (of its static tv) and with (its
# static keep) get that folder's own, never the first include's (libfold.pl's
# dfold, cfas, as glibc's apply_irel's irelbody does: src/glibc's folds-check);
# cfolds2 includes them the other way round
CFOLDS := $(wildcard progs/cfolda/*.ff progs/cfoldb/*.ff)
$(P)/cfolds.celf $(TARGETS:%=$(P)/%/cfolds.celf) $(P)/cfolds2.celf $(TARGETS:%=$(P)/%/cfolds2.celf): $(CFOLDS)
# casmlayers includes progs/casmlayersdefs.ff and the folder
# progs/casmlayerslib (progs/mkasmlayers.pl writes them all)
CASMLAYERS := progs/casmlayersdefs.ff $(wildcard progs/casmlayerslib/*.ff)
$(P)/casmlayers.celf $(TARGETS:%=$(P)/%/casmlayers.celf): $(CASMLAYERS)
# cweakref includes progs/cweakrefdefs.ff and the folder progs/cweakreflib
CWEAKREF := progs/cweakrefdefs.ff $(wildcard progs/cweakreflib/*.ff)
$(P)/cweakref.celf $(TARGETS:%=$(P)/%/cweakref.celf): $(CWEAKREF)
# casmdata includes progs/casmdatadefs.ff and the folder progs/casmdatalib
# (progs/mkasmdata.pl writes them all)
CASMDATA := progs/casmdatadefs.ff $(wildcard progs/casmdatalib/*.ff)
$(P)/casmdata.celf $(TARGETS:%=$(P)/%/casmdata.celf): $(CASMDATA)
# cfcmpsig includes progs/cfcmpsigdefs.ff (progs/mkfcmpsig.pl writes both)
$(P)/cfcmpsig.celf $(TARGETS:%=$(P)/%/cfcmpsig.celf): progs/cfcmpsigdefs.ff
# auto free (gen/ffown.pl): cown* are ffown's output, its headers in, and
# include progs/cowndefs.ff (a malloc that counts, a free that counts and
# poisons, the words of auto free); cownchain progs/cownchaindefs.ff too
COWN := cownbasic cownnest cownfield cownchain cownloop cownrealloc
$(foreach p,$(COWN),$(P)/$(p).celf $(TARGETS:%=$(P)/%/$(p).celf)): progs/cowndefs.ff
$(P)/cownchain.celf $(TARGETS:%=$(P)/%/cownchain.celf): progs/cownchaindefs.ff
# own-check: ffown gives each cown* back as it is (they are its output, and
# a run on its own output changes nothing), and from ffown -u (the code
# without what ffown put in) the same again; ffown -c on progs/cownleak.ff
# (C's plain malloc and free, one fault a function, the last none) gives
# progs/cownleak.own. ttpc compiles cownbasic with no warning, and warns, and
# compiles, with a statement of basic1 changed (its header stale) and with
# no headers (ffown -u). ctest and ctest-<target> run cown*: a free counted
# for each malloc, none twice, the values right (a free too early poisons).
own-check: $(BOOT)/stage2 $(SHARED) $(COWN:%=progs/%.ff) progs/cowndefs.ff progs/cownchaindefs.ff progs/cownleak.ff progs/cownleak.own | $(BUILD)
	@set -e; d=$(BUILD)/own; mkdir -p $$d; cp progs/cowndefs.ff progs/cownchaindefs.ff $$d/; \
	for p in $(COWN); do \
	    perl gen/ffown.pl progs/$$p.ff $$d/$$p.ff 2> $$d/$$p.err; \
	    cmp -s $$d/$$p.ff progs/$$p.ff || { echo "own-check: ffown changes progs/$$p.ff"; exit 1; }; \
	    perl gen/ffown.pl -u progs/$$p.ff $$d/$$p.src.ff; perl gen/ffown.pl $$d/$$p.src.ff $$d/$$p.again.ff 2> /dev/null; \
	    cmp -s $$d/$$p.again.ff progs/$$p.ff || { echo "own-check: ffown of ffown -u of progs/$$p.ff is not it"; exit 1; }; \
	    echo "own-check: $$p: ffown gives it back, and from ffown -u"; \
	done; \
	perl gen/ffown.pl -c progs/cownleak.ff 2> $$d/cownleak.own; \
	cmp -s $$d/cownleak.own progs/cownleak.own || { echo "own-check: ffown -c progs/cownleak.ff is not progs/cownleak.own"; exit 1; }; \
	echo "own-check: ffown -c finds cownleak's faults"; \
	$(QEMU) $(BOOT)/stage2 --target riscv64 $(SHARED) progs/cownbasic.ff $$d/cownbasic.elf > /dev/null 2> $$d/fresh.err; \
	test ! -s $$d/fresh.err || { echo "own-check: ttpc warns on progs/cownbasic.ff:"; cat $$d/fresh.err; exit 1; }; \
	perl gen/fftext.pl txt progs/cownbasic.ff | awk 'f == 0 && /^basic1:$$/ { f = 1 } f == 1 && $$0 == "    15" { $$0 = "    14"; f = 2 } 1' > $$d/stale.ff.txt; \
	perl gen/fftext.pl ff $$d/stale.ff.txt > $$d/stale.ff; \
	$(QEMU) $(BOOT)/stage2 --target riscv64 $(SHARED) $$d/stale.ff $$d/stale.elf > /dev/null 2> $$d/stale.err; \
	echo "ttpc: the header of auto free is stale or has no of: (run ffown): basic1:" | cmp -s - $$d/stale.err || { echo "own-check: ttpc on a stale header:"; cat $$d/stale.err; exit 1; }; \
	$(QEMU) $(BOOT)/stage2 --target riscv64 $(SHARED) $$d/cownbasic.src.ff $$d/src.elf > /dev/null 2> $$d/src.err; \
	grep -qx "ttpc: a malloc with auto free in a list without the header of auto free (run ffown): basic1:" $$d/src.err || { echo "own-check: ttpc on no header:"; cat $$d/src.err; exit 1; }; \
	echo "own-check: ttpc drops the headers, and warns when one is stale or missing"
.PHONY: own-check
# own-glibc: ffown -c, auto free's checks for C from c2ff (use after free,
# double free, a leak, realloc's leak: warnings only, the user's choice 12a),
# over one target's glibc in ff, a page at a time with its types page
# (GLIBCFF=<a folder of glibc's pages, types.ff among them>, only read):
# each page's warnings in $(BUILD)/own-glibc/<page>.own, their counts by kind
# in $(BUILD)/own-glibc/summary.
own-glibc: | $(BUILD)
	@set -e; d=$(BUILD)/own-glibc; mkdir -p $$d; \
	test -n "$(GLIBCFF)" && test -f "$(GLIBCFF)/types.ff" || { echo "own-glibc: GLIBCFF=<a folder of glibc's pages in ff, types.ff among them>"; exit 1; }; \
	for t in $(GLIBCFF)/*.ff; do b=$$(basename $$t .ff); perl gen/ffown.pl -c -I $(GLIBCFF)/types.ff $$t 2> $$d/$$b.own; done; \
	for t in $(GLIBCFF)/*.ff; do cat $$d/$$(basename $$t .ff).own; done | perl -ne 'if (/: (\d+) functions, (\d+) blocks of malloc, (\d+) warnings(.*)/) { $$p++; $$f += $$1; $$b += $$2; $$w += $$3; my $$r = $$4; $$k{$$1} += $$2 while $$r =~ /; ([^;]+) (\d+)/g } END { print "own-glibc: $$p pages, $$f functions, $$b blocks of malloc, $$w warnings\n"; print "  $$_: $$k{$$_}\n" for sort keys %k }' > $$d/summary; \
	cat $$d/summary
.PHONY: own-glibc
# cwidelib includes progs/cwidelibdefs.ff, its library
$(P)/cwidelib.celf $(TARGETS:%=$(P)/%/cwidelib.celf): progs/cwidelibdefs.ff
# cfwalk includes progs/cfwalkdefs.ff, its library
$(P)/cfwalk.celf: progs/cfwalkdefs.ff
# cjstate includes progs/cjstatedefs.ff, its page
$(P)/cjstate.celf $(TARGETS:%=$(P)/%/cjstate.celf): progs/cjstatedefs.ff
# cfnlayers includes progs/cfnlayersdefs.ff, its library
$(P)/cfnlayers.celf $(TARGETS:%=$(P)/%/cfnlayers.celf): progs/cfnlayersdefs.ff

CROSS_x86_64 := x86_64-elf-
TASFLAGS_x86_64 := -mindex-reg
TLDS_x86_64 := ff64.ld
THDR_x86_64 := 120

CROSS_aarch64 := aarch64-none-elf-
TASFLAGS_aarch64 := -march=armv8.1-a
TLDS_aarch64 := ff64.ld
THDR_aarch64 := 120

CROSS_arm := arm-none-eabi-
TASFLAGS_arm :=
TLDS_arm := ff32.ld
THDR_arm := 84

define target
$(P)/$(1):
	mkdir -p $$@

$(P)/$(1)/%.elf: progs/$(1)/%.ff $(SHARED) $(BOOT)/stage2 | $(P)/$(1)
	$(QEMU) $(BOOT)/stage2 $(J) --target $(1) $(SHARED) $$< $$@ > $(P)/$(1)/$$*.lst

$(P)/$(1)/%.twin.bin: progs/$(1)/%.s $(TLDS_$(1)) | $(P)/$(1)
	$(CROSS_$(1))as $(TASFLAGS_$(1)) $$< -o $(P)/$(1)/$$*.twin.o
	$(CROSS_$(1))ld --no-relax --no-warn-rwx-segments -T $(TLDS_$(1)) $(P)/$(1)/$$*.twin.o -o $(P)/$(1)/$$*.twin
	$(CROSS_$(1))objcopy -O binary $(P)/$(1)/$$*.twin $$@

$(P)/$(1)/%.celf: progs/%.ff $(SHARED) $(BOOT)/stage2 | $(P)/$(1)
	$(QEMU) $(BOOT)/stage2 $(J) --target $(1) $(TTPCFLAGS) $(SHARED) $$< $$@ > $(P)/$(1)/$$*.lst

check-$(1): $(PROGS:%=$(P)/$(1)/%.elf) $(PROGS:%=$(P)/$(1)/%.twin.bin)
	@for p in $(PROGS); do \
	    tail -c +$$$$(($(THDR_$(1)) + 1)) $(P)/$(1)/$$$$p.elf | cmp - $(P)/$(1)/$$$$p.twin.bin || exit 1; \
	    echo "check-$(1): $$$$p: ttpc and GNU as agree"; \
	done
	qemu-$(1) $(P)/$(1)/exit42.elf; test $$$$? -eq 42
	qemu-$(1) $(P)/$(1)/hello.elf > $(P)/$(1)/hello.out
	printf 'hello, ff\nhello, ff\nhello, ff\n' | cmp - $(P)/$(1)/hello.out
	@echo "check-$(1): exit42 and hello run"

ctest-$(1): $(patsubst %,$(P)/$(1)/%.celf,$(filter-out $(CSKIP_$(1)),$(CPORTABLE)) $(CONLY_$(1)))
	@for p in $(filter-out $(CSKIP_$(1)),$(CPORTABLE)) $(CONLY_$(1)); do \
	    e=progs/$$$$p.$(1).expect; test -f $$$$e || e=progs/$$$$p.expect; \
	    tail -n +2 $$$$e > $(P)/$(1)/$$$$p.want; \
	    qemu-$(1) $(P)/$(1)/$$$$p.celf > $(P)/$(1)/$$$$p.out; s=$$$$?; \
	    want=$$$$(head -n 1 $$$$e | cut -d" " -f2); \
	    test $$$$s -eq $$$$want || { echo "ctest-$(1): $$$$p: exit status $$$$s, not $$$$want"; exit 1; }; \
	    cmp $(P)/$(1)/$$$$p.out $(P)/$(1)/$$$$p.want || { echo "ctest-$(1): $$$$p: wrong output"; exit 1; }; \
	    echo "ctest-$(1): $$$$p"; \
	done
	grep -qx compiling $(P)/$(1)/cnow.lst
	! grep -aq compiling $(P)/$(1)/cnow.celf

.PHONY: check-$(1) ctest-$(1)
endef
$(foreach t,$(TARGETS),$(eval $(call target,$(t))))

# -j: each ctest, for riscv64 and for every target, compiled with -j0 (one
# process that checks the second pass against the first's samples) and -j6
# (the second pass on six) is the bytes and listing of one process; cnow,
# cct, ctasm and ctmix run compile time in the first pass, which the
# second's shares then take up. By riscv64's stage2, whose compile
# time (the host's) ctasm needs.
ctest-j: $(CPROGS:%=$(P)/%.celf) $(foreach t,$(TARGETS),$(patsubst %,$(P)/$(t)/%.celf,$(filter-out $(CSKIP_$(t)),$(CPORTABLE)) $(CONLY_$(t)))) $(BOOT)/stage2
	@set -e; d=$(P)/j; mkdir -p $$d; \
	one() { for j in 0 6; do \
	    $(QEMU) $(BOOT)/stage2 -j$$j --target $$1 $(TTPCFLAGS) $(SHARED) progs/$$2.ff $$d/$$2.$$1.$$j > $$d/$$2.$$1.$$j.lst; \
	    cmp $$d/$$2.$$1.$$j $$3.celf; cmp $$d/$$2.$$1.$$j.lst $$3.lst; done; rm -f $$d/$$2.$$1.*; }; \
	for p in $(CPROGS); do one riscv64 $$p $(P)/$$p; done; \
	$(foreach t,$(TARGETS),for p in $(filter-out $(CSKIP_$(t)),$(CPORTABLE)) $(CONLY_$(t)); do one $(t) $$p $(P)/$(t)/$$p; done;) \
	echo "ctest-j: every ctest on riscv64 $(TARGETS), with -j0 and -j6 the bytes and listing of one process"

# the forms GNU as picks for glibc's asm (isa/x86_64gnu.pl): every one in
# progs/x86_64/gnu.ff (mkgnu.pl), byte for byte its GNU twin gnu.s
$(P)/x86_64/gnu.elf: progs/x86_64/gnu.ff $(SHARED) $(X86GNU) $(BOOT)/stage2 | $(P)/x86_64
	$(QEMU) $(BOOT)/stage2 $(J) --target x86_64 $(SHARED) $(X86GNU) $< $@ > $(P)/x86_64/gnu.lst
x86gnu: $(P)/x86_64/gnu.elf $(P)/x86_64/gnu.twin.bin
	tail -c +$$(($(THDR_x86_64) + 1)) $(P)/x86_64/gnu.elf | cmp - $(P)/x86_64/gnu.twin.bin
	@echo "x86gnu: ttpc and GNU as agree on every form of isa/x86_64gnu.pl (gnu.s)"
.PHONY: x86gnu

# The calls by each target's C ABI, against gcc (progs/abi/run.sh): gcc's
# functions of many shapes (by s2ff) and C translated by c2ff, built by
# ttpc into one program, call each other; every check must say ok: arm
# (the AAPCS, gen/patches/abi.pl), aarch64 (AAPCS64, abia64.pl),
# x86_64 (the SysV ABI, abix64.pl; natively, without qemu) and riscv64
# (lp64d, abirv.pl). progs/abi/avx.sh, x86_64's AVX code (avx.pl): gcc
# -mavx and ttpc's functions marked avx, natively (vectors of 32 bytes in
# ymm registers); avx512, gcc -mavx512f and the mark avx512: no CPU nor
# qemu here runs AVX-512, so ttpc's zmm instructions are checked instead.
ABI_TARGETS := arm aarch64 x86_64 riscv64
abi: $(BOOT)/stage2 $(SHARED)
	@for t in $(ABI_TARGETS); do TTPC="$(QEMU) $(BOOT)/stage2 $(J)" sh progs/abi/run.sh $$t $(P)/abi-$$t > $(P)/abi-$$t.log 2>&1 || { cat $(P)/abi-$$t.log; exit 1; }; tail -n 1 $(P)/abi-$$t.log; done
	@for m in avx avx512; do TTPC="$(QEMU) $(BOOT)/stage2 $(J)" sh progs/abi/avx.sh $$m $(P)/abi-$$m > $(P)/abi-$$m.log 2>&1 || { cat $(P)/abi-$$m.log; exit 1; }; tail -n 1 $(P)/abi-$$m.log; done

# -g (gen/patches/debug.pl, ehframe.pl): the section headers, symbols and
# frames of progs/cdebug.ff (and ctls, csection, cdatasep), as readelf,
# objdump, gdb and libgcc's unwinder read them (progs/debug/run.sh), and its
# line table (dwarfline.pl) as gdb's break, list and addr2line read it, on
# every target: gdb natively on x86_64, under qemu -g on the others.
DEBUG_TARGETS := riscv64 x86_64 aarch64 arm
debug: $(BOOT)/stage2 $(SHARED)
	@for t in $(DEBUG_TARGETS); do TTPC="$(QEMU) $(BOOT)/stage2 $(J)" sh progs/debug/run.sh $$t $(P)/debug-$$t > $(P)/debug-$$t.log 2>&1 || { cat $(P)/debug-$$t.log; exit 1; }; tail -n 1 $(P)/debug-$$t.log; done

# -O (gen/patches/opt.pl, the peephole): every C program of ctest and
# ctest-<target>, built with -O into progs-O, against the same .expect
# files; TTPCFLAGS are the flags of stage2 for the C programs.
TTPCFLAGS ?=
check-O:
	$(MAKE) --no-print-directory P=$(BUILD)/progs-O TTPCFLAGS=-O ctest $(TARGETS:%=ctest-%)
.PHONY: check-O

# -O's check of L (gen/patches/optlcheck.pl): optimm.pl's primitives of a
# constant leave L other than it was, so nothing may read L after them
# before it sets L. LCK/ttpc is ttpc.ff with the check (a copy, patched):
# every C program of check-O built by it with -O, on riscv64 and each
# target, must give stage2 -O's bytes, and none may stop with its message;
# progs/cOlcheck.ff, which reads t0 (L) after x + 5, must stop it.
# The copy checks X too (gen/patches/optxcheck.pl): optidx.pl's lea and
# load of an element leave X other than it was (k, the element's size), so
# nothing may read X after them before it sets X; progs/cOxcheck.ff, which
# reads r11 (X) after a[i] on x86_64, must stop it.
# (#pccache< checkol to #pccache> checkol: in the key of ports-check's step
# check-Ol, pccache.mk)
LCK := $(BUILD)/lcheck
#pccache< checkol
$(LCK)/ttpc: $(TTPC_FF) ttpc.defs.ff $(SHARED) gen/patches/optlcheck.pl gen/patches/optxcheck.pl gen/patchlib.pl $(BOOT)/stage2
	@mkdir -p $(LCK)
	perl gen/fftext.pl txt $(TTPC_FF) > $(LCK)/ttpc.ff.txt
	PATCHLIB=$(CURDIR)/gen/patchlib.pl perl gen/patches/optlcheck.pl $(LCK)/ttpc.ff.txt
	PATCHLIB=$(CURDIR)/gen/patchlib.pl perl gen/patches/optxcheck.pl $(LCK)/ttpc.ff.txt
	perl gen/fftext.pl ff $(LCK)/ttpc.ff.txt > $(LCK)/ttpc.ff
	$(QEMU) $(BOOT)/stage2 $(J) --target riscv64 $(SHARED) ttpc.defs.ff $(LCK)/ttpc.ff $@ > $@.lst
	chmod +x $@
check-Ol: $(LCK)/ttpc
	@d=$(LCK); one() { \
	    s1=0; $(QEMU) $(BOOT)/stage2 --target $$1 -O $(SHARED) progs/$$2.ff $$d/o.ttpc > /dev/null 2>&1 || s1=$$?; \
	    s2=0; $(QEMU) $$d/ttpc --target $$1 -O $(SHARED) progs/$$2.ff $$d/o.lck > /dev/null 2> $$d/o.err || s2=$$?; \
	    if grep -q "O check" $$d/o.err; then cat $$d/o.err; echo "check-Ol: $$2 on $$1: L read after a fused constant"; exit 1; fi; \
	    test $$s1 -eq $$s2 || { echo "check-Ol: $$2 on $$1: exit $$s2, stage2's $$s1"; exit 1; }; \
	    test $$s1 -ne 0 || cmp -s $$d/o.ttpc $$d/o.lck || { echo "check-Ol: $$2 on $$1: not stage2 -O's bytes"; exit 1; }; }; \
	$(QEMU) $$d/ttpc --target riscv64 -O $(SHARED) progs/cOlcheck.ff $$d/o.lck > /dev/null 2> $$d/o.err && { echo "check-Ol: progs/cOlcheck.ff did not stop the check"; exit 1; }; \
	grep -q "O check: .* in: _start" $$d/o.err || { cat $$d/o.err; echo "check-Ol: progs/cOlcheck.ff: not the check's message"; exit 1; }; \
	$(QEMU) $$d/ttpc --target x86_64 -O $(SHARED) progs/cOxcheck.ff $$d/o.lck > /dev/null 2> $$d/o.err && { echo "check-Ol: progs/cOxcheck.ff did not stop the check"; exit 1; }; \
	grep -q "O check: X read .* in: _start" $$d/o.err || { cat $$d/o.err; echo "check-Ol: progs/cOxcheck.ff: not the check's message"; exit 1; }; \
	for p in $(CPROGS); do one riscv64 $$p || exit 1; done; \
	$(foreach t,$(TARGETS),for p in $(filter-out $(CSKIP_$(t)),$(CPORTABLE)) $(CONLY_$(t)); do one $(t) $$p || exit 1; done;) \
	echo "check-Ol: every C program of check-O on riscv64 $(TARGETS): with -O no L read after a fused constant, no X after an element's lea or load, the bytes as stage2's"
.PHONY: check-Ol
#pccache> checkol

targets: $(TARGETS:%=check-%) $(TARGETS:%=ctest-%) x86gnu li32 range
	! $(QEMU) $(BOOT)/stage2 $(J) --target mips $(SHARED) progs/cexit.ff $(P)/mips.celf 2> $(P)/mips.err
	grep -q "compile time: mips is not a target" $(P)/mips.err
	@echo "targets: $(TARGETS) and riscv64"

# The bootstrap on the other hosts, without riscv64. hosts/<host>/ttpc.s is
# the seed there, a port of ttpc.s (with OUT_SIZE 1 MiB): it must agree
# with ttpc.s on everything ttpc.s does (seed-<host>). ttpc is written in
# RV64: mkhost (tools/mkhost.ff, as gen/mkhost.pl) makes its ops rv.op,
# which the host's rv64: group defines in the host's instructions, and
# mkwhole (tools/mkwhole.ff, as gen/mkwhole.pl) makes of that a whole tree
# in the language of the seed, of ttpc2 (the whole tree of ttpc.ff would no
# longer fit the seed's 1 MiB). The seed assembles it into ttpc2, which
# assembles itself into itself and ttpc3 (mkhost's too), which assembles
# itself into itself and ttpc into stage1; stage1 assembles ttpc
# into stage2: the same, and the same as what the riscv64
# chain makes with --target <host> (cross), two chains that share nothing
# but the source. Then stage2 builds the C programs for its own host, which
# must do what their .expect says. On the host itself all of it runs
# without qemu.
HOSTS := x86_64 aarch64 arm
RUN_x86_64 := $(if $(filter x86_64,$(ARCH)),,qemu-x86_64)
RUN_aarch64 := $(if $(filter aarch64 arm64,$(ARCH)),,qemu-aarch64)
RUN_arm := $(if $(filter armv7l armv8l,$(ARCH)),,qemu-arm)
# What this machine runs: a host natively or under its qemu; riscv64 the same.
# Without qemu only its own host is bootstrapped, and not compared with the
# riscv64 chain. The seed takes the cross binutils, or the host's own.
can = $(if $(RUN_$(1)),$(call have,$(RUN_$(1))),yes)
CAN_RISCV := $(if $(QEMU),$(call have,$(QEMU)),yes)
RUNNABLE := $(foreach h,$(HOSTS),$(if $(call can,$(h)),$(h)))
SEEDCROSS_x86_64 := $(call native_or,x86_64,x86_64-elf-)
SEEDCROSS_aarch64 := $(call native_or,aarch64,aarch64-none-elf-)
SEEDCROSS_arm := $(call native_or,armv7l,arm-none-eabi-)
SASFLAGS_x86_64 := -mx86-used-note=no
SASFLAGS_aarch64 :=
SASFLAGS_arm := -march=armv7-a
SLDFLAGS_x86_64 := -s -z noseparate-code
SLDFLAGS_aarch64 := -s -z noseparate-code -Ttext=0x4000b0
SLDFLAGS_arm := -s -T hosts/arm/ttpc.ld
# The hex seed (lane H): on the hosts of HEXHOSTS the chain builds the seed
# without binutils, from hosts/<host>/hex0, a binary of a few hundred bytes
# that is its commented text hex0.hex0 (make hex checks both): hex0 makes
# hex2 of hex2.hex0, hex2 makes M1 of M1.hex2, M1 and hex2 make asm of
# asm.M1, and asm assembles the readable seed ttpc.s into the seed.
# SEED=hex: hex2 makes the seed of ttpc.hex2 instead (the stepping stone);
# SEED=gnu: binutils' as and ld make it of ttpc.s, as on the other hosts.
# All three give the same bytes (make hex): on x86_64 as and ld without
# the GNU property note, the symbols (which name the object file) and the
# page of its own for the code, so that the cross and the native binutils
# agree.
# riscv64 (the bootstrap's own seed, $(BIN)) has them all too (its asm
# matches gas's compressed instructions and branch relaxation); its
# binutils' seed is as -mno-arch-attr (the attribute's string names the
# version of binutils) and ld --no-relax -s -z noseparate-code, so the
# cross and the native binutils agree too. On aarch64 ld -s -z noseparate-code
# -Ttext=0x4000b0: aarch64-none-elf's script (no SIZEOF_HEADERS) put .text a
# page after the headers, 74 KB of zeros; at 0x4000b0, after the headers
# (64 + 2 * 56 bytes) in the first page, it is the Linux script's layout,
# the native ld's, and both make the same 8960 bytes. On arm ld -s -T
# hosts/arm/ttpc.ld: arm-none-eabi's script adds two empty sections
# (.persistent, .noinit) and puts .text a page after the headers, the native
# Linux ld's may save a page by DATA_SEGMENT_ALIGN; with the script's layout
# (the Linux one's start, the data on the next page at the same offset) both
# make the same 7796 bytes. SEED=asm takes ttpc.hex2 on a host of HEXHOSTS
# without M1 and asm (not in ASMHOSTS).
SEED ?= asm
HEXHOSTS := x86_64 riscv64 aarch64 arm
ASMHOSTS := x86_64 riscv64 aarch64 arm
# the flat tools (M1.s, asm.s) as binutils makes them, for make hex:
# riscv64's RV64IM without relaxing, linked at 0 (gas keeps relocations
# even for a branch in its own section); aarch64's linked at 0 too (its
# adrp pairs: relocations); arm's at their BASE, 0x10000, where they run
# (their movw, movt pairs take absolute addresses)
SEEDCROSS_riscv64 := $(CROSS)
TOOLASFLAGS_x86_64 := $(SASFLAGS_x86_64)
TOOLASFLAGS_arm := $(SASFLAGS_arm)
TOOLTEXT_riscv64 := 0
TOOLTEXT_aarch64 := 0
TOOLTEXT_arm := 0x10000
TOOLASFLAGS_riscv64 := -march=rv64im -mabi=lp64 -mno-arch-attr -mno-relax
seedkind = $(if $(filter $(1),$(HEXHOSTS)),$(if $(filter asm,$(SEED)),$(if $(filter $(1),$(ASMHOSTS)),asm,hex),$(SEED)),gnu)
RUN_riscv64 := $(QEMU)
SEED_FF := ttpc1.ff $(PROGS:%=$(NL)/progs/riscv64/%.ff)

# the NL trees a host's chain makes with its own unlicense
NLHOST := $(SHARED) ttpc.defs.ff $(TTPC_FF)

# HOSTSAME (hostsame-<host>, in bootstraps): programs that each host's ttpc compiles (for riscv64
# and for itself) into the bytes the riscv64 chain's makes: the two-folder tests, which before F-34's fix of msg_stin ran
# only on the x86_64-hosted ttpc, while lzlib sat at an odd address on the fixed-width hosts.
HOSTSAME := cfolds cfolds2 ctwofold ctwofold2
define host

$(BUILD)/$(1):
	mkdir -p $$@

$(BUILD)/$(1)/seed.gnu: hosts/$(1)/ttpc.s $(wildcard hosts/$(1)/ttpc.ld) | $(BUILD)/$(1)
	$(SEEDCROSS_$(1))as $(SASFLAGS_$(1)) $$< -o $$@.o
	$(SEEDCROSS_$(1))ld -static $(SLDFLAGS_$(1)) -e _start $$@.o -o $$@

$(BUILD)/$(1)/seed: $(BUILD)/$(1)/seed.$(call seedkind,$(1))
	cp $$< $$@

# The links before the host's ttpc3 read committed copies (boot/<host>/,
# see NL above): its seed the whole tree of ttpc2 (whole.ff), its ttpc2
# ttpc2 and ttpc3 as mkhost makes them. The host's ttpc3 compiles ttp's
# mkhost (tools/old/, as its unlicense), which makes stage1's ttpc for the
# host ($(BUILD)/<host>/ttpc.ff, ttpc.defs.ff): no Perl in the chain.
$(BUILD)/$(1)/mkhost: $(OLDMK) tools/old/mkhost.ff boot/$(1)/shared1.ff $(BUILD)/$(1)/ttpc3
	$(RUN_$(1)) $(BUILD)/$(1)/ttpc3 --target $(1) boot/$(1)/shared1.ff $(OLDMK) tools/old/mkhost.ff $$@ > $$@.lst
	chmod +x $$@

# -k: the immediate forms of the host's rv.fits: (gen/patches/s5ia.pl), for stage1's ttpc only; nk/ is the same without -k,
# what gen/mkhost.pl makes (copies-check), and where no form takes an immediate (x86_64: rv.hot) the same tree.
$(BUILD)/$(1)/ttpc.ff: $(BUILD)/$(1)/nl/$(TTPC_FF) $(BUILD)/$(1)/nl/ttpc.defs.ff $(SHARED) $(BUILD)/$(1)/mkhost | $(BUILD)/$(1)
	$(RUN_$(1)) $(BUILD)/$(1)/mkhost -s $(SHARED) -k $(1) $(BUILD)/$(1) $(BUILD)/$(1)/nl/ttpc.defs.ff $(BUILD)/$(1)/nl/$(TTPC_FF)

$(BUILD)/$(1)/nk/ttpc.ff: $(BUILD)/$(1)/nl/$(TTPC_FF) $(BUILD)/$(1)/nl/ttpc.defs.ff $(SHARED) $(BUILD)/$(1)/mkhost | $(BUILD)/$(1)
	@mkdir -p $(BUILD)/$(1)/nk
	$(RUN_$(1)) $(BUILD)/$(1)/mkhost -s $(SHARED) $(1) $(BUILD)/$(1)/nk $(BUILD)/$(1)/nl/ttpc.defs.ff $(BUILD)/$(1)/nl/$(TTPC_FF)

$(BUILD)/$(1)/ttpc.defs.ff: $(BUILD)/$(1)/ttpc.ff

$(BUILD)/$(1)/ttpc2: boot/$(1)/whole.ff $(BUILD)/$(1)/seed
	$(RUN_$(1)) $(BUILD)/$(1)/seed $$< $$@ > $$@.lst

$(BUILD)/$(1)/ttpc2.self: $(BUILD)/$(1)/ttpc2 boot/$(1)/shared1.ff boot/$(1)/ttpc2.defs.ff boot/$(1)/ttpc2.ff
	$(RUN_$(1)) $$< --target $(1) boot/$(1)/shared1.ff boot/$(1)/ttpc2.defs.ff boot/$(1)/ttpc2.ff $$@ > $$@.lst

$(BUILD)/$(1)/ttpc3: $(BUILD)/$(1)/ttpc2 boot/$(1)/ttpc3.ff boot/$(1)/ttpc3.defs.ff boot/$(1)/shared1.ff
	$(RUN_$(1)) $$< --target $(1) boot/$(1)/shared1.ff boot/$(1)/ttpc3.defs.ff boot/$(1)/ttpc3.ff $$@ > $$@.lst

# the host's own unlicense, compiled by its ttpc3 (as the riscv64 chain's),
# and the trees it makes for its ttpc3.self and stage1
$(BUILD)/$(1)/unlicense: $(OLDLIB) tools/old/unlicense.ff boot/$(1)/shared1.ff $(BUILD)/$(1)/ttpc3
	$(RUN_$(1)) $(BUILD)/$(1)/ttpc3 --target $(1) boot/$(1)/shared1.ff $(OLDLIB) tools/old/unlicense.ff $$@ > $$@.lst
	chmod +x $$@

$(BUILD)/$(1)/nl/%.ff: %.ff $(BUILD)/$(1)/unlicense
	@mkdir -p $$(dir $$@)
	$(RUN_$(1)) $(BUILD)/$(1)/unlicense $$< > $$@.tmp && mv $$@.tmp $$@

$(BUILD)/$(1)/ttpc3.self: $(BUILD)/$(1)/ttpc3 $(BUILD)/$(1)/nl/$(SHARED)
	$(RUN_$(1)) $$< --target $(1) $(BUILD)/$(1)/nl/$(SHARED) boot/$(1)/ttpc3.defs.ff boot/$(1)/ttpc3.ff $$@ > $$@.lst

$(BUILD)/$(1)/stage1: $(BUILD)/$(1)/ttpc3 $(BUILD)/$(1)/ttpc.ff $(BUILD)/$(1)/nl/$(SHARED)
	$(RUN_$(1)) $$< --target $(1) $(BUILD)/$(1)/nl/$(SHARED) $(BUILD)/$(1)/ttpc.defs.ff $(BUILD)/$(1)/ttpc.ff $$@ > $$@.lst

$(BUILD)/$(1)/stage2: $(BUILD)/$(1)/stage1
	$(RUN_$(1)) $$< $(J) --target $(1) $(SHARED) $(BUILD)/$(1)/ttpc.defs.ff $(BUILD)/$(1)/ttpc.ff $$@ > $$@.lst

$(BUILD)/$(1)/cross: $(BOOT)/stage2 $(BUILD)/$(1)/ttpc.ff
	$(QEMU) $(BOOT)/stage2 $(J) --target $(1) $(SHARED) $(BUILD)/$(1)/ttpc.defs.ff $(BUILD)/$(1)/ttpc.ff $$@ > $$@.lst

$(BUILD)/$(1)/cross.g: $(BOOT)/stage2 $(BUILD)/$(1)/ttpc.ff
	$(QEMU) $(BOOT)/stage2 $(J) -g --target $(1) $(SHARED) $(BUILD)/$(1)/ttpc.defs.ff $(BUILD)/$(1)/ttpc.ff $$@ > $$@.lst

# The seed against ttpc.s: the same output, listing, errors and status.
seed-$(1): $(BUILD)/$(1)/seed $(BIN) $(SEED_FF) | $(BUILD)/$(1)
	@set -e; d=$(BUILD)/$(1)/seedcheck; mkdir -p $$$$d; \
	head -c 1000 $(NL)/progs/riscv64/exit42.ff > $$$$d/truncated.ff; \
	cat $(NL)/progs/riscv64/exit42.ff $(NL)/progs/riscv64/exit42.ff > $$$$d/trailing.ff; \
	run() { n=$$$$1; shift; \
	    s=0; $(QEMU) $(BIN) "$$$$@" $$$$d/$$$$n.out0 > $$$$d/$$$$n.1 2> $$$$d/$$$$n.2 || s=$$$$?; echo $$$$s > $$$$d/$$$$n.3; \
	    s=0; $(RUN_$(1)) $(BUILD)/$(1)/seed "$$$$@" $$$$d/$$$$n.out1 > $$$$d/$$$$n.4 2> $$$$d/$$$$n.5 || s=$$$$?; echo $$$$s > $$$$d/$$$$n.6; \
	    cmp $$$$d/$$$$n.1 $$$$d/$$$$n.4; cmp $$$$d/$$$$n.2 $$$$d/$$$$n.5; cmp $$$$d/$$$$n.3 $$$$d/$$$$n.6; \
	    if test -f $$$$d/$$$$n.out0; then cmp $$$$d/$$$$n.out0 $$$$d/$$$$n.out1; else test ! -f $$$$d/$$$$n.out1; fi; \
	    echo "seed-$(1): $$$$n: as ttpc.s"; }; \
	for f in $(SEED_FF); do run $$$$(basename $$$$f .ff) $$$$f; done; \
	pr() { n=$$$$1; shift; \
	    s=0; $(QEMU) $(BIN) "$$$$@" > $$$$d/$$$$n.1 2> $$$$d/$$$$n.2 || s=$$$$?; echo $$$$s > $$$$d/$$$$n.3; \
	    s=0; $(RUN_$(1)) $(BUILD)/$(1)/seed "$$$$@" > $$$$d/$$$$n.4 2> $$$$d/$$$$n.5 || s=$$$$?; echo $$$$s > $$$$d/$$$$n.6; \
	    cmp $$$$d/$$$$n.1 $$$$d/$$$$n.4; cmp $$$$d/$$$$n.2 $$$$d/$$$$n.5; cmp $$$$d/$$$$n.3 $$$$d/$$$$n.6; \
	    echo "seed-$(1): $$$$n: as ttpc.s"; }; \
	pr print-ttpc1 ttpc1.ff; pr print-hello $(NL)/progs/riscv64/hello.ff; pr toolarge $(SHARED); pr usage; \
	pr toomany a b c; pr missing $$$$d/none.ff; pr truncated $$$$d/truncated.ff; pr trailing $$$$d/trailing.ff

bootstrap-$(1): $(BUILD)/$(1)/ttpc2.self $(BUILD)/$(1)/ttpc3.self $(BUILD)/$(1)/stage2 $(if $(CAN_RISCV),$(BUILD)/$(1)/cross $(NLHOST:%=$(NL)/%))
	cmp $(BUILD)/$(1)/ttpc2 $(BUILD)/$(1)/ttpc2.self
	@echo "bootstrap-$(1): from its seed, ttpc2 assembles itself"
	cmp $(BUILD)/$(1)/ttpc3 $(BUILD)/$(1)/ttpc3.self
	@echo "bootstrap-$(1): from its seed, ttpc3 assembles itself"
	cmp $(BUILD)/$(1)/stage1 $(BUILD)/$(1)/stage2
	@echo "bootstrap-$(1): from its seed, stage1 == stage2"
	$(if $(CAN_RISCV),cmp $(BUILD)/$(1)/stage1 $(BUILD)/$(1)/cross,@echo "bootstrap-$(1): no $(QEMU) here, not compared with the riscv64 chain")
	$(if $(CAN_RISCV),@echo "bootstrap-$(1): == the riscv64 chain's ttpc for $(1)")
	$(if $(CAN_RISCV),@for f in $(NLHOST); do cmp $(BUILD)/$(1)/nl/$$$$f $(NL)/$$$$f || exit 1; done; echo "bootstrap-$(1): its unlicense makes the trees as the riscv64 chain's")

# The C programs, built by stage2 for its own host and run there.
# casm, casm2 and casmfail also for riscv64: compile time runs on the host,
# its asm is riscv64's.
chello-$(1): $(BUILD)/$(1)/stage2
	@set -e; d=$(BUILD)/$(1)/c; mkdir -p $$$$d; \
	for p in $(filter-out $(CSKIP_$(1)),$(CPORTABLE)); do \
	    e=progs/$$$$p.$(1).expect; test -f $$$$e || e=progs/$$$$p.expect; \
	    $(RUN_$(1)) $(BUILD)/$(1)/stage2 $(J) --target $(1) $(SHARED) progs/$$$$p.ff $$$$d/$$$$p > $$$$d/$$$$p.lst; \
	    tail -n +2 $$$$e > $$$$d/$$$$p.want; \
	    s=0; $(RUN_$(1)) $$$$d/$$$$p > $$$$d/$$$$p.out || s=$$$$?; \
	    want=$$$$(head -n 1 $$$$e | cut -d" " -f2); \
	    test $$$$s -eq $$$$want || { echo "chello-$(1): $$$$p: exit status $$$$s, not $$$$want"; exit 1; }; \
	    cmp $$$$d/$$$$p.out $$$$d/$$$$p.want; \
	    echo "chello-$(1): $$$$p"; \
	done; \
	grep -qx compiling $$$$d/cnow.lst; ! grep -aq compiling $$$$d/cnow
	$(if $(CAN_RISCV),@set -e; d=$(BUILD)/$(1)/c; for p in casm casm2 casmfail; do \
	    $(RUN_$(1)) $(BUILD)/$(1)/stage2 $(J) --target riscv64 $(SHARED) progs/$$$$p.ff $$$$d/$$$$p.riscv64 > $$$$d/$$$$p.riscv64.lst; \
	    s=0; $(QEMU) $$$$d/$$$$p.riscv64 || s=$$$$?; \
	    want=$$$$(head -n 1 progs/$$$$p.expect | cut -d" " -f2); \
	    test $$$$s -eq $$$$want || { echo "chello-$(1): $$$$p for riscv64: exit status $$$$s instead of $$$$want"; exit 1; }; \
	    echo "chello-$(1): $$$$p built on $(1) for riscv64"; \
	done)
	@echo "chello-$(1): the C programs, built on $(1) by its own ttpc, run"

hostsame-$(1): $(BUILD)/$(1)/stage2 $(BOOT)/stage2
	@set -e; d=$(BUILD)/$(1)/same; mkdir -p $$$$d; \
	for p in $(HOSTSAME); do for t in riscv64 $(1); do \
	    $(RUN_$(1)) $(BUILD)/$(1)/stage2 $(J) --target $$$$t $(SHARED) progs/$$$$p.ff $$$$d/$$$$p.$$$$t.on-$(1) > /dev/null; \
	    $(QEMU) $(BOOT)/stage2 $(J) --target $$$$t $(SHARED) progs/$$$$p.ff $$$$d/$$$$p.$$$$t.on-riscv64 > /dev/null; \
	    cmp $$$$d/$$$$p.$$$$t.on-$(1) $$$$d/$$$$p.$$$$t.on-riscv64 || { echo "hostsame-$(1): $$$$p for $$$$t: not the bytes of the riscv64 chain's ttpc"; exit 1; }; \
	    echo "hostsame-$(1): $$$$p for $$$$t, built on $(1), byte for byte as on riscv64"; \
	done; done

.PHONY: seed-$(1) bootstrap-$(1) chello-$(1) hostsame-$(1)
endef
$(foreach h,$(HOSTS),$(eval $(call host,$(h))))

# The hex seed of a host of HEXHOSTS: hex0 makes hex2, hex2 the seed of
# ttpc.hex2; on a host of ASMHOSTS (below) hex2 makes M1 of M1.hex2 (a
# macro assembler, as stage0-posix's), M1 the hex2 text of asm.M1 and hex2
# of it asm, the seed's assembler, and asm the seed of ttpc.s. hex-<host>
# checks hex0 and hex2 against their texts without comments (what a
# person can check by hand: the hex digits before each '#' or ';', as od
# prints the binary), that hex0 makes itself of hex0.hex0 and that the
# seed of ttpc.hex2 is the one binutils makes of ttpc.s; hexasm-<host>
# that M1 and asm are what binutils makes of their sources
# gen/hex/<host>/M1.s and asm.s (dev aids, which gen/mkhex.pl made M1.hex2
# and asm.M1 of) and that asm's seed is binutils' too.
define hexhost

$(BUILD)/$(1)/hex2: hosts/$(1)/hex0 hosts/$(1)/hex2.hex0 | $(BUILD)/$(1)
	$(RUN_$(1)) hosts/$(1)/hex0 < hosts/$(1)/hex2.hex0 > $$@.tmp
	chmod +x $$@.tmp
	mv $$@.tmp $$@

$(BUILD)/$(1)/seed.hex: $(BUILD)/$(1)/hex2 hosts/$(1)/ttpc.hex2
	$(RUN_$(1)) $(BUILD)/$(1)/hex2 < hosts/$(1)/ttpc.hex2 > $$@.tmp
	chmod +x $$@.tmp
	mv $$@.tmp $$@

hex-$(1): $(BUILD)/$(1)/hex2 $(BUILD)/$(1)/seed.hex $(BUILD)/$(1)/seed.gnu
	@set -e; d=$(BUILD)/$(1)/hex; mkdir -p $$$$d; \
	for f in hex0 hex2; do sed 's/[#;].*//' hosts/$(1)/$$$$f.hex0 | tr -cd 0-9A-Fa-f | tr A-F a-f > $$$$d/$$$$f.text; done; \
	od -An -v -tx1 hosts/$(1)/hex0 | tr -cd 0-9a-f | cmp - $$$$d/hex0.text; \
	echo "hex-$(1): hex0 ($$$$(wc -c < hosts/$(1)/hex0) bytes) is hex0.hex0 without its comments"; \
	$(RUN_$(1)) hosts/$(1)/hex0 < hosts/$(1)/hex0.hex0 > $$$$d/hex0.self; cmp $$$$d/hex0.self hosts/$(1)/hex0; \
	echo "hex-$(1): hex0 makes itself of hex0.hex0"; \
	od -An -v -tx1 $(BUILD)/$(1)/hex2 | tr -cd 0-9a-f | cmp - $$$$d/hex2.text; \
	echo "hex-$(1): hex2 ($$$$(wc -c < $(BUILD)/$(1)/hex2) bytes), made by hex0, is hex2.hex0 without its comments"; \
	cmp $(BUILD)/$(1)/seed.hex $(BUILD)/$(1)/seed.gnu; \
	echo "hex-$(1): hex2 makes of ttpc.hex2 ($$$$(wc -l < hosts/$(1)/ttpc.hex2) lines) the seed binutils makes of ttpc.s ($$$$(wc -c < $(BUILD)/$(1)/seed.gnu) bytes)"

.PHONY: hex-$(1)
endef
$(foreach h,$(HEXHOSTS),$(eval $(call hexhost,$(h))))

# M1 and asm on a host of ASMHOSTS (H5): hexasm-<host> checks them and
# their seed.
define asmhost

$(BUILD)/$(1)/M1: $(BUILD)/$(1)/hex2 hosts/$(1)/M1.hex2
	$(RUN_$(1)) $(BUILD)/$(1)/hex2 < hosts/$(1)/M1.hex2 > $$@.tmp
	chmod +x $$@.tmp
	mv $$@.tmp $$@

$(BUILD)/$(1)/asm: $(BUILD)/$(1)/M1 $(BUILD)/$(1)/hex2 hosts/$(1)/asm.M1
	$(RUN_$(1)) $(BUILD)/$(1)/M1 < hosts/$(1)/asm.M1 > $$@.hex2
	$(RUN_$(1)) $(BUILD)/$(1)/hex2 < $$@.hex2 > $$@.tmp
	chmod +x $$@.tmp
	mv $$@.tmp $$@

$(BUILD)/$(1)/seed.asm: $(BUILD)/$(1)/asm hosts/$(1)/ttpc.s
	$(RUN_$(1)) $(BUILD)/$(1)/asm < hosts/$(1)/ttpc.s > $$@.tmp
	chmod +x $$@.tmp
	mv $$@.tmp $$@

hexasm-$(1): hex-$(1) $(BUILD)/$(1)/M1 $(BUILD)/$(1)/asm $(BUILD)/$(1)/seed.asm $(BUILD)/$(1)/seed.gnu
	@set -e; d=$(BUILD)/$(1)/hex; mkdir -p $$$$d; \
	for f in M1 asm; do $(SEEDCROSS_$(1))as $(TOOLASFLAGS_$(1)) gen/hex/$(1)/$$$$f.s -o $$$$d/$$$$f.o; \
	$(if $(TOOLTEXT_$(1)),$(SEEDCROSS_$(1))ld -Ttext=$(TOOLTEXT_$(1)) -e 0 $$$$d/$$$$f.o -o $$$$d/$$$$f.e 2> /dev/null,cp $$$$d/$$$$f.o $$$$d/$$$$f.e); \
	$(SEEDCROSS_$(1))objcopy -O binary -j .text $$$$d/$$$$f.e $$$$d/$$$$f.gnu; cmp $(BUILD)/$(1)/$$$$f $$$$d/$$$$f.gnu; done; \
	echo "hex-$(1): M1 ($$$$(wc -c < $(BUILD)/$(1)/M1) bytes), made by hex2 of M1.hex2 ($$$$(wc -l < hosts/$(1)/M1.hex2) lines), is what binutils makes of gen/hex/$(1)/M1.s"; \
	echo "hex-$(1): asm ($$$$(wc -c < $(BUILD)/$(1)/asm) bytes), made by M1 and hex2 of asm.M1 ($$$$(wc -l < hosts/$(1)/asm.M1) lines), is what binutils makes of gen/hex/$(1)/asm.s"; \
	cmp $(BUILD)/$(1)/seed.asm $(BUILD)/$(1)/seed.gnu; \
	echo "hex-$(1): asm makes of ttpc.s ($$$$(wc -l < hosts/$(1)/ttpc.s) lines) that seed too"

.PHONY: hexasm-$(1)
endef
$(foreach h,$(ASMHOSTS),$(eval $(call asmhost,$(h))))

# riscv64's seed: as the other hosts', in $(BUILD)/riscv64; $(BIN) is it.
$(BUILD)/riscv64:
	mkdir -p $@

$(BUILD)/riscv64/seed.gnu: hosts/riscv64/ttpc.s | $(BUILD)/riscv64
	$(AS) $(ASFLAGS) $< -o $@.o
	$(LD) -static --no-relax -s -z noseparate-code -e _start $@.o -o $@

$(BIN): $(BUILD)/riscv64/seed.$(call seedkind,riscv64)
	cp $< $@

hex: $(foreach h,$(HEXHOSTS),$(if $(call can,$(h)),hex-$(h) $(if $(filter $(h),$(ASMHOSTS)),hexasm-$(h))))
	@echo "hex: $(foreach h,$(HEXHOSTS),$(if $(call can,$(h)),$(h)))"

# seeds needs ttpc.s to compare with; bootstraps is riscv64 (make bootstrap)
# and every other host this machine runs, from its own seed.
seeds: $(if $(CAN_RISCV),$(RUNNABLE:%=seed-%))
	@echo "seeds: $(if $(CAN_RISCV),$(RUNNABLE) agree with ttpc.s,no $(QEMU) here to run ttpc.s)"
bootstraps: $(if $(CAN_RISCV),bootstrap) $(RUNNABLE:%=bootstrap-%) $(RUNNABLE:%=chello-%) $(if $(CAN_RISCV),$(RUNNABLE:%=hostsame-%))
	@echo "bootstraps: $(strip $(if $(CAN_RISCV),riscv64) $(RUNNABLE))$(if $(filter-out $(RUNNABLE),$(HOSTS)),; not here (no qemu): $(filter-out $(RUNNABLE),$(HOSTS)))"

# ttp's own tools, in ff's C layer instead of Perl (tools/*.ff, compiled by
# stage2): the runtime (tools/rt.ff: raw Linux system calls, no libc, an
# allocator, buffered output), sha256 (tools/sha256.ff) and the ff tree
# (tools/fftree.ff: FF.pm's .ff and .ff.txt reader and writer, the Merkle
# hash), the C words of before (tools/words.ff: Words.pm's oldwords) and
# the host trees (tools/mk.ff: a map of names, FF.pm's frozen, kids and
# holder) and the files (tools/files.ff: errno as Perl's $!, -e, -s,
# canonpath, catfile, dirname, a run of bytes that grows) are library pages;
# each tool is a program with them: fftext as gen/fftext.pl, sha256sum as
# coreutils', unlicense, trim, frozen, mkhost, mkwhole, mkff, decls,
# licenses and insize as gen/unlicense.pl, trim.pl, frozen.pl, mkhost.pl,
# mkwhole.pl, mkff.pl, decls.pl, licenses.pl and insize.pl, ffmerge as
# gen/ffmerge.sh (git merge-file in a child process, each conversion in one).
# $(TL)/<target>/<tool> is one for that target, TOOLT the target this machine runs natively (riscv64 under
# qemu on another). The Perl versions stay, a second implementation:
# tools-check runs sha256sum on NIST's vectors (and Digest::SHA on more),
# fftext and fftext.pl both ways on every tree, unlicense and unlicense.pl on
# every tree (output, messages, status), trim and frozen as the bootstrap
# uses them, mkhost and mkwhole on every tree of the host chains, mkff on
# the shared page and a tree of pages, decls and licenses on what `make
# decls` and `make licenses` check and on trees that fail them, insize on
# the inputs of the links before ttpc3, ffmerge and ffmerge.sh on merges
# (clean, conflicts, a merged text that is not a tree, inputs that are not
# trees, an empty or missing base, the same tree on both sides: the files,
# messages and status), for each target here.
# Which link compiles each: stage2 all of them ($(TL)); ttpc3 unlicense too,
# from tools/old/ ($(BOOT)/unlicense, $(BUILD)/<host>/unlicense), for the
# trees of the chain after it, and a host's ttpc3 mkhost ($(BUILD)/<host>/
# mkhost), for its stage1's ttpc. trim, frozen and mkwhole, and mkhost for
# ttpc2 and ttpc3, make only the committed copies of the links before
# ttpc3 (boot/), so stage2's are enough; so is it for decls, licenses and
# insize, which check the trees after the build, and ffmerge (`make
# git-setup` keeps gen/ffmerge.sh as the driver: a fresh worktree has no
# stage2 yet).
# mkff (tools/mkff.ff, as gen/mkff.pl) makes the shared page: shared.ff.txt,
# a section per target, macros/<target>.ff.txt. A target's forms are an ff
# page (isa/<target>.ff, as isa/<target>.pl) that tools/isa.ff (gen/ISA.pm's
# builder) makes the section's groups of; MKFFLIB are those pages, all four
# targets'. `make refresh` runs it; tools-check runs mkff.pl too (with
# gen/ISA.pm and isa/<target>.pl, the second implementation) and compares.
# mkff runs after stage2 exists (it builds it): the chain reads the
# committed shared.ff and never makes it.
# The C parser (T3a, so that clang can go): tools/c.ff (CLIB: a lexer and a
# parser of GNU C as gcc -E leaves it, its parse tree an ff tree of its own,
# and a printer of such a tree as C), tools/cparse.ff and tools/cprint.ff.
# gen/cparsecheck.sh checks them: a unit parsed, printed and compiled by gcc
# must be the code of the .i itself; tools-check on src/glibc/progs' C on
# each target, src/glibc's cparse-check on every unit of a glibc build.
# The types and semantics of C (T3b): tools/csem.ff (CSLIB: the type of
# every declaration and expression, the conversions and implicit casts as
# clang's kinds, decay, lvalues, sizeof and alignof, struct and union layout
# per target ABI, integer constant expressions folded, initializers in their
# semantic form) on cparse's tree, and tools/csema.ff (the annotated tree, or
# with -d its lines). gen/csemacheck.sh checks it against clang: its JSON AST
# and record layouts (gen/clangsema.pl) line for line (gen/csemacmp.pl);
# tools-check on src/glibc/progs' and progs/abi's C (riscv64's semantics,
# each target's build the same lines), src/glibc's csema-check on every unit
# of each target's milestones. csema -l (T3c, same library): the C layer of
# what a unit's roots reach, gen/c2ff.pl's output; gen/clayercheck.sh and
# src/glibc's clayer-check compare the two unit by unit, byte for byte;
# tools-check: each target's build writes the same (the machine's build).
# The C preprocessor (T3, so that gcc -E can go): tools/cpp.ff and its
# _start, cpp-start.ff (on TOOLLIB and CLIB, c.ff's runtime cp_*: cpp's C finds
# its own tok, text, base first, as library C looks in its own group first), gcc 16's -E byte for byte from gcc's options and a file of the
# target's predefined macros (src/glibc/predef-<target>.txt); tools-check
# runs each target's build on progs/pp (made by gcc: its expected .i), and
# src/glibc's cpp-check on every unit of a glibc build against gcc's .i.
# src/glibc's mki.pl and src/libgcc's in ff (T4): tools/mki.ff and its
# _start, mki-start.ff (as cpp's, on TOOLLIB and CLIB), the same commands
# (--dry, --show) and files; tools-check runs each target's build and the
# Perl on progs/mki's logs, src/glibc's mki-crosscheck on all of glibc's
# and libgcc's objects.
# gen/s2ff.pl in ff (T4b): tools/s2ff.ff and its _start, s2ff-start.ff (as
# mki's), the same output, messages and status; src/glibc's s2ff-crosscheck
# runs both on every asm object of glibc and libgcc.
# gen/ffsplit.pl in ff (T6): tools/ffsplit.ff, a library tree as a folder a
# program includes lazily, the same files, messages and status; tools-check
# runs both on a tree of every case (layers both ways, pages of one name,
# an enum's and an asm function's names, a name of two files) and on trees
# that stop it, src/glibc's ffsplit-crosscheck on every milestone's tree.
# gen/headers.pl in ff (T6): tools/headers.ff and its _start, headers-start.ff
# (as s2ff's, its dev C tools/dev/hd on s2ff's lib.c and header.c), the same
# output, messages and status; tools-check runs both on a glibc source of
# its own (headers as it has them, ones it has not, a stub's, a missing
# one), src/glibc's headers-crosscheck on every round trip of a BUILD.
# gen/ff2c.pl in ff (T6): tools/ff2c.ff and its _start, ff2c-start.ff (its
# dev C tools/dev/f2c, on s2ff's lib.c and header.c; the tree fftree.ff's,
# its C words of before words.ff's, as the Perl's FF.pm and Words.pm), the
# same files, messages and status; tools-check runs both on progs/ff2c's
# trees (csema's of src/glibc's units, generic and textcount programs: whole,
# split, by pages; arm's), src/glibc's ff2c-crosscheck on the tree of every
# round trip of a BUILD.
# gen/ffown.pl in ff: tools/ffown.ff and its _start, ffown-start.ff (its dev
# C tools/dev/own, on s2ff's lib.c; the tree fftree.ff's), the same tree,
# messages and status; tools-check runs both on progs/cown* (ffown's output,
# -u, ffown of -u's, -c) and on trees it cannot read, own-glibc-tool on
# glibc's pages (as own-glibc).
# TOOLFLAGS: stage2 builds them with -O (the user's choice, 2026-10-24);
# ttpc3's from tools/old/ stay without (the frozen ttpc3 has no -O), and so
# do stage1 and stage2.
TOOLFLAGS := -O
TOOLLIB := tools/rt.ff tools/sha256.ff tools/fftree.ff tools/words.ff tools/mk.ff tools/files.ff
MKFFLIB := tools/isa.ff isa/riscv64.ff isa/x86_64.ff isa/aarch64.ff isa/arm.ff
CLIB := tools/c.ff
CSLIB := tools/csem.ff
TOOLS := fftext sha256sum unlicense trim frozen mkhost mkwhole mkff decls licenses insize ffmerge cparse cprint csema cpp mki s2ff ffsplit headers ff2c roundtrip tests ffown ffopt
TL := $(BUILD)/tools
RUN_riscv64 := $(QEMU)
TOOLT := $(or $(filter x86_64 riscv64,$(ARCH)),$(if $(filter aarch64 arm64,$(ARCH)),aarch64),$(if $(filter armv7l armv8l,$(ARCH)),arm),riscv64)
TOOLTARGETS := $(if $(CAN_RISCV),riscv64) $(RUNNABLE)
# own-glibc-tool: the same with tools/ffown.ff (this machine's target's
# build), each page's output held against own-glibc's (run it first).
own-glibc-tool: $(TL)/$(TOOLT)/ffown | $(BUILD)
	@set -e; d=$(BUILD)/own-glibc; test -f $$d/summary || { echo "own-glibc-tool: make own-glibc first"; exit 1; }; mkdir -p $$d/tool; \
	for t in $(GLIBCFF)/*.ff; do b=$$(basename $$t .ff); $(RUN_$(TOOLT)) $(TL)/$(TOOLT)/ffown -c -I $(GLIBCFF)/types.ff $$t 2> $$d/tool/$$b.own; \
	    cmp -s $$d/$$b.own $$d/tool/$$b.own || { echo "own-glibc-tool: tools/ffown.ff and ffown.pl differ on $$b"; exit 1; }; done; \
	echo "own-glibc-tool: tools/ffown.ff and ffown.pl agree on $$(ls $(GLIBCFF)/*.ff | wc -l) pages"
.PHONY: own-glibc-tool
SHAV := $(TL)/vectors
SHAVFILES := abc empty m448 m896 million $(foreach n,0 1 55 56 63 64 65 119 120 127 128 1000 65536 65537,r$(n))

# (#pccache< cpref to #pccache> cpref: in the key of tools-check-<t>, pccache.mk)
#pccache< cpref
# The C parser's inputs in tools-check: the C of src/glibc/progs and
# progs/abi, preprocessed by the host's gcc (CPCC); this machine's build of
# the tools (CT) makes the trees and the C that each target's must be.
CPCC ?= cc
CPSRC := $(wildcard ../glibc/progs/*.c progs/abi/*.c)
CPUNITS := $(addprefix $(TL)/cparse/in/,$(notdir $(CPSRC:.c=.i)))
CPREF := $(TL)/cparse/ref
vpath %.c ../glibc/progs progs/abi
$(TL)/cparse/in/%.i: %.c
	@mkdir -p $(dir $@)
	$(CPCC) -E $< -o $@
# (the list of the units, written only when it changes: a unit that comes
# after a result makes the refs again, though its .c may be older than them)
CPLIST := $(TL)/cparse/units.list
$(CPLIST): FORCE
	@mkdir -p $(dir $@); echo '$(CPUNITS)' | cmp -s - $@ || echo '$(CPUNITS)' > $@
FORCE:
.PHONY: FORCE
$(CPREF)/result: $(CPUNITS) $(CPLIST) $(TL)/$(TOOLT)/cparse $(TL)/$(TOOLT)/cprint gen/cparsecheck.sh
	sh gen/cparsecheck.sh -r "$(RUN_$(TOOLT))" $(TL)/$(TOOLT)/cparse $(TL)/$(TOOLT)/cprint $(CPCC) $(CPREF) $(CPUNITS) || { rm -f $@; exit 1; }
# csema on the same units against clang (riscv64's semantics; clang from
# nix develop): this machine's build first, every target's the same lines
CSREF := $(TL)/csema/ref
CSCLANG = $(C2FF_CLANG) -x c -include ../glibc/clang-prelude.h -Xclang -ast-dump=json -Xclang -fdump-record-layouts -fsyntax-only --target=riscv64-linux-gnu -std=gnu11 -fgnu89-inline -w
$(CSREF)/result: $(CPUNITS) $(CPLIST) $(TL)/$(TOOLT)/csema gen/csemacheck.sh gen/clangsema.pl gen/csemacmp.pl
	@test -n "$(C2FF_CLANG)" || { echo "csema's check needs clang: run it in nix develop"; exit 1; }
	KEEP=1 CLANG="$(CSCLANG)" sh gen/csemacheck.sh -r "$(RUN_$(TOOLT))" $(TL)/$(TOOLT)/csema $(CSREF) $(CPUNITS) || { rm -f $@; exit 1; }
#pccache> cpref

define tooltarget
$(TL)/$(1)/%: tools/%.ff $(TOOLLIB) $(SHARED) $(BOOT)/stage2
	@mkdir -p $$(dir $$@)
	$(QEMU) $(BOOT)/stage2 $(J) --target $(1) $(TOOLFLAGS) $(SHARED) $(TOOLLIB) $$< $$@ > $$@.lst
	chmod +x $$@

$(TL)/$(1)/mkff: tools/mkff.ff $(TOOLLIB) $(MKFFLIB) $(SHARED) $(BOOT)/stage2
	@mkdir -p $$(dir $$@)
	$(QEMU) $(BOOT)/stage2 $(J) --target $(1) $(TOOLFLAGS) $(SHARED) $(TOOLLIB) $(MKFFLIB) $$< $$@ > $$@.lst
	chmod +x $$@

$(TL)/$(1)/cparse $(TL)/$(1)/cprint: $(TL)/$(1)/%: tools/%.ff $(TOOLLIB) $(CLIB) $(SHARED) $(BOOT)/stage2
	@mkdir -p $$(dir $$@)
	$(QEMU) $(BOOT)/stage2 $(J) --target $(1) $(TOOLFLAGS) $(SHARED) $(TOOLLIB) $(CLIB) $$< $$@ > $$@.lst
	chmod +x $$@

$(TL)/$(1)/cpp: tools/cpp.ff tools/cpp-start.ff $(TOOLLIB) $(CLIB) $(SHARED) $(BOOT)/stage2
	@mkdir -p $$(dir $$@)
	$(QEMU) $(BOOT)/stage2 $(J) --target $(1) $(TOOLFLAGS) $(SHARED) $(TOOLLIB) $(CLIB) tools/cpp.ff tools/cpp-start.ff $$@ > $$@.lst
	chmod +x $$@

$(TL)/$(1)/mki: tools/mki.ff tools/mki-start.ff $(TOOLLIB) $(CLIB) $(SHARED) $(BOOT)/stage2
	@mkdir -p $$(dir $$@)
	$(QEMU) $(BOOT)/stage2 $(J) --target $(1) $(TOOLFLAGS) $(SHARED) $(TOOLLIB) $(CLIB) tools/mki.ff tools/mki-start.ff $$@ > $$@.lst
	chmod +x $$@

$(TL)/$(1)/s2ff: tools/s2ff.ff tools/s2ff-start.ff $(TOOLLIB) $(CLIB) $(SHARED) $(BOOT)/stage2
	@mkdir -p $$(dir $$@)
	$(QEMU) $(BOOT)/stage2 $(J) --target $(1) $(TOOLFLAGS) $(SHARED) $(TOOLLIB) $(CLIB) tools/s2ff.ff tools/s2ff-start.ff $$@ > $$@.lst
	chmod +x $$@

$(TL)/$(1)/headers: tools/headers.ff tools/headers-start.ff $(TOOLLIB) $(CLIB) $(SHARED) $(BOOT)/stage2
	@mkdir -p $$(dir $$@)
	$(QEMU) $(BOOT)/stage2 $(J) --target $(1) $(TOOLFLAGS) $(SHARED) $(TOOLLIB) $(CLIB) tools/headers.ff tools/headers-start.ff $$@ > $$@.lst
	chmod +x $$@

$(TL)/$(1)/ff2c: tools/ff2c.ff tools/ff2c-start.ff $(TOOLLIB) $(CLIB) $(SHARED) $(BOOT)/stage2
	@mkdir -p $$(dir $$@)
	$(QEMU) $(BOOT)/stage2 $(J) --target $(1) $(TOOLFLAGS) $(SHARED) $(TOOLLIB) $(CLIB) tools/ff2c.ff tools/ff2c-start.ff $$@ > $$@.lst
	chmod +x $$@

$(TL)/$(1)/ffown: tools/ffown.ff tools/ffown-start.ff $(TOOLLIB) $(CLIB) $(SHARED) $(BOOT)/stage2
	@mkdir -p $$(dir $$@)
	$(QEMU) $(BOOT)/stage2 $(J) --target $(1) $(TOOLFLAGS) $(SHARED) $(TOOLLIB) $(CLIB) tools/ffown.ff tools/ffown-start.ff $$@ > $$@.lst
	chmod +x $$@

$(TL)/$(1)/roundtrip: tools/roundtrip.ff tools/roundtrip-start.ff $(TOOLLIB) $(CLIB) $(SHARED) $(BOOT)/stage2
	@mkdir -p $$(dir $$@)
	$(QEMU) $(BOOT)/stage2 $(J) --target $(1) $(TOOLFLAGS) $(SHARED) $(TOOLLIB) $(CLIB) tools/roundtrip.ff tools/roundtrip-start.ff $$@ > $$@.lst
	chmod +x $$@

$(TL)/$(1)/tests: tools/tests.ff tools/tests-start.ff $(TOOLLIB) $(CLIB) $(SHARED) $(BOOT)/stage2
	@mkdir -p $$(dir $$@)
	$(QEMU) $(BOOT)/stage2 $(J) --target $(1) $(TOOLFLAGS) $(SHARED) $(TOOLLIB) $(CLIB) tools/tests.ff tools/tests-start.ff $$@ > $$@.lst
	chmod +x $$@

# ffopt (tools/dev/opt): the optimiser ttpc -O2 --optimiser PATH runs as a child (gen/patches/s5rec.pl); a host's own build
$(TL)/$(1)/ffopt: tools/ffopt.ff tools/ffopt-start.ff $(TOOLLIB) $(CLIB) $(SHARED) $(BOOT)/stage2
	@mkdir -p $$(dir $$@)
	$(QEMU) $(BOOT)/stage2 $(J) --target $(1) $(TOOLFLAGS) $(SHARED) $(TOOLLIB) $(CLIB) tools/ffopt.ff tools/ffopt-start.ff $$@ > $$@.lst
	chmod +x $$@

$(TL)/$(1)/csema: tools/csema-$(1).ff tools/csema.ff $(TOOLLIB) $(CLIB) $(CSLIB) $(SHARED) $(BOOT)/stage2
	@mkdir -p $$(dir $$@)
	$(QEMU) $(BOOT)/stage2 $(J) --target $(1) $(TOOLFLAGS) $(SHARED) $(TOOLLIB) $(CLIB) $(CSLIB) tools/csema.ff $$< $$@ > $$@.lst
	chmod +x $$@

# (the units themselves too: each is a secondary file (.SECONDARY), so one
# that is missing did not make the refs' result older than its .c, and
# cparsecheck then could not open it: a progs/*.c that came after a result)
tools-check-$(1): $(TOOLS:%=$(TL)/$(1)/%) $(SHAV)/want tools-refs $(CPUNITS)
	cd $(SHAV) && $(RUN_$(1)) $(abspath $(TL))/$(1)/sha256sum $(SHAVFILES) > ../$(1).sha
	cmp $(TL)/$(1).sha $(SHAV)/want
	@echo "tools-check-$(1): sha256 agrees with NIST's vectors and Digest::SHA"
	@for t in $(TREES); do \
	    perl gen/fftext.pl txt $$$$t > $(TL)/$(1).pl.txt && \
	    $(RUN_$(1)) $(TL)/$(1)/fftext txt $$$$t | cmp - $(TL)/$(1).pl.txt && \
	    $(RUN_$(1)) $(TL)/$(1)/fftext ff $(TL)/$(1).pl.txt | cmp - $$$$t || { echo "tools-check-$(1): fftext: $$$$t"; exit 1; }; \
	done
	@echo "tools-check-$(1): fftext and fftext.pl agree on $(words $(TREES)) trees, both ways"
	@for t in $(TREES); do \
	    s=0; perl gen/unlicense.pl $$$$t > $(TL)/$(1).pl.ff 2> $(TL)/$(1).pl.err || s=$$$$?; \
	    f=0; $(RUN_$(1)) $(TL)/$(1)/unlicense $$$$t > $(TL)/$(1).ul.ff 2> $(TL)/$(1).ul.err || f=$$$$?; \
	    test $$$$s = $$$$f && cmp -s $(TL)/$(1).pl.ff $(TL)/$(1).ul.ff && cmp -s $(TL)/$(1).pl.err $(TL)/$(1).ul.err || { echo "tools-check-$(1): unlicense: $$$$t"; exit 1; }; \
	done
	@echo "tools-check-$(1): unlicense and unlicense.pl agree on $(words $(TREES)) trees"
	@set -e; perl gen/unlicense.pl $(SHARED) > $(TL)/$(1).nl.ff; \
	for k in riscv64 "riscv64 x86_64" "riscv64 aarch64" "riscv64 arm"; do \
	    perl gen/trim.pl $(TL)/$(1).nl.ff $$$$k > $(TL)/$(1).pl.ff; \
	    $(RUN_$(1)) $(TL)/$(1)/trim $(TL)/$(1).nl.ff $$$$k | cmp - $(TL)/$(1).pl.ff; \
	    perl gen/frozen.pl $(TL)/$(1).pl.ff > $(TL)/$(1).fz.ff; \
	    $(RUN_$(1)) $(TL)/$(1)/frozen $(TL)/$(1).pl.ff | cmp - $(TL)/$(1).fz.ff; \
	done
	@echo "tools-check-$(1): trim and frozen agree with trim.pl and frozen.pl on the shared pages of the bootstrap"
	@set -e; d=$(TL)/$(1).mk; rm -rf $$$$d; mkdir -p $$$$d/nl; \
	for t in ttpc.defs.ff $(TTPC_FF); do perl gen/unlicense.pl $$$$t > $$$$d/nl/$$$$t; done; \
	for h in $(HOSTS); do \
	    mkdir -p $$$$d/$$$$h/pl $$$$d/$$$$h/ff; \
	    for s in "$(TTPC2_SRC)" "$(TTPC3_SRC)" "$$$$d/nl/ttpc.defs.ff $$$$d/nl/$(TTPC_FF)"; do \
	        perl gen/mkhost.pl $$$$h $$$$d/$$$$h/pl $$$$s; \
	        $(RUN_$(1)) $(TL)/$(1)/mkhost -s $(SHARED) $$$$h $$$$d/$$$$h/ff $$$$s; \
	        for f in $$$$s; do cmp $$$$d/$$$$h/pl/$$$$(basename $$$$f) $$$$d/$$$$h/ff/$$$$(basename $$$$f); done; \
	    done; \
	    perl gen/mkwhole.pl $$$$h $$$$d/$$$$h/pl/ttpc2.defs.ff $$$$d/$$$$h/pl/ttpc2.ff > $$$$d/$$$$h/whole.pl; \
	    $(RUN_$(1)) $(TL)/$(1)/mkwhole -s $(SHARED) $$$$h $$$$d/$$$$h/pl/ttpc2.defs.ff $$$$d/$$$$h/pl/ttpc2.ff | cmp - $$$$d/$$$$h/whole.pl; \
	done; \
	perl gen/mkwhole.pl riscv64 $(TTPC2_SRC) > $$$$d/whole.pl; \
	$(RUN_$(1)) $(TL)/$(1)/mkwhole -s $(SHARED) riscv64 $(TTPC2_SRC) | cmp - $$$$d/whole.pl; \
	for k in mkhost mkwhole; do \
	    s=0; perl gen/$$$$k.pl mips $$$$d ttpc2.ff > /dev/null 2> $$$$d/pl.err || s=$$$$?; \
	    f=0; $(RUN_$(1)) $(TL)/$(1)/$$$$k -s $(SHARED) mips $$$$d ttpc2.ff > /dev/null 2> $$$$d/ff.err || f=$$$$?; \
	    test $$$$s = $$$$f; cmp $$$$d/pl.err $$$$d/ff.err; \
	done
	@echo "tools-check-$(1): mkhost and mkwhole agree with mkhost.pl and mkwhole.pl on the trees of the host chains"
	@set -e; perl gen/mkff.pl > $(TL)/$(1).shared.pl; \
	$(RUN_$(1)) $(TL)/$(1)/mkff | cmp - $(TL)/$(1).shared.pl; \
	perl gen/mkff.pl gen/license.ff.txt macros/riscv64.ff.txt > $(TL)/$(1).shared.pl; \
	$(RUN_$(1)) $(TL)/$(1)/mkff gen/license.ff.txt macros/riscv64.ff.txt | cmp - $(TL)/$(1).shared.pl
	@echo "tools-check-$(1): mkff and mkff.pl make the same shared page (every section from isa/<target>.ff), and the same tree of pages"
	@set -e; d=$(TL)/$(1).dl; rm -rf $$$$d; mkdir -p $$$$d; \
	same() { k=$$$$1; shift; \
	    s=0; perl gen/$$$$k.pl "$$$$@" > $$$$d/pl.out 2> $$$$d/pl.err || s=$$$$?; \
	    f=0; $(RUN_$(1)) $(TL)/$(1)/$$$$k "$$$$@" > $$$$d/ff.out 2> $$$$d/ff.err || f=$$$$?; \
	    test $$$$s = $$$$f && cmp -s $$$$d/pl.out $$$$d/ff.out && cmp -s $$$$d/pl.err $$$$d/ff.err || { echo "tools-check-$(1): $$$$k $$$$*: $$$$s $$$$f"; exit 1; }; }; \
	awk '/^[^ ]/ { d = $$$$0 == "comment:" || $$$$0 == "+=:" || $$$$0 == "long:" } !d' shared.ff.txt > $$$$d/shared.ff.txt; \
	same decls shared.ff.txt $(TTPC_FF); same decls $$$$d/shared.ff.txt $(TTPC_FF); same decls shared.ff.txt $(SHARED); same decls $$$$d/none $(TTPC_FF); \
	printf 'license\n  MIT OR (ISC\n  a notice\nx:\n  license\n    Foo WITH Bar\n    n\n  y\n    license\n      MIT\nc:\n  f:\n    long\nt:\n  s:\n    struct\n' > $$$$d/a.ff.txt; \
	printf 'x:\n  long\nlicense\n  MIT WITH LLVM-exception\n  n\n    m\n' > $$$$d/b.ff.txt; \
	printf '# frozen\na.ff.txt  MIT\n./none.ff GPL-3.0-only\nb.ff.txt (MIT) AND\n' > $$$$d/sc; \
	printf 'license\n  GPL-3.0-or-whatever\n  a notice\n' > $$$$d/bad.ff.txt; \
	same licenses --sidecar LICENSES $(LICENSED); same licenses $$$$d/bad.ff.txt; \
	same licenses --pages $$$$d/a.ff.txt $$$$d/b.ff.txt; same licenses --fragment $$$$d/b.ff.txt; same licenses --sidecar $$$$d/sc $$$$d/a.ff.txt $$$$d/b.ff.txt; \
	same licenses --fragment ../glibc/builtins.ff.txt ../glibc/atomics.ff.txt; same licenses $$$$d/a.ff.txt $$$$d/none; same licenses --pages $(TTPC_FF)
	@echo "tools-check-$(1): decls and licenses agree with decls.pl and licenses.pl (output, messages, status) on the trees they check and on ones that fail"
	@set -e; d=$(TL)/$(1).dl; \
	same() { k=$$$$1; shift; \
	    s=0; perl gen/$$$$k.pl "$$$$@" > $$$$d/pl.out 2> $$$$d/pl.err || s=$$$$?; \
	    f=0; $(RUN_$(1)) $(TL)/$(1)/$$$$k "$$$$@" > $$$$d/ff.out 2> $$$$d/ff.err || f=$$$$?; \
	    test $$$$s = $$$$f && cmp -s $$$$d/pl.out $$$$d/ff.out && cmp -s $$$$d/pl.err $$$$d/ff.err || { echo "tools-check-$(1): $$$$k $$$$*: $$$$s $$$$f"; exit 1; }; }; \
	same insize ttpc1 boot/riscv64/shared.ff $(TTPC2_SRC); same insize ttpc2 boot/riscv64/shared1.ff $(TTPC3_SRC); \
	for h in $(HOSTS); do same insize ttpc2 boot/$$$$h/shared1.ff boot/$$$$h/ttpc3.defs.ff boot/$$$$h/ttpc3.ff; done; \
	same insize ttpc2 $(SHARED) $(SHARED); same insize ttpc2 $(SHARED) $$$$d/none
	@echo "tools-check-$(1): insize agrees with insize.pl on the links before ttpc3, on too much and on a file that is not there"
	@set -e; d=$(abspath $(TL))/$(1).fm; rm -rf $$$$d; mkdir -p $$$$d/in $$$$d/tmp; \
	ff() { perl gen/fftext.pl ff /dev/stdin > $$$$d/in/$$$$1; }; \
	printf 'a:\n  long\n  1\nb:\n  long\n  2\nc:\n  long\n  3\n' | ff base.ff; \
	printf 'a:\n  long\n  10\nb:\n  long\n  2\nc:\n  long\n  3\n' | ff o.ff; \
	printf 'a:\n  long\n  1\nb:\n  long\n  2\nc:\n  long\n  30\n' | ff t.ff; \
	printf 'a:\n  long\n  11\nb:\n  long\n  2\nc:\n  long\n  3\n' | ff t2.ff; \
	{ echo a; seq -f '  k%g' 254; } | ff b3.ff; { echo a; echo '  first'; seq -f '  k%g' 254; } | ff o3.ff; { echo a; seq -f '  k%g' 254; echo '  last'; } | ff t3.ff; \
	printf 'not a tree\n' > $$$$d/in/bad.ff; : > $$$$d/in/empty.ff; head -c 40 $$$$d/in/o.ff > $$$$d/in/cut.ff; \
	perl -Igen -MFF=node,write_ff -e 'binmode STDOUT; print write_ff(node("x", node("y")))' > $$$$d/in/root.ff; \
	same() { for w in sh ff; do \
	    rm -rf $$$$d/$$$$w; mkdir $$$$d/$$$$w; for f in "$$$$1" "$$$$2" "$$$$3"; do if test -e $$$$d/in/$$$$f; then cp $$$$d/in/$$$$f $$$$d/$$$$w/; fi; done; \
	    if test $$$$w = sh; then c="sh $(abspath gen/ffmerge.sh)"; else c="$(RUN_$(1)) $(abspath $(TL))/$(1)/ffmerge"; fi; \
	    s=0; (cd $$$$d/$$$$w && TMPDIR=$$$$d/tmp $$$$c "$$$$@" > out 2> err) || s=$$$$?; echo $$$$s > $$$$d/$$$$w/status; \
	    sed -i 's|/ffmerge\.[A-Za-z0-9]*/|/T/|g' $$$$d/$$$$w/err; done; \
	    diff -r $$$$d/sh $$$$d/ff > /dev/null && test -z "$$$$(ls $$$$d/tmp)" || { echo "tools-check-$(1): ffmerge $$$$*"; exit 1; }; }; \
	same base.ff o.ff t.ff; same base.ff o.ff t2.ff; same base.ff o.ff t2.ff sub/o.ff; same b3.ff o3.ff t3.ff; \
	same base.ff bad.ff t.ff; same bad.ff o.ff t.ff; same base.ff o.ff cut.ff; same base.ff root.ff t.ff; \
	same empty.ff o.ff t.ff; same none.ff o.ff t.ff; same empty.ff o.ff t2.ff; same base.ff o.ff o.ff; same o.ff o.ff o.ff; same base.ff none.ff t.ff
	@echo "tools-check-$(1): ffmerge agrees with ffmerge.sh on clean merges, conflicts, a merged text that is not a tree, inputs that are not trees, an empty or missing base and the same tree on both sides"
	sh gen/cparsecheck.sh -r "$(RUN_$(1))" -w $(CPREF) $(TL)/$(1)/cparse $(TL)/$(1)/cprint $(CPCC) $(TL)/cparse/$(1) $(CPUNITS)
	CLANG="$(CSCLANG)" sh gen/csemacheck.sh -r "$(RUN_$(1))" -w $(CSREF) $(TL)/$(1)/csema $(TL)/csema/$(1) $(CPUNITS)
	@for u in $(CPUNITS); do b=$$$$(basename $$$$u .i); for w in $(1) $(TOOLT); do s=0; r="$$$$(test $$$$w = $(1) && echo '$(RUN_$(1))' || echo '$(RUN_$(TOOLT))')"; \
	    $$$$r $(TL)/$$$$w/csema -l -s ../glibc -S shared.ff $$$$u main > $(TL)/csema/$(1)/$$$$b.l.$$$$w 2>&1 || s=$$$$?; echo "exit $$$$s" >> $(TL)/csema/$(1)/$$$$b.l.$$$$w; done; \
	    cmp $(TL)/csema/$(1)/$$$$b.l.$(1) $(TL)/csema/$(1)/$$$$b.l.$(TOOLT) || { echo "tools-check-$(1): csema -l on $$$$u: not this machine's build's"; exit 1; }; done
	@echo "tools-check-$(1): csema -l writes this machine's build's C layer on $(words $(CPUNITS)) units"
	$(RUN_$(1)) $(TL)/$(1)/cpp $$(PPTEST) -o $(TL)/$(1).pp.i
	cmp $(TL)/$(1).pp.i progs/pp/main.i
	$(RUN_$(1)) $(TL)/$(1)/cpp $$(PPTF) -o $(TL)/$(1).tf.i
	cmp $(TL)/$(1).tf.i progs/pp/tf.i
	$(RUN_$(1)) $(TL)/$(1)/cpp $$(PPTF) $$(PPKEY) -o $(TL)/$(1).tf-gnu11.i
	cmp $(TL)/$(1).tf-gnu11.i progs/pp/tf-gnu11.i
	$(RUN_$(1)) $(TL)/$(1)/cpp --isa-pragma $$(PPISA) -mavx progs/pp/isa.c -o $(TL)/$(1).isa.i
	sed -n 4p $(TL)/$(1).isa.i | grep -qx '#pragma GCC target ("avx")'
	$(RUN_$(1)) $(TL)/$(1)/cpp --isa-pragma $$(PPISA) -mfma -mavx2 progs/pp/isa.c -o $(TL)/$(1).isa2.i
	sed -n 4p $(TL)/$(1).isa2.i | grep -qx '#pragma GCC target ("avx2")'
	$(RUN_$(1)) $(TL)/$(1)/cpp $$(PPISA) -mavx progs/pp/isa.c -o $(TL)/$(1).noisa.i
	test -z "$$$$(grep pragma $(TL)/$(1).noisa.i)"
	$(RUN_$(1)) $(TL)/$(1)/csema -l -t x86_64 -s ../glibc -S shared.ff progs/csavx.i plain inavx attr512 proto noavx withfma after > $(TL)/$(1).csavx.txt
	perl gen/csavx.pl $(TL)/$(1).csavx.txt
	@echo "tools-check-$(1): cpp --isa-pragma writes -mavx's and -mavx2's #pragma GCC target first; csema marks avx and avx512 code"
	$(RUN_$(1)) $(TL)/$(1)/csema -l -t x86_64 -s ../glibc -S shared.ff progs/cstdshare1.i progs/cstdshare2.i -- get1 get2 > $(TL)/$(1).cstdshare.txt
	grep -qx '      get progs/cstdshare2.i' $(TL)/$(1).cstdshare.txt
	grep -qx '      impl progs/cstdshare2.i' $(TL)/$(1).cstdshare.txt
	@echo "tools-check-$(1): csema -l shares a static function's text only where its typedefs name the same records (F-26)"
	@echo "tools-check-$(1): cpp writes what gcc -E writes of progs/pp"
	@for m in --dry --show "--show --cpp CPP --predef PRE --out o"; do \
	    perl ../glibc/mki.pl $$$$m progs/mki/obj progs/mki/src $$(MKITEST)> $(TL)/$(1).mki.p 2> $(TL)/$(1).mki.pe; echo "exit $$$$?" >> $(TL)/$(1).mki.pe; \
	    $(RUN_$(1)) $(TL)/$(1)/mki $$$$m progs/mki/obj progs/mki/src $$(MKITEST)> $(TL)/$(1).mki.f 2> $(TL)/$(1).mki.fe; echo "exit $$$$?" >> $(TL)/$(1).mki.fe; \
	    cmp $(TL)/$(1).mki.p $(TL)/$(1).mki.f && cmp $(TL)/$(1).mki.pe $(TL)/$(1).mki.fe || { echo "tools-check-$(1): mki $$$$m is not mki.pl's"; exit 1; }; \
	    perl ../libgcc/mki.pl $$$$m progs/mki/lgcc OUT $$(MKILTEST)> $(TL)/$(1).mki.p 2> $(TL)/$(1).mki.pe; echo "exit $$$$?" >> $(TL)/$(1).mki.pe; \
	    $(RUN_$(1)) $(TL)/$(1)/mki --libgcc $$$$m progs/mki/lgcc OUT $$(MKILTEST)> $(TL)/$(1).mki.f 2> $(TL)/$(1).mki.fe; echo "exit $$$$?" >> $(TL)/$(1).mki.fe; \
	    cmp $(TL)/$(1).mki.p $(TL)/$(1).mki.f && cmp $(TL)/$(1).mki.pe $(TL)/$(1).mki.fe || { echo "tools-check-$(1): mki --libgcc $$$$m is not ../libgcc/mki.pl's"; exit 1; }; \
	done
	@echo "tools-check-$(1): mki and mki --libgcc say what mki.pl and ../libgcc/mki.pl say of progs/mki's logs (--dry, --show, --cpp)"
	@set -e; for t in riscv64 aarch64 arm x86_64; do \
	    tb=; case $$$$t in aarch64) pl=s2ff-aarch64.pl; ss=.Ls ;; arm) pl=s2ff-arm.pl; ss=.s; tb="--tables isa/arm.dec.ff" ;; \
	        x86_64) pl=s2ff.pl; ss=.s; tb="--tables isa/x86_64.dec.ff --gnu $(X86GNU)" ;; *) pl=s2ff.pl; ss=.s ;; esac; \
	    sh ../glibc/s2ffcheck.sh -x -t $$$$t -p "perl gen/$$$$pl" -f "$(RUN_$(1)) $(TL)/$(1)/s2ff --target $$$$t --shared shared.ff $$$$tb" \
	        -o $(TL)/$(1).s2ff/$$$$t -s $$$$ss -z "__rseq_size __rseq_offset" -l "$$$$(test $$$$t = arm && echo memcpy)" \
	        $$$$(ls progs/s2ff/$$$$t/*.dump | sed 's/\.dump$$$$//') > $(TL)/$(1).s2ff.$$$$t.log || { cat $(TL)/$(1).s2ff.$$$$t.log; exit 1; }; done
	@echo "tools-check-$(1): s2ff says what gen/s2ff.pl, s2ff-aarch64.pl and s2ff-arm.pl say of progs/s2ff's asm (each target's, every way the build runs them, and runs that stop)"
	@set -e; d=$(abspath $(TL))/$(1).fs; rm -rf $$$$d; mkdir -p $$$$d/in; \
	{ printf 'license\n  MIT\n  a notice\ncomment\n  first\nt a:\n  f:\n    long\n  e:\n    enum\n    x:\n    items\n      y:\n      0:\n  0:\n    g:\n      long\n    0:\n      g2:\n        long\n'; \
	  printf 'comment\n  before a 2\ncomment\n  and more\nt a 2:\n  h:\n    long\n  f:\n    int\nt b 3:\n  s:\n    asm\n    s:\n    .L1:\n    t2:\n    t3\nt c/d e:\n  f:\n    long\n'; \
	  seq -f '  k%g:' 300; printf 'x:\n  q:\n    long\nt:\n  r:\n    long\nlicense\n  GPL-3.0-only\n'; } > $$$$d/in/lib.ff.txt; \
	printf 't a:\n  f:\n    long\ncomment\n  x\n' > $$$$d/in/late.ff.txt; printf 'foo\n' > $$$$d/in/notpage.ff.txt; printf 't a b:\n  x:\nt a/b:\n  y:\n' > $$$$d/in/two.ff.txt; \
	printf 't x:\n  a:\nt index:\n  b:\n' > $$$$d/in/index.ff.txt; printf 't index:\n  b:\n' > $$$$d/in/index1.ff.txt; printf 'a:\n    x\n' > $$$$d/in/bad.ff.txt; \
	printf 'x 2:\n  a:\nx:\n  b:\nx 2:\n  c:\n' > $$$$d/in/num.ff.txt; printf 'comment\n  c\nlicense\n  MIT\n' > $$$$d/in/nopage.ff.txt; \
	same() { for w in pl ff; do rm -rf $$$$d/$$$$w; mkdir $$$$d/$$$$w; \
	    if test $$$$w = pl; then c="perl $(abspath gen/ffsplit.pl)"; else c="$(RUN_$(1)) $(abspath $(TL))/$(1)/ffsplit"; fi; \
	    s=0; (cd $$$$d/$$$$w && $$$$c "$$$$@" > out 2> err) || s=$$$$?; echo $$$$s > $$$$d/$$$$w/status; done; \
	    diff -r $$$$d/pl $$$$d/ff > /dev/null || { echo "tools-check-$(1): ffsplit $$$$*"; exit 1; }; }; \
	for t in lib late notpage two index index1 bad num nopage none; do same $$$$d/in/$$$$t.ff.txt o; done; \
	same $$$$d/in/lib.ff.txt .; same $$$$d/in/lib.ff.txt $$$$d/in/lib.ff.txt/sub
	@echo "tools-check-$(1): ffsplit agrees with ffsplit.pl (files, messages, status) on a tree of every case, on trees that stop it and on folders it cannot make"
	@set -e; d=$(abspath $(TL))/$(1).hd; rm -rf $$$$d; mkdir -p $$$$d/in/src $$$$d/in/obj; i=$$$$d/in; \
	printf '/* Copyright (C) 2026 Free Software Foundation, Inc.\n   This file is part of the GNU C Library; you can redistribute it\n   under the terms of the GNU Lesser General Public License.  */\nint x;\n' > $$$$i/src/x.c; \
	printf 'int y;\n' > $$$$i/src/y.c; printf '/* z: Copyright (C) 2026 Someone.  */\nint z;\n' > $$$$i/src/z.c; \
	printf '# 0 "../x.c"\n# 1 "%s/src/dir//"\n# 1 "../x.c"\n# 1 "../x.h" 1\nint x;\n' $$$$i > $$$$i/obj/x.i; printf '# 0 "../y.c"\n# 1 "%s/src/dir//"\nint y;\n' $$$$i > $$$$i/obj/y.i; \
	printf 'body\tf\tf\t%s/obj/x.i\nbody\tg\tg\t%s/obj/y.i\nglobal\tq\nbody\th\th\n' $$$$i $$$$i > $$$$i/names.txt; \
	{ printf '/* ff2c: the header of x.c */\n'; head -3 $$$$i/src/x.c; printf '/* ff2c: the header of y.c */\n/* no header of its own; glibc-2.44 COPYING.LIB  */\n/* ff2c: the end of the headers */\nint f;\n'; } > $$$$i/good.c; \
	sed 's/Inc\./Inc/' $$$$i/good.c > $$$$i/bad1.c; { head -4 $$$$i/good.c; echo '/* ff2c: the end of the headers */'; } > $$$$i/bad2.c; sed 's|of y.c \*/|of z.c */|' $$$$i/good.c > $$$$i/bad3.c; \
	printf '/* ff2c: the header of <stdin> */\n/* generated from syscalls.list; glibc-2.44 COPYING.LIB  */\n/* ff2c: the header of x.c */\n/* generated from syscalls.list; glibc-2.44 COPYING.LIB  */\n' > $$$$i/bad4.c; \
	printf '/* ff2c: the header of w.c */\nx\n' > $$$$i/bad5.c; printf '/* ff2c: the header of z.c */\n/* z: Copyright (C) 2026 Someone.  */\n/* ff2c: the header of y.c */\n' > $$$$i/bad6.c; \
	same() { for w in pl ff; do \
	    if test $$$$w = pl; then c="perl $(abspath gen/headers.pl)"; else c="$(RUN_$(1)) $(abspath $(TL))/$(1)/headers"; fi; \
	    s=0; env -u LIBGCC_SRC GLIBC_SRC=$$$$i/src $$$$c "$$$$@" > $$$$d/$$$$w.out 2> $$$$d/$$$$w.err || s=$$$$?; echo "exit $$$$s" >> $$$$d/$$$$w.err; done; \
	    cmp -s $$$$d/pl.out $$$$d/ff.out && cmp -s $$$$d/pl.err $$$$d/ff.err || { echo "tools-check-$(1): headers $$$$*"; exit 1; }; }; \
	for c in good bad1 bad2 bad3 bad4 bad5 bad6 none; do same $$$$i/$$$$c.c $$$$i/names.txt; done; same $$$$i/good.c $$$$i/none.txt
	@echo "tools-check-$(1): headers agrees with headers.pl (output, messages, status) on headers as glibc has them, ones it has not, a stub's, a missing one and files that are not there"
	@set -e; d=$(abspath $(TL))/$(1).f2c; p=$(abspath progs/ff2c); rm -rf $$$$d; mkdir -p $$$$d; printf 'a:\n    x\n' > $$$$d/bad.ff.txt; \
	same() { for w in pl ff; do rm -rf $$$$d/$$$$w; mkdir $$$$d/$$$$w; \
	    if test $$$$w = pl; then c="perl $(abspath gen/ff2c.pl)"; else c="$(RUN_$(1)) $(abspath $(TL))/$(1)/ff2c --shared $(abspath $(SHARED))"; fi; \
	    s=0; (cd $$$$d/$$$$w && $$$$c "$$$$@" > out 2> err) || s=$$$$?; echo $$$$s > $$$$d/$$$$w/status; done; \
	    diff -r $$$$d/pl $$$$d/ff > /dev/null || { echo "tools-check-$(1): ff2c $$$$*"; exit 1; }; }; \
	for t in units generic textcount; do same --target riscv64 $$$$p/$$$$t.ff.txt o.c n.txt; done; \
	same --target arm $$$$p/textcount-arm.ff.txt o.c n.txt; same --target riscv64 --split c $$$$p/generic.ff.txt list n.txt; \
	same --target riscv64 --pages 'glibc units,glibc x' $$$$p/units.ff.txt o.c n.txt; same $$$$d/bad.ff.txt o.c n.txt; same $$$$d/none.ff.txt o.c n.txt
	@echo "tools-check-$(1): ff2c agrees with ff2c.pl (files, messages, status) on progs/ff2c's trees (csema's of src/glibc's units, generic and textcount), split and by pages, and on trees it cannot read"
	@set -e; d=$(abspath $(TL))/$(1).own; mkdir -p $$$$d; printf 'a:\n    x\n' > $$$$d/bad.ff.txt; cp progs/cowndefs.ff progs/cownchaindefs.ff $$$$d/; \
	same() { k=$$$$1; shift; for w in pl ff; do \
	    if test $$$$w = pl; then c="perl $(abspath gen/ffown.pl)"; else c="$(RUN_$(1)) $(abspath $(TL))/$(1)/ffown"; fi; \
	    s=0; $$$$c "$$$$@" $$$$d/$$$$k.$$$$w.out 2> $$$$d/$$$$k.$$$$w.err || s=$$$$?; echo "exit $$$$s" >> $$$$d/$$$$k.$$$$w.err; \
	    cat $$$$d/$$$$k.$$$$w.out 2> /dev/null | cksum >> $$$$d/$$$$k.$$$$w.err; done; \
	    cmp -s $$$$d/$$$$k.pl.err $$$$d/$$$$k.ff.err || { echo "tools-check-$(1): ffown $$$$*"; exit 1; }; }; \
	for p in cowndefs cownchaindefs $(COWN) cownleak; do \
	    same $$$$p progs/$$$$p.ff; same $$$$p.u -u progs/$$$$p.ff; same $$$$p.c -c progs/$$$$p.ff; same $$$$p.src $$$$d/$$$$p.u.pl.out; done; \
	same bad -c $$$$d/bad.ff.txt; same none -c $$$$d/none.ff; same usage -c -u x.ff
	@echo "tools-check-$(1): ffown agrees with ffown.pl (tree, messages, status) on progs/cown*: its output, -u, ffown of -u's and -c, and on trees it cannot read"
endef
# mki on a glibc build's log of each kind of command (C, .os, a .S, a
# syscall stub from (echo ...) | gcc, an -aux.S of -S, misc's dummy.o, an
# object named twice, one with no command) and a libgcc build's
MKITEST := string/a.o string/c.o string/b.o io/chdir.o stdio-common/errlist-data.o dummy.o missing/x.o
MKILTEST := _muldi3.o save-restore.o cas_1_1.o x.o
$(foreach t,riscv64 $(HOSTS),$(eval $(call tooltarget,$(t))))

# NIST's vectors (FIPS 180-2, appendix B: abc, 448 and 896 bits, a million
# a), the empty message and random ones about the block's edges: what
# Digest::SHA makes of them, after it agrees with NIST.
$(SHAV)/want:
	@mkdir -p $(SHAV)
	cd $(SHAV) && printf abc > abc && printf '' > empty && \
	    printf abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq > m448 && \
	    printf abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmnoijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu > m896 && \
	    perl -e 'print "a" x 1000000' > million && \
	    perl -e 'srand 1; for (@ARGV) { open my $$f, ">:raw", "r$$_" or die; print $$f join "", map { chr int rand 256 } 1 .. $$_ }' 0 1 55 56 63 64 65 119 120 127 128 1000 65536 65537
	cd $(SHAV) && perl -MDigest::SHA=sha256_hex -e 'for (@ARGV) { open my $$f, "<:raw", $$_ or die; local $$/; print sha256_hex(<$$f> // ""), "  $$_\n" }' $(SHAVFILES) > want.tmp
	printf '%s\n' ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad \
	    e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 \
	    248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1 \
	    cf5b16a778af8380036ce59e7b0492370b249b11e8f07a51afac45037afee9d1 \
	    cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0 > $(SHAV)/nist.want
	head -n 5 $(SHAV)/want.tmp | cut -d' ' -f1 | cmp - $(SHAV)/nist.want
	mv $(SHAV)/want.tmp $@

# -O2 (gen/patches/s5rec.pl, s5win.pl, lane S5): ttpc records each C
# function's body and makes the code ffopt answers (tools/dev/opt, this
# machine's build: --optimiser). As ffopt-id (its name's end) it answers
# what it gets, so every C program of check-O on riscv64 and each target,
# with -j4, -j0 and -g, must give the plain build's status, messages,
# bytes and listing. As ffopt-check (it verifies its IR and registers) it
# optimises: every C program of ctest and ctest-<target>, built with -O2
# and -j4, -j0, -j4 -g, against the .expect files. ttpc -O2 without
# --optimiser, with one that cannot start, or one that stops (exit 3,
# signal 9) must stop with its message. (Here, past TL and TOOLT: a
# prerequisite is read where it is.)
O2D := $(BUILD)/o2check
check-O2: $(BOOT)/stage2 $(TL)/$(TOOLT)/ffopt $(SHARED)
	@set -e; d=$(abspath $(O2D)); mkdir -p $$d; cp $(TL)/$(TOOLT)/ffopt $$d/ffopt-id; cp $(TL)/$(TOOLT)/ffopt $$d/ffopt-check; \
	o=$$d/ffopt-id; n=0; \
	one() { for f in -j4 -j0 "-j4 -g"; do \
	    s1=0; $(QEMU) $(BOOT)/stage2 $$f --target $$1 $(SHARED) progs/$$2.ff $$d/a > $$d/a.lst 2> $$d/a.err || s1=$$?; \
	    s2=0; $(QEMU) $(BOOT)/stage2 $$f --target $$1 -O2 --optimiser $$o $(SHARED) progs/$$2.ff $$d/b > $$d/b.lst 2> $$d/b.err || s2=$$?; \
	    test $$s1 -eq $$s2 && cmp -s $$d/a.err $$d/b.err || { cat $$d/b.err; echo "check-O2: $$2 on $$1 ($$f): exit $$s2, the plain build's $$s1"; exit 1; }; \
	    test $$s1 -ne 0 || { cmp -s $$d/a $$d/b && cmp -s $$d/a.lst $$d/b.lst; } || { echo "check-O2: $$2 on $$1 ($$f): not the plain build's bytes"; exit 1; }; \
	    n=$$((n + 1)); done; }; \
	for p in $(CPROGS); do one riscv64 $$p; done; \
	$(foreach t,$(TARGETS),for p in $(filter-out $(CSKIP_$(t)),$(CPORTABLE)) $(CONLY_$(t)); do one $(t) $$p; done;) \
	! $(QEMU) $(BOOT)/stage2 --target riscv64 -O2 $(SHARED) progs/chello.ff $$d/b > /dev/null 2> $$d/b.err; \
	grep -q "ttpc -O2: no optimiser: --optimiser PATH" $$d/b.err || { cat $$d/b.err; echo "check-O2: -O2 without --optimiser: not its message"; exit 1; }; \
	! $(QEMU) $(BOOT)/stage2 --target riscv64 -O2 --optimiser $$d/none $(SHARED) progs/chello.ff $$d/b > /dev/null 2> $$d/b.err; \
	grep -q "ttpc -O2: the optimiser cannot be started" $$d/b.err || { cat $$d/b.err; echo "check-O2: an optimiser that is not there: not its message"; exit 1; }; \
	printf '#!/bin/sh\nexit 3\n' > $$d/fail3; printf '#!/bin/sh\nkill -9 $$$$\n' > $$d/fail9; chmod +x $$d/fail3 $$d/fail9; \
	! $(QEMU) $(BOOT)/stage2 --target riscv64 -O2 --optimiser $$d/fail3 $(SHARED) progs/chello.ff $$d/b > /dev/null 2> $$d/b.err; \
	grep -q "ttpc -O2: the optimiser failed: exit 3" $$d/b.err || { cat $$d/b.err; echo "check-O2: an optimiser that exits 3: not its message"; exit 1; }; \
	! $(QEMU) $(BOOT)/stage2 --target riscv64 -O2 --optimiser $$d/fail9 $(SHARED) progs/chello.ff $$d/b > /dev/null 2> $$d/b.err; \
	grep -q "ttpc -O2: the optimiser failed: signal 9" $$d/b.err || { cat $$d/b.err; echo "check-O2: an optimiser killed by signal 9: not its message"; exit 1; }; \
	echo "check-O2: every C program of check-O on riscv64 $(TARGETS), -j4 -j0 -g ($$n builds): with -O2 and ffopt-id the plain build's bytes and listing"; \
	k=0; for f in -j4 -j0 "-j4 -g"; do k=$$((k + 1)); \
	    $(MAKE) --no-print-directory P=$$d/p$$k J="$$f" TTPCFLAGS="-O2 --optimiser $$d/ffopt-check" ctest $(TARGETS:%=ctest-%) > $$d/p$$k.log 2>&1 || { tail -n 20 $$d/p$$k.log; echo "check-O2: -O2 ($$f): a C program failed"; exit 1; }; \
	    echo "check-O2: -O2 ($$f) with ffopt-check: every C program of ctest $(TARGETS:%=ctest-%) as its .expect ($$(grep -c '^ctest' $$d/p$$k.log) runs)"; done
.PHONY: check-O2

tools: $(TOOLS:%=$(TL)/$(TOOLT)/%)
# what every tools-check-<t> reads besides its tools (ports-check's step
# tools-host makes it, with tools, before the steps tools-check-<t>)
tools-inputs: $(SHAV)/want $(CPUNITS) $(CPLIST)
# the refs of the C parser and csema (CPREF, CSREF) under a lock: the
# tools-check-<t> of ports-check run side by side, each in a make of its
# own; the first makes them, the others then find them made
tools-refs:
	@mkdir -p $(TL) && flock $(TL)/refs.lock $(MAKE) --no-print-directory $(CPREF)/result $(CSREF)/result
.PHONY: tools-inputs tools-refs
# (where ports-check's cache is, TTP_PCCACHE, each through it: pccache.mk)
tools-check: $(TOOLTARGETS:%=$(if $(TTP_PCCACHE),pc-)tools-check-%) tools-dev-check tools-dev-valgrind
# tools/c.ff, cparse.ff, cprint.ff, csem.ff, csema*.ff against their dev C
# (tools/dev): made again in build/dev by clang and gen/c2ff.pl they must be
# the committed ones; sh tools/dev/mk.sh -i if they should be what it makes.
# Each page is also checked for a name that is a register of one of the
# four targets (gen/regcheck.pl: ttpc's reserved word there), first on a
# page that has one.
tools-dev-check: | $(BUILD)
	@printf '_start:\n  void\n  cl:\n    long\n    0\n' > $(BUILD)/regcheck.ff.txt
	@! perl gen/regcheck.pl $(SHARED) $(BUILD)/regcheck.ff.txt > $(BUILD)/regcheck.out
	@grep -q "cl is a register of x86_64" $(BUILD)/regcheck.out
	@sh tools/dev/mk.sh -n
.PHONY: tools-dev-check
# csema's dev C built by gcc (mk.sh -n) under valgrind on a handful of the
# units, the C layer's way (-l): an uninitialized read shows at once. On
# 2026-11-22 cs_spec's used was never set: gcc's csema read it from the stack
# and wrote other with lists than the ttpc-built one, which zeroes a local
# (src/glibc's csema-crosscheck holds the two against each other on all of
# glibc). Some seconds. CSVG: where mk.sh writes it, the worktree's build/dev
# (not beside BUILD: a BUILD elsewhere has no dev/ of its own)
CSVG := $(abspath ../../build/dev/cs)
CSVG_UNITS := $(addprefix $(TL)/cparse/in/,weakref.i statics-a.i statics-b.i units-a.i units-b.i units-c.i stdio.i)
tools-dev-valgrind: tools-dev-check $(CSVG_UNITS)
	@test -n "$(GLIBC_SRC)" || { echo "tools-dev-valgrind needs nix develop (GLIBC_SRC, valgrind)"; exit 1; }
	@valgrind -q --error-exitcode=9 $(CSVG)/csema -l -t riscv64 -s "$(GLIBC_SRC)" -S $(SHARED) -k $(CSVG_UNITS) -- main > $(CSVG)/vg.out 2> $(CSVG)/vg.err \
	    || { grep -v '^csema: ' $(CSVG)/vg.err | head -30; exit 1; }
	@! grep -q '^==[0-9]*== [A-Z]' $(CSVG)/vg.err || { echo "tools-dev-valgrind: csema's dev C:"; grep '^==' $(CSVG)/vg.err | head -30; exit 1; }
	@echo "tools-dev-valgrind: csema's dev C (gcc) under valgrind on $(words $(CSVG_UNITS)) units: nothing uninitialized, no bad access"
.PHONY: tools-dev-valgrind

# progs/pp, the C preprocessor's test (tools-check): each target's build of
# cpp on progs/pp/main.c (macros, padding, a system header's tokens, the
# include path's forms, pragmas, #if) must write progs/pp/main.i, which is
# gcc's: make cpp-test-ref (nix develop's riscv64 gcc, GLIBC_CC), after a
# change of the test or of ../glibc/predef-riscv64.txt. progs/pp/tf.c: true
# and false in #if, under gcc's default std (C23: 1 and 0) and under
# -std=gnu11 (identifiers), tf.i and tf-gnu11.i.
PPKEY = $(shell sed -n '2s/^predef //p' ../glibc/predef-riscv64.txt)
PPTEST = --predef=../glibc/predef-riscv64.txt $(PPKEY) -nostdinc -isystem progs/pp/sys -Iprogs/pp/inc -Iprogs/pp/inc2 -DX=1 -UY -include progs/pp/pre.h progs/pp/main.c
PPTF = --predef=../glibc/predef-riscv64.txt -nostdinc progs/pp/tf.c
# (--isa-pragma, F-21: x86_64's options of libm's -mavx and -mfma -mavx2 units, less those;
# progs/csavx.i, csema's avx marks of #pragma GCC target, push_options,
# pop_options, reset_options and the target attribute, its redeclarations
# and a global named avx, avx': gen/csavx.pl)
# (progs/cstdshare1.i and 2.i, F-26: one text of a static get over a typedef
# list_t, struct impl *, each unit's struct impl of its own: the second
# unit's get is its own, named with it, of its impl)
PPISA = --predef=../glibc/predef-x86_64.txt $(shell sed -n 's/^predef \(.* -fno-math-errno -fPIC\) -mavx$$/\1/p' ../glibc/predef-x86_64.txt | head -1) -nostdinc
cpp-test-ref:
	@test -n "$(GLIBC_CC)" || { echo "cpp-test-ref needs nix develop's GLIBC_CC"; exit 1; }
	$(GLIBC_CC) -E $(filter-out --predef=%,$(PPTEST)) -o progs/pp/main.i
	$(GLIBC_CC) -E $(filter-out --predef=%,$(PPTF)) -o progs/pp/tf.i
	$(GLIBC_CC) -E $(filter-out --predef=%,$(PPTF)) $(PPKEY) -o progs/pp/tf-gnu11.i
.PHONY: cpp-test-ref

# The committed copies (boot/, tools/old/, see NL above), made again by
# stage2's tools after a source of theirs changed: shared.ff, a tool.
CT := $(TL)/$(TOOLT)
RUNT := $(RUN_$(TOOLT))

# The range check (F-39): in the pass that writes the bytes every operand must be what its field holds. Per target
# progs/<target>/range.ff, operands at the edges of each kind of field (signed, unsigned, either sign for data,
# magnitude, scaled), is its GNU twin range.s byte for byte after the ELF header; riscv64's begins with a forward branch
# out of range only in pass 1, where its label is not placed yet. Each progs/<target>/rangefailN.ff, one operand past
# its field or with bits below a scaled field's lowest, stops naming the operand, its value, the instruction and the
# function.
# aarch64's rangelo12.ff, an ldr of :lo12: of an 8-aligned label 328 bytes into its page, runs and exits 42 (the
# field holds 328 / 8); its rangefail3.ff, the same at 332, stops (before the check it loaded from 328, silently).

range: $(P)/range.relf $(P)/range.twin.bin $(TARGETS:%=$(P)/%/range.elf) $(TARGETS:%=$(P)/%/range.twin.bin)
	tail -c +121 $(P)/range.relf | head -c $$(wc -c < $(P)/range.twin.bin) | cmp - $(P)/range.twin.bin
	$(foreach t,$(TARGETS),tail -c +$$(($(THDR_$(t)) + 1)) $(P)/$(t)/range.elf | head -c $$(wc -c < $(P)/$(t)/range.twin.bin) | cmp - $(P)/$(t)/range.twin.bin;)
	@set -e; for t in riscv64 $(TARGETS); do for i in 1 2 3; do f=progs/$$t/rangefail$$i.ff; test -f $$f || continue; \
	    ! $(QEMU) $(BOOT)/stage2 $(J) --target $$t $(SHARED) $$f $(P)/rangefail$$i.$$t.elf 2> $(P)/rangefail$$i.$$t.err || exit 1; done; done
	grep -qx "ttpc: an operand out of its field's range: imm 2048, of addi, in _start" $(P)/rangefail1.riscv64.err
	grep -qx "ttpc: an operand out of its field's range: imm 5004, of beq, in _start" $(P)/rangefail2.riscv64.err
	grep -qx "ttpc: an operand out of its field's range: imm 2147483648, of simm32, in _start" $(P)/rangefail1.x86_64.err
	grep -qx "ttpc: an operand out of its field's range: uimm -1, of addi, in _start" $(P)/rangefail1.aarch64.err
	grep -qx "ttpc: an operand with bits set below its field's lowest bit: uimm 1, of ldr, in _start" $(P)/rangefail2.aarch64.err
	grep -qx "ttpc: an operand with bits set below its field's lowest bit: uimm 332, of ldr, in _start" $(P)/rangefail3.aarch64.err
	$(QEMU) $(BOOT)/stage2 $(J) --target aarch64 $(SHARED) progs/aarch64/rangelo12.ff $(P)/rangelo12.aarch64.elf > /dev/null
	chmod +x $(P)/rangelo12.aarch64.elf; s=0; $(RUN_aarch64) $(P)/rangelo12.aarch64.elf || s=$$?; test $$s = 42
	grep -qx "ttpc: an operand out of its field's range: imm 4096, of ldr, in _start" $(P)/rangefail1.arm.err
	grep -qx "ttpc: an operand with bits set below its field's lowest bit: imm 1021, of vldr.64, in _start" $(P)/rangefail2.arm.err
	@echo "range: ttpc and GNU as agree at the edges of the fields, and one past them stops"

# li32 (F-47): li32 imm rd loads imm's low 32 bits sign-extended, on every target and host. progs/riscv64/li32.ff
# writes its registers for riscv64 and, made by mkhost, for the x86_64, aarch64 and arm hosts (their rv.li32);
# progs/x86_64/li32.ff with x86_64's own li32. Each run writes the same bytes (LI32, in hex).
LI32 := ffffff7f0000000000000080ffffffffc59d1c81ffffffffffffffffffffffff
$(P)/%.relf: progs/riscv64/%.ff $(SHARED) $(BOOT)/stage2 | $(P)
	$(QEMU) $(BOOT)/stage2 $(J) $(SHARED) $< $@ > $(P)/$*.lst

li32: $(P)/li32.relf $(P)/x86_64/li32.elf $(CT)/mkhost
	test "$$(qemu-riscv64 $(P)/li32.relf | od -An -tx1 -v | tr -d ' \n')" = $(LI32)
	test "$$(qemu-x86_64 $(P)/x86_64/li32.elf | od -An -tx1 -v | tr -d ' \n')" = $(LI32)
	@set -e; for h in $(TARGETS); do mkdir -p $(P)/li32-$$h; \
	    $(RUNT) $(CT)/mkhost -s $(SHARED) $$h $(P)/li32-$$h progs/riscv64/li32.ff; \
	    $(QEMU) $(BOOT)/stage2 $(J) --target $$h $(SHARED) $(P)/li32-$$h/li32.ff $(P)/li32-$$h/li32.elf > $(P)/li32-$$h/li32.lst; \
	    test "$$(qemu-$$h $(P)/li32-$$h/li32.elf | od -An -tx1 -v | tr -d ' \n')" = $(LI32) || { echo "li32: the $$h host differs"; exit 1; }; done
	@echo "li32: the same registers on riscv64, x86_64 and the x86_64, aarch64 and arm hosts"

# Every name ttpc takes itself (its words, operators and types) is declared
# on the shared page, with its parameters, even one that does nothing
# (comment:), so that an editor can offer a call of it. decls is
# tools/decls.ff, built by stage2 ($(CT), see TOOLLIB); gen/decls.pl, the
# second implementation, gives the same in tools-check.
decls: $(CT)/decls
	@$(RUNT) $(CT)/decls shared.ff.txt $(TTPC_FF)

# The licenses of the trees (LICENSED, above).
licenses: $(CT)/licenses | $(BUILD)
	@$(RUNT) $(CT)/licenses --sidecar LICENSES $(LICENSED)
	@printf 'license\n  GPL-3.0-or-whatever\n  a notice\n' > $(BUILD)/badlicense.ff.txt
	@! $(RUNT) $(CT)/licenses $(BUILD)/badlicense.ff.txt > $(BUILD)/badlicense.out
	@grep -q "unknown SPDX id GPL-3.0-or-whatever" $(BUILD)/badlicense.out
	@echo "licenses: a tree with an unknown SPDX id fails"

copies: $(CT)/unlicense $(CT)/trim $(CT)/frozen $(CT)/mkhost $(CT)/mkwhole
	@set -e; $(RUNT) $(CT)/unlicense $(SHARED) > $(TL)/copies.nl.ff; \
	$(RUNT) $(CT)/trim $(TL)/copies.nl.ff riscv64 > boot/riscv64/shared1.ff; \
	$(RUNT) $(CT)/frozen boot/riscv64/shared1.ff > boot/riscv64/shared.ff; \
	for h in $(HOSTS); do \
	    $(RUNT) $(CT)/trim $(TL)/copies.nl.ff riscv64 $$h > boot/$$h/shared1.ff; \
	    $(RUNT) $(CT)/mkhost -s $(SHARED) $$h boot/$$h $(TTPC2_SRC); \
	    $(RUNT) $(CT)/mkhost -s $(SHARED) $$h boot/$$h $(TTPC3_SRC); \
	    $(RUNT) $(CT)/mkwhole -s $(SHARED) $$h boot/$$h/ttpc2.defs.ff boot/$$h/ttpc2.ff > boot/$$h/whole.ff; \
	done; \
	for t in $(OLDTOOLS); do $(RUNT) $(CT)/unlicense $(OLDTYPES) tools/$$t.ff > tools/old/$$t.ff; done
	@echo "copies: $(COPIES)"

# Each committed copy is what the ff tools (stage2's, and ttpc3's unlicense)
# and the Perl make of its source, and each tree ttpc3's unlicense makes for
# the chain is what unlicense.pl makes, so is what a host's ttpc3's mkhost
# makes for its stage1 what mkhost.pl makes; the links before ttpc3 get at
# most 3.5 MiB (insize, as insize.pl in tools-check).
copies-check: $(CT)/unlicense $(CT)/trim $(CT)/frozen $(CT)/mkhost $(CT)/mkwhole $(CT)/insize $(BOOT)/unlicense $(TTPC_SRC:%=$(NL)/%) $(PROGS:%=$(NL)/progs/riscv64/%.ff) $(RUNNABLE:%=$(BUILD)/%/ttpc.ff) $(RUNNABLE:%=$(BUILD)/%/nk/ttpc.ff)
	@set -e; d=$(TL)/copies; mkdir -p $$d; \
	perl gen/unlicense.pl $(SHARED) > $$d/nl.pl; $(RUNT) $(CT)/unlicense $(SHARED) | cmp - $$d/nl.pl; \
	$(QEMU) $(BOOT)/unlicense $(SHARED) | cmp - $$d/nl.pl; \
	for k in riscv64 x86_64 aarch64 arm; do \
	    if test $$k = riscv64; then a=riscv64; else a="riscv64 $$k"; fi; \
	    perl gen/trim.pl $$d/nl.pl $$a | cmp - boot/$$k/shared1.ff; \
	    $(RUNT) $(CT)/trim $$d/nl.pl $$a | cmp - boot/$$k/shared1.ff; \
	done; \
	perl gen/frozen.pl boot/riscv64/shared1.ff | cmp - boot/riscv64/shared.ff; \
	$(RUNT) $(CT)/frozen boot/riscv64/shared1.ff | cmp - boot/riscv64/shared.ff; \
	echo "copies-check: boot/: ttpc1's and ttpc2's shared pages, as the ff tools and the Perl make them"; \
	for h in $(HOSTS); do \
	    rm -rf $$d/$$h; mkdir -p $$d/$$h/pl $$d/$$h/ff; \
	    for s in "$(TTPC2_SRC)" "$(TTPC3_SRC)"; do \
	        perl gen/mkhost.pl $$h $$d/$$h/pl $$s; $(RUNT) $(CT)/mkhost -s $(SHARED) $$h $$d/$$h/ff $$s; \
	    done; \
	    for f in ttpc2.ff ttpc2.defs.ff ttpc3.ff ttpc3.defs.ff; do cmp $$d/$$h/pl/$$f boot/$$h/$$f; cmp $$d/$$h/ff/$$f boot/$$h/$$f; done; \
	    perl gen/mkwhole.pl $$h boot/$$h/ttpc2.defs.ff boot/$$h/ttpc2.ff | cmp - boot/$$h/whole.ff; \
	    $(RUNT) $(CT)/mkwhole -s $(SHARED) $$h boot/$$h/ttpc2.defs.ff boot/$$h/ttpc2.ff | cmp - boot/$$h/whole.ff; \
	done; \
	echo "copies-check: boot/<host>/: the hosts' ttpc2, ttpc3 and whole tree, as the ff tools and the Perl make them"; \
	for h in $(RUNNABLE); do \
	    mkdir -p $$d/$$h/st; perl gen/mkhost.pl $$h $$d/$$h/st $(BUILD)/$$h/nl/ttpc.defs.ff $(BUILD)/$$h/nl/$(TTPC_FF); \
	    cmp $$d/$$h/st/ttpc.defs.ff $(BUILD)/$$h/nk/ttpc.defs.ff; cmp $$d/$$h/st/$(TTPC_FF) $(BUILD)/$$h/nk/$(TTPC_FF); \
	    if test $$h = x86_64; then cmp $(BUILD)/$$h/ttpc.defs.ff $(BUILD)/$$h/nk/ttpc.defs.ff; cmp $(BUILD)/$$h/$(TTPC_FF) $(BUILD)/$$h/nk/$(TTPC_FF); fi; \
	done; \
	echo "copies-check: the mkhost of each host's ttpc3 ($(RUNNABLE)) makes its stage1's ttpc as mkhost.pl (without -k; with -k the same on x86_64)"; \
	for t in $(OLDTOOLS); do \
	    perl gen/unlicense.pl $(OLDTYPES) tools/$$t.ff | cmp - tools/old/$$t.ff; \
	    $(RUNT) $(CT)/unlicense $(OLDTYPES) tools/$$t.ff | cmp - tools/old/$$t.ff; \
	    $(QEMU) $(BOOT)/unlicense $(OLDTYPES) tools/$$t.ff | cmp - tools/old/$$t.ff; \
	done; \
	echo "copies-check: tools/old/: the tools in the words of before, as the ff tools and the Perl make them"; \
	for t in $(TTPC_SRC) $(PROGS:%=progs/riscv64/%.ff); do perl gen/unlicense.pl $$t | cmp - $(NL)/$$t; done; \
	echo "copies-check: ttpc3's unlicense makes the trees of the chain as unlicense.pl"
	$(RUNT) $(CT)/insize ttpc1 boot/riscv64/shared.ff $(TTPC2_SRC)
	$(RUNT) $(CT)/insize ttpc2 boot/riscv64/shared1.ff $(TTPC2_SRC)
	$(RUNT) $(CT)/insize ttpc2 boot/riscv64/shared1.ff $(TTPC3_SRC)
	@for h in $(HOSTS); do \
	    $(RUNT) $(CT)/insize ttpc2 boot/$$h/shared1.ff boot/$$h/ttpc2.defs.ff boot/$$h/ttpc2.ff && \
	    $(RUNT) $(CT)/insize ttpc2 boot/$$h/shared1.ff boot/$$h/ttpc3.defs.ff boot/$$h/ttpc3.ff || exit 1; \
	done

# Make shared.ff again from shared.ff.txt, isa/*.ff and macros/, after
# changing any of them: mkff (tools/mkff.ff, this machine's, see MKFFLIB),
# built by stage2 with the shared page of before; mkff.pl, ISA.pm and
# isa/*.pl make the same in tools-check. x86_64gnu.ff is still made by
# gen/mkgnuff.pl (from isa/x86_64gnu.pl's forms, outside the chain: only a
# build of x86_64 asm reads it). The whole trees keep the shared pages they have.
refresh: $(CT)/mkff
	$(RUNT) $(CT)/mkff > $(SHARED).tmp && mv $(SHARED).tmp $(SHARED)
	perl gen/mkgnuff.pl > $(X86GNU).tmp && mv $(X86GNU).tmp $(X86GNU)
	@set -e; for t in $(DECTAB); do \
	    perl gen/mkdectab.pl $$t > isa/$$t.dec.ff.txt.tmp && mv isa/$$t.dec.ff.txt.tmp isa/$$t.dec.ff.txt; \
	    perl gen/fftext.pl ff isa/$$t.dec.ff.txt > isa/$$t.dec.ff.tmp && mv isa/$$t.dec.ff.tmp isa/$$t.dec.ff; done

# s2ff's decoding tables of arm and x86_64 asm (isa/<target>.dec.ff and its
# .ff.txt, gen/mkdectab.pl): what isa/arm.pl and isa/x86_64.pl fill for the
# host tools and the shared page leaves out (ttpc needs none of it).
DECTAB := arm x86_64

# The committed shared.ff and x86_64gnu.ff are what refresh makes of their
# sources (made again in a folder of their own): a source changed without
# refresh, or shared.ff patched alone (which the next refresh would drop),
# fails here.
refresh-check: $(CT)/mkff
	@set -e; d=$(TL)/refresh; rm -rf $$d; mkdir -p $$d; \
	$(RUNT) $(CT)/mkff > $$d/$(SHARED); \
	cmp $$d/$(SHARED) $(SHARED) || { echo "refresh-check: $(SHARED) is not what make refresh makes of shared.ff.txt, macros/ and isa/"; exit 1; }; \
	perl gen/mkgnuff.pl > $$d/$(X86GNU); \
	cmp $$d/$(X86GNU) $(X86GNU) || { echo "refresh-check: $(X86GNU) is not what make refresh makes of isa/x86_64gnu.pl"; exit 1; }; \
	for t in $(DECTAB); do perl gen/mkdectab.pl $$t > $$d/$$t.dec.ff.txt; perl gen/fftext.pl ff $$d/$$t.dec.ff.txt > $$d/$$t.dec.ff; \
	    cmp $$d/$$t.dec.ff.txt isa/$$t.dec.ff.txt && cmp $$d/$$t.dec.ff isa/$$t.dec.ff || { echo "refresh-check: isa/$$t.dec.ff is not what make refresh makes of isa/$$t.pl"; exit 1; }; done; \
	echo "refresh-check: $(SHARED), $(X86GNU) and $(DECTAB:%=isa/%.dec.ff) are what make refresh makes"

# A change of ttpc is a patch script (gen/patches/*.pl, see gen/patchlib.pl),
# committed with the tree it changes, so that it can be replayed when a
# merge of the tree conflicts: T (ttpc.ff) is dumped to text, the script
# P edits the text, and the text becomes T again. A text tree (T=*.txt:
# macros/<target>.ff.txt, then make refresh) the script edits as it is.
T ?= $(TTPC_FF)
patch: | $(BUILD)
	@test -n "$(P)" || { echo "usage: make patch P=gen/patches/x.pl [T=ttpc.ff]"; exit 1; }
ifneq ($(filter %.txt,$(T)),)
	PATCHLIB=$(CURDIR)/gen/patchlib.pl perl $(P) $(T)
else
	perl gen/fftext.pl txt $(T) > $(BUILD)/patch.ff.txt
	PATCHLIB=$(CURDIR)/gen/patchlib.pl perl $(P) $(BUILD)/patch.ff.txt
	perl gen/fftext.pl ff $(BUILD)/patch.ff.txt > $(BUILD)/patch.ff
	mv $(BUILD)/patch.ff $(T)
endif
	@echo "patch: $(P) on $(T)"

clean:
	rm -rf $(BUILD)

.PHONY: all test roundtrip decls check check-Ol check-O2 rvv simd li32 range run bootstrap ctest ctime cfwalk cws targets seeds hex bootstraps refresh refresh-check patch clean licenses abi debug tools tools-check copies copies-check $(foreach t,riscv64 $(HOSTS),tools-check-$(t))

# compiler-check's tools-check-<t> through ports-check's cache of results
include pccache.mk

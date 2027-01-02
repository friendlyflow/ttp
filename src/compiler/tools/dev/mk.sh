#!/bin/sh
# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# mk.sh: the C layer tools' pages from their dev C. The committed tools/*.ff
# are the truth, and what the build reads; the C here is what they are made
# from: c/ tools/c.ff, cparse.ff, cprint.ff; cs/ tools/csem.ff, csema.ff,
# csema-<target>.ff (cs/ takes c/c.h, and s2ff/'s C for its x86_64 asm: asmx.c); pp/ tools/cpp.ff and cpp-start.ff, the C preprocessor
# (on tools/rt.ff and c.ff's runtime); mki/ tools/mki.ff and mki-start.ff, src/glibc's and
# src/libgcc's mki.pl in ff (the same); s2ff/ tools/s2ff.ff and s2ff-start.ff, gen/s2ff.pl in ff (the same); hd/ tools/headers.ff and headers-start.ff,
# gen/headers.pl in ff (the same; hd/ takes s2ff/lib.c and header.c); f2c/ tools/ff2c.ff and ff2c-start.ff, gen/ff2c.pl in ff (the
# same; f2c/ takes them too); rtr/ tools/roundtrip.ff and roundtrip-start.ff, src/glibc/roundtrip.pl in ff;
# tst/ tools/tests.ff and tests-start.ff, src/glibc/tests.pl in ff (rtr/ and tst/ take s2ff/lib.c); opt/ tools/ffopt.ff and ffopt-start.ff,
# the optimiser ttpc -O2 runs (gen/patches/s5rec.pl); own/ tools/ffown.ff and ffown-start.ff, gen/ffown.pl in ff (the same;
# own/ takes s2ff/lib.c). Through clang + gen/c2ff.pl --page,
# then each folder's mkpages.py, fftext and addlicense, all in build/dev.
#
#   sh src/compiler/tools/dev/mk.sh [-i] [-n] [c] [cs] [pp] [mki] [s2ff] [hd] [f2c] [rtr] [tst] [opt] [own]
#
# Without -i: compares what it made with tools/, exit 1 if any differs (make
# tools-dev-check; a change of gen/c2ff.pl can show here too). -i: installs it
# in tools/, by a rename. -n: also a gcc build of each for fast work,
# build/dev/c/cparse, build/dev/cs/csema, build/dev/pp/cpp, build/dev/mki/mki, build/dev/s2ff/s2ff, build/dev/hd/headers, build/dev/f2c/ff2c (its words of before Words.pm's, through perl), build/dev/rtr/roundtrip, build/dev/tst/tests, build/dev/opt/ffopt, build/dev/own/ffown. The folder here is only read; every
# output goes to build/dev. It stops on a source that is empty or under half
# its committed size: an accident, get it back with git checkout.
# Needs nix develop's clang (it enters nix develop if C2FF_CLANG is not set).
set -eu
install= native=
while :; do
    case "${1:-}" in
    -i) install=1; shift ;;
    -n) native=1; shift ;;
    *) break ;;
    esac
done
if test -z "${C2FF_CLANG:-}"; then
    exec nix develop "$(dirname "$0")/../../../.." -c sh "$0" ${install:+-i} ${native:+-n} "$@"
fi
D=$(cd "$(dirname "$0")" && pwd)
C=$(cd "$D/../.." && pwd)
R=$(cd "$C/../.." && pwd)
OUT=$R/build/dev
case "$OUT/" in "$D"/*) echo "mk.sh: its output $OUT is in its source" >&2; exit 2 ;; esac

# ---- sources as they should be
for f in "$D"/c/* "$D"/cs/* "$D"/pp/* "$D"/mki/* "$D"/s2ff/* "$D"/hd/* "$D"/f2c/* "$D"/rtr/* "$D"/tst/* "$D"/opt/* "$D"/own/*; do
    test -s "$f" || { echo "mk.sh: $f is empty: git checkout it" >&2; exit 2; }
    was=$(git -C "$D" cat-file -s "HEAD:./${f#"$D"/}" 2> /dev/null || echo 0)
    now=$(wc -c < "$f")
    test $((now * 2)) -ge "$was" || { echo "mk.sh: $f is $now bytes, committed $was: an accident? git checkout it" >&2; exit 2; }
done

# made in a fresh folder of copies
fresh() { rm -rf "$OUT/$1"; mkdir -p "$OUT/$1"; cp "$D/$1"/* "$OUT/$1"/; }
units() { # the units' .i and clang's AST of them, in riscv64's C (the C has no type that differs by target)
    for u in "$@"; do
        "$C2FF_CLANG" -E "$u.c" -o "$u.i"
        "$C2FF_CLANG" -x c -Xclang -ast-dump=json -fsyntax-only --target=riscv64-linux-gnu -std=gnu11 -w "$u.i" > "$u.json"
    done
}
pages() { # the pages made, each made ff with its license: installed or compared
    b=0
    for p in "$@"; do
        # a name ttpc reserves on some target (one of its registers), which the riscv64 translation let through
        if ! r=$(perl "$C/gen/regcheck.pl" "$C/shared.ff" "$p.ff.txt"); then
            echo "$r" | sed 's/^/mk.sh: /'
            echo "mk.sh: tools/$p.ff names a register of a target (ttpc's reserved word there): rename it in the dev C"
            b=1; continue
        fi
        perl "$C/gen/fftext.pl" ff "$p.ff.txt" > "$p.ff"
        perl "$C/gen/addlicense.pl" "$p.ff" > /dev/null
        if test -n "$install"; then
            cp "$p.ff" "$C/tools/.$p.ff.new" && mv "$C/tools/.$p.ff.new" "$C/tools/$p.ff"
            echo "mk.sh: tools/$p.ff"
        elif cmp -s "$p.ff" "$C/tools/$p.ff"; then
            echo "mk.sh: tools/$p.ff as its C makes it"
        else
            echo "mk.sh: tools/$p.ff is not what its C makes (build/dev/$w); sh src/compiler/tools/dev/mk.sh -i if it should be"
            b=1
        fi
    done
    return $b
}

bad=0
for w in ${*:-c cs pp mki s2ff hd f2c rtr tst opt own}; do
    case $w in
    c)
        fresh c
        cd "$OUT/c"
        units c cparse_main cprint_main
        perl "$C/gen/c2ff.pl" --page cparse --target riscv64 c.json=c.i cparse_main.json=cparse_main.i cprint_main.json=cprint_main.i -- \
            cparse_main cprint_main c_off_of c_state_new c_state_get c_state_set c_parens_of nd_emit c_is_cxx c_tcount_on > all.ff.txt 2> c2ff.err
        python3 mkpages.py
        pages c cparse cprint || bad=1
        if test -n "$native"; then gcc -O1 -w -o cparse shim.c c.c cparse_main.c cprint_main.c; fi
        ;;
    cs)
        fresh cs
        cp "$D/c/c.h" "$D/c/c.c" "$D/c/cpr.c" "$OUT/cs"/
        # (and s2ff's x86_64 translation, s2ff itself as one more unit, asmx.c: cs/cl_a.c's inline asm)
        for f in lib.c header.c a64.c arm.c x86.c s2ff.c asmx.c shim.ff.txt; do cp "$D/s2ff/$f" "$OUT/cs"/; done
        cd "$OUT/cs"
        units cs csema_main asmx
        perl "$C/gen/c2ff.pl" --page csema --target riscv64 cs.json=cs.i csema_main.json=csema_main.i asmx.json=asmx.i -- csema_main > all.ff.txt 2> c2ff.err
        python3 mkpages.py
        pages csem csema csema-riscv64 csema-x86_64 csema-aarch64 csema-arm || bad=1
        if test -n "$native"; then gcc -O1 -w -o csema shim.c c.c cs.c csema_main.c asmx.c; fi
        ;;
    pp)
        fresh pp
        cd "$OUT/pp"
        units pp
        perl "$C/gen/c2ff.pl" --page cpp --target riscv64 pp.json=pp.i -- cpp_main > all.ff.txt 2> c2ff.err
        python3 mkpages.py
        pages cpp cpp-start || bad=1
        if test -n "$native"; then gcc -O1 -w -o cpp shim.c pp.c; fi
        ;;
    mki)
        fresh mki
        cd "$OUT/mki"
        units mki
        perl "$C/gen/c2ff.pl" --page mki --target riscv64 mki.json=mki.i -- mki_main > all.ff.txt 2> c2ff.err
        python3 mkpages.py
        pages mki mki-start || bad=1
        if test -n "$native"; then gcc -O1 -w -o mki shim.c mki.c; fi
        ;;
    s2ff)
        fresh s2ff
        cd "$OUT/s2ff"
        units s2ff
        perl "$C/gen/c2ff.pl" --page s2ff --target riscv64 s2ff.json=s2ff.i -- s2ff_main > all.ff.txt 2> c2ff.err
        python3 mkpages.py
        pages s2ff s2ff-start || bad=1
        if test -n "$native"; then gcc -O1 -w -o s2ff shim.c s2ff.c; fi
        ;;
    hd)
        fresh hd
        cp "$D/s2ff/lib.c" "$D/s2ff/header.c" "$OUT/hd"/
        cd "$OUT/hd"
        units headers
        perl "$C/gen/c2ff.pl" --page headers --target riscv64 headers.json=headers.i -- headers_main > all.ff.txt 2> c2ff.err
        python3 mkpages.py
        pages headers headers-start || bad=1
        if test -n "$native"; then gcc -O1 -w -o headers shim.c headers.c; fi
        ;;
    f2c)
        fresh f2c
        cp "$D/s2ff/lib.c" "$D/s2ff/header.c" "$OUT/f2c"/
        cd "$OUT/f2c"
        units ff2c
        perl "$C/gen/c2ff.pl" --page ff2c --target riscv64 ff2c.json=ff2c.i -- ff2c_main > all.ff.txt 2> c2ff.err
        python3 mkpages.py
        pages ff2c ff2c-start || bad=1
        if test -n "$native"; then gcc -O1 -w -o ff2c shim.c ff2c.c; fi
        ;;
    rtr)
        fresh rtr
        cp "$D/s2ff/lib.c" "$OUT/rtr"/
        cd "$OUT/rtr"
        units roundtrip
        perl "$C/gen/c2ff.pl" --page roundtrip --target riscv64 roundtrip.json=roundtrip.i -- roundtrip_main > all.ff.txt 2> c2ff.err
        python3 mkpages.py
        pages roundtrip roundtrip-start || bad=1
        if test -n "$native"; then gcc -O1 -w -o roundtrip shim.c roundtrip.c; fi
        ;;
    tst)
        fresh tst
        cp "$D/s2ff/lib.c" "$OUT/tst"/
        cd "$OUT/tst"
        units tests
        perl "$C/gen/c2ff.pl" --page tests --target riscv64 tests.json=tests.i -- tests_main > all.ff.txt 2> c2ff.err
        python3 mkpages.py
        pages tests tests-start || bad=1
        if test -n "$native"; then gcc -O1 -w -o tests shim.c tests.c; fi
        ;;
    opt)
        fresh opt
        cd "$OUT/opt"
        units opt
        perl "$C/gen/c2ff.pl" --page ffopt --target riscv64 opt.json=opt.i -- ffopt_main > all.ff.txt 2> c2ff.err
        python3 mkpages.py
        pages ffopt ffopt-start || bad=1
        if test -n "$native"; then gcc -O1 -w -o ffopt shim.c opt.c; fi
        ;;
    own)
        fresh own
        cp "$D/s2ff/lib.c" "$OUT/own"/
        cd "$OUT/own"
        units ffown
        perl "$C/gen/c2ff.pl" --page ffown --target riscv64 ffown.json=ffown.i -- ffown_main > all.ff.txt 2> c2ff.err
        python3 mkpages.py
        pages ffown ffown-start || bad=1
        if test -n "$native"; then gcc -O1 -w -o ffown shim.c ffown.c; fi
        ;;
    *) echo "usage: mk.sh [-i] [-n] [c] [cs] [pp] [mki] [s2ff] [hd] [f2c] [rtr] [tst] [opt] [own]" >&2; exit 2 ;;
    esac
done
exit $bad

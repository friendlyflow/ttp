#!/bin/sh
# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# units.sh ROOT REC LINK.cmd: the units of a program ffcc recorded the link of
# (port.mk), one a line, each the object's path under ROOT without .o: an
# object of the link itself as "-O unit" (its constructors are roots, as
# csema -l's -O), then each member of its archives (ar t), which csema
# takes only as far as the roots reach, as the linker does. A library by
# -lNAME is the archive libNAME.a of the first -L folder that has one, as
# the linker finds it (OpenSSL's -L. -lssl -lcrypto), when that folder is
# the build's (not the sysroot's -ldl).
set -eu
root=$1 rec=$2 cmd=$3
skip= first=1 objs= arcs= ldirs= libs= deparcs=
while IFS= read -r a; do
    if test -n "$first"; then cwd=$a; first=; continue; fi
    if test "$skip" = L; then ldirs="$ldirs $a"; skip=; continue; fi
    if test -n "$skip"; then skip=; continue; fi
    case $a in
        -L) skip=L ;;
        -L*) ldirs="$ldirs ${a#-L}" ;;
        -l*) libs="$libs ${a#-l}" ;;
        # (a link of the compiler flags too, zlib's: -isystem DIR ... take their argument)
        -o|-T|-Xlinker|-z|-isystem|-iquote|-idirafter|-include|-imacros|-I|-D|-U|-MF|-MT|-MQ) skip=1 ;;
        -*) ;;
        *.o) objs="$objs $a" ;;
        *.a) arcs="$arcs $a" ;;
        *) echo "units.sh: an input of the link it does not know: $a" >&2; exit 1 ;;
    esac
done < "$cmd"
rroot=$(realpath -m "$root")
for l in $libs; do
    for d in $ldirs; do
        case $d in /*) p=$d/lib$l.a ;; *) p=$cwd/$d/lib$l.a ;; esac
        test -e "$p" || continue
        case $(realpath -m "$p") in "$rroot"/*) arcs="$arcs $p" ;; *) for dd in ${UNITS_DEPS:-}; do
            # (a port this one builds on, UNITS_DEPS "name=stage=root=rec": its archive installed in its stage)
            n=${dd%%=*} r1=${dd#*=}; st=${r1%%=*} r2=${r1#*=}; case $(realpath -m "$p") in "$(realpath -m "$st")"/*) deparcs="$deparcs $n=$r2=$(basename "$p")" ;; esac
        done ;; esac
        break
    done
done
rel () { case $1 in /*) p=$1 ;; *) p=$cwd/$1 ;; esac; p=$(realpath -m "$p"); echo "${p#"$(realpath -m "$root")"/}"; }
for o in $objs; do r=$(rel "$o"); echo "-O ${r%.o}"; done
# members P D ROOT REC PREFIX: each member of the archive P, whose objects are in D (under ROOT, REC its
# record) or a folder below, as PREFIX and its unit
members () {
    p=$1 d=$2 mroot=$3 mrec=$4 pre=$5
    # (a member by its name alone: its object in the archive's folder or one below, lib/malloc/...)
    for m in $(ar t "$p"); do
        # (libtool's archive of objects of one name in several folders names the later ones ltN-name.o: GMP's
        # mpz/init.o, mpq/init.o; the member is then the object of those whose bytes it has)
        b=$(echo "${m%.o}" | sed 's/^lt[0-9][0-9]*-//')
        f=$(cd "$mrec/u" && find "$d" -name "$b.cmd")
        # (none there: anywhere in the build, the bytes deciding as below: GnuTLS's libgnutls.a takes in
        # gl/'s libgnu.la, a folder beside lib/, libgnu_la-arpa_inet.o)
        test -n "$f" || f=$(cd "$mrec/u" && find . -name "$b.cmd")
        if test $(echo "$f" | grep -c .) -gt 1; then
            t=$(mktemp); ar p "$p" "$m" > "$t"; g=
            for c in $f; do c=${c#./}; cmp -s "$t" "$mroot/${c%.cmd}.o" && g="$g $c"; done
            rm -f "$t"; f=$(echo $g | tr ' ' '\n')
        fi
        test $(echo "$f" | grep -c .) = 1 || { echo "units.sh: $m of $p: not one object of ffcc's: $f" >&2; exit 1; }
        f=${f#./}; echo "$pre${f%.cmd}"
    done
}
seen=
for a in $arcs; do
    # (an archive named twice in the link, GMP's tests: by its path and as ../.libs/libgmp.a: its members once)
    case " $seen " in *" $(rel "$a") "*) continue ;; esac
    seen="$seen $(rel "$a")"
    # (a dependency's archive named by its path in its stage, as libtool writes a -l of a .la: GnuTLS's
    # link of .../gmp/x86_64/stage/usr/local/lib/libgmp.a: as a -l of it, below)
    dep=
    case $a in /*) p=$a ;; *) p=$cwd/$a ;; esac
    for dd in ${UNITS_DEPS:-}; do
        n=${dd%%=*} r1=${dd#*=}; st=${r1%%=*} r2=${r1#*=}
        case $(realpath -m "$p") in "$(realpath -m "$st")"/*) dep="$n=$r2=$(basename "$p")" ;; esac
    done
    if test -n "$dep"; then case " $deparcs " in *" $dep "*) ;; *) deparcs="$deparcs $dep" ;; esac; continue; fi
    d=$(dirname "$(rel "$a")")
    # (libtool's archive, .libs/liblzma.a: its members are of the folder above)
    case $d in */.libs) d=${d%/.libs} ;; .libs) d=. ;; esac
    case $a in /*) p=$a ;; *) p=$cwd/$a ;; esac
    members "$p" "$d" "$root" "$rec" ""
done
# (a dependency's archive: the one of its name its reference build made, its members of its record, each unit
# @name/unit: nettle's -lgmp, GMP's .libs/libgmp.a)
dseen=
for x in $deparcs; do
    case " $dseen " in *" $x "*) continue ;; esac
    dseen="$dseen $x"
    n=${x%%=*} r1=${x#*=}; droot=${r1%%=*} r2=${r1#*=}; drec=${r2%%=*} an=${r2#*=}
    p=$(find "$droot" -name "$an" -path '*/.libs/*' | head -1)
    test -n "$p" || p=$(find "$droot" -name "$an" | head -1)
    test -n "$p" || { echo "units.sh: no $an in $droot" >&2; exit 1; }
    d=$(dirname "${p#"$droot"/}"); case $d in */.libs) d=${d%/.libs} ;; .libs) d=. ;; esac
    members "$p" "$d" "$droot" "$drec" "@$n/"
done

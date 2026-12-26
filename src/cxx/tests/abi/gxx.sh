#!/bin/sh
# gxx.sh TARGET GXX OUTDIR: the g++ side of the C++ ABI test (tests/abi/gxx.cc) as a page of asm in ff,
# OUTDIR/gxx.ff: g++ -S as ../compiler/progs/abi/run.sh builds its gcc side (no pic, no unwind tables,
# riscv64 without relaxation), then s2ff. Needs the dev shell (arm's and aarch64's binutils).
set -e
t=$1 cc=$2 o=$3
here=$(cd "$(dirname "$0")" && pwd)
c=$here/../../../compiler
mkdir -p "$o"
case $t in
arm) x=armv7l-unknown-linux-gnueabihf-; s2ff=s2ff-arm.pl; src=s; asl=; dopt="-r -t"; gf=-mfp16-format=ieee;;
aarch64) x=aarch64-unknown-linux-gnu-; s2ff=s2ff-aarch64.pl; src=Ls; asl=-Wa,-L; dopt="-r -t -M no-aliases"; gf=-fno-section-anchors;;
x86_64) x=$(command -v x86_64-unknown-linux-gnu-objdump > /dev/null && echo x86_64-unknown-linux-gnu- || :); s2ff=s2ff.pl; src=s; asl=; dopt="-w"; gf=;;
riscv64) x=riscv64-unknown-linux-gnu-; s2ff=s2ff.pl; src=s; asl=-mno-relax; dopt="-M no-aliases"; gf="-march=rv64imafd_zicsr_zifencei -mno-relax -mcmodel=medany -mno-explicit-relocs -fno-section-anchors";;
*) echo "gxx.sh: no ABI test for $t"; exit 1;;
esac
"$cc" -std=gnu++17 -O1 $gf -fno-pic -fno-exceptions -fno-rtti -fno-asynchronous-unwind-tables -fno-unwind-tables -S "$here/gxx.cc" -o "$o/gxx.s"
test $src = s || perl "$c/gen/$s2ff" --locals "$o/gxx.s" > "$o/gxx.$src"
"$cc" -c $asl -x assembler "$o/gxx.$src" -o "$o/gxx.o"
{ ${x}objdump -d $dopt "$o/gxx.o" && case $t in aarch64) ${x}objdump --dwarf=frames "$o/gxx.o" ;; arm) ${x}readelf -u "$o/gxx.o" ;; esac; } > "$o/gxx.dump"
perl "$c/gen/$s2ff" --page 'abi gxx' "$o/gxx.$src" "$o/gxx.dump" > "$o/gxx.ff.txt"
perl "$c/gen/fftext.pl" ff "$o/gxx.ff.txt" > "$o/gxx.ff"

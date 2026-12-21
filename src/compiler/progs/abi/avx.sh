#!/bin/sh
# avx.sh MODE OUTDIR: the ABI of AVX code on x86_64 (avx.h): avx_gcc.c by
# gcc -mavx (MODE avx) or -mavx512f (avx512) and s2ff, avx_main.c by c2ff,
# their functions marked MODE, both by ttpc into one
# program. avx: run natively, every check must say ok. avx512 (no CPU or
# qemu here runs it): the program's instructions checked instead, ttpc's
# loads of zmm arguments, its stores of zmm results and of zmm parameters,
# as gcc's code passes them. Needs the dev shell and stage2 as TTPC.
set -e
m=$1 o=$2
here=$(cd "$(dirname "$0")" && pwd)
c=$here/../..
mkdir -p "$o"
cc=$GLIBC_CC_x86_64; x=$(command -v x86_64-unknown-linux-gnu-objdump > /dev/null && echo x86_64-unknown-linux-gnu- || :)
# (avx512: -g, the section headers objdump reads)
case $m in avx) mf=-mavx; df=; g=;; avx512) mf=-mavx512f; df=-DAVX512; g=-g;; *) echo "avx.sh: avx or avx512"; exit 1;; esac
ulimit -v 8000000
"$cc" -O1 $mf $df -fno-pic -fno-asynchronous-unwind-tables -fno-unwind-tables -S "$here/avx_gcc.c" -o "$o/avx_gcc.s"
"$cc" -c -x assembler "$o/avx_gcc.s" -o "$o/avx_gcc.o"
${x}objdump -d -w "$o/avx_gcc.o" > "$o/avx_gcc.dump"
# (gcc's functions marked: the word before asm)
perl "$c/gen/s2ff.pl" --page 'avx gcc' "$o/avx_gcc.s" "$o/avx_gcc.dump" | perl -pe 'if (/^  [fgr]_[a-z0-9_]+:$/) { $_ .= "    '$m'\n" }' > "$o/avx_gcc.ff.txt"
perl "$c/gen/fftext.pl" ff "$o/avx_gcc.ff.txt" > "$o/avx_gcc.ff"
timeout 60 "$C2FF_CLANG" -x c $df -Xclang -ast-dump=json -fsyntax-only --target=x86_64-linux-gnu -std=gnu11 -w -I"$here" "$here/avx_main.c" > "$o/avx_main.json"
# (ttpc's functions marked: the word first under the name)
timeout 120 perl "$c/gen/c2ff.pl" --target x86_64 --program avxtest --start "$o/avx_main.json=$here/avx_main.c" -- main $(grep -o "^[a-z0-9_ ]* \(cb_[a-z0-9_]*\) (" "$here/avx_main.c" | sed "s/.* \(cb_[a-z0-9_]*\) (/\1/") 2> "$o/avx_main.c2ff.err" | sed -e '/^include$/,+1d' \
  | perl -pe 'if (/^(main|cb_[a-z0-9_]+):$/) { $_ .= "  '$m'\n" }' > "$o/avx_main.ff.txt"
perl "$c/gen/fftext.pl" ff "$o/avx_main.ff.txt" > "$o/avx_main.ff"
(cd "$c" && timeout 120 $TTPC --target x86_64 $g shared.ff x86_64gnu.ff "$o/avx_gcc.ff" "$o/avx_main.ff" "$o/avxtest" > "$o/avxtest.lst")
s=0
if test $m = avx; then
  timeout 20 "$o/avxtest" > "$o/avxtest.out" || s=$?
  cat "$o/avxtest.out"
else
  # (main's call of f_y16: x in ymm0, y in zmm1; r_y16's result stored from zmm0, cb_r_y16's loaded into it;
  # cb_y16's parameters kept, zmm1 at 64 and zmm7 at 448; gcc's f_y16 takes zmm1)
  ${x}objdump -d -w "$o/avxtest" > "$o/avxtest.dump"
  for p in 'vmovdqu64 0x0(%r11,%riz,1),%zmm1' 'vmovdqu 0x0(%r11,%riz,1),%ymm0' 'vmovdqu64 %zmm0,0x0(%r11,%riz,1)' 'vmovdqu64 0x0(%rax,%riz,1),%zmm0' 'vmovdqu64 %zmm1,0x40(%rsp)' 'vmovdqu64 %zmm7,0x1c0(%rsp)'; do
    if grep -qF "$p" "$o/avxtest.dump"; then echo "ok ttpc's code has $p"; else echo "FAIL ttpc's code lacks $p"; s=1; fi
  done
  grep -qF '%zmm1' "$o/avx_gcc.dump" && echo "ok gcc's code takes zmm1" || { echo "FAIL gcc's code takes no zmm1"; s=1; }
fi
echo "abi-$m: exit $s"
test $s -eq 0

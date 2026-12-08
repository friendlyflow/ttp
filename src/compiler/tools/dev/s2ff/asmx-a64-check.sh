#!/bin/sh
# asmx-a64-check.sh BUILD: asmx.c's aarch64 text reader (asmx_a64_line, csema's inline asm) against a64.c's decoding of
# glibc's aarch64 asm objects in BUILD (a glibc in ff of GTARGET=aarch64: its i/*/*.dump and .asm.ff.txt): each
# disassembly line of a form the reader takes (b, b.cond, cbz, cbnz, add, sub, adds, subs, cmp, cmn), read as text,
# against the node a64.c wrote for the same instruction (a branch's target aside; an instruction with a relocation
# aside: objdump's text has no symbol for it). A gcc build of the reader, in /tmp.
set -eu
B=$1; D=$(cd "$(dirname "$0")" && pwd); T=$(mktemp -d)
cp "$D"/*.c "$T"/
sed -i 's/^int main (int argc, char \*\*argv) { return s2ff_main (argc, argv); }/int main2 (int argc, char **argv) { return s2ff_main (argc, argv); }/' "$T/shim.c"
cat > "$T/t.c" <<'C'
#include <stdio.h>
#include <string.h>
char *asmx_a64_line (char *line);
char *asmx_a64_error (void);
int main (void) { char buf[512]; while (fgets (buf, sizeof buf, stdin)) { char *r; buf[strlen (buf) - 1] = 0; r = asmx_a64_line (buf); if (r) printf ("%s", r); else printf ("ERR %s\n", asmx_a64_error ()); printf ("--\n"); } return 0; }
C
gcc -O1 -w -o "$T/t" "$T/shim.c" "$T/asmx.c" "$T/t.c"
python3 - "$B" "$T/t" <<'PY'
import sys, re, glob, os, subprocess
B, T = sys.argv[1], sys.argv[2]
SKIP = {'asm', 'comment', 'line'}
def tree(path):
    root = ('', []); stack = [(-1, root)]
    for l in open(path).read().split('\n'):
        if not l.strip(): continue
        d = (len(l) - len(l.lstrip(' '))) // 2
        n = (l.strip(), [])
        while stack[-1][0] >= d: stack.pop()
        stack[-1][1][1].append(n); stack.append((d, n))
    return root
def nodes(path):
    out = []
    def flat(kids):
        for w, k in kids:
            if w.endswith(':'): flat(k); continue
            if w in SKIP or w.startswith('cfi'): continue
            out.append((w, [x[0] for x in k]))
    def walk(n):
        if n[1] and n[1][0][0] == 'asm': flat(n[1][1:]); return
        for c in n[1]: walk(c)
    walk(tree(path)); return out
pairs = []
for dump in sorted(glob.glob(os.path.join(B, 'i', '*', '*.dump'))):
    ff = dump[:-5] + '.asm.ff.txt'
    if not os.path.exists(ff): continue
    allines = open(dump).read().split('\n')
    ins = []
    for k, l in enumerate(allines):
        if re.match(r'^\s+[0-9a-f]+:\t[0-9a-f]{8} \t', l):
            # (an instruction with a relocation, the next line's: its operand is a symbol objdump's text has not)
            rel = k + 1 < len(allines) and re.match(r'^\s+[0-9a-f]+: R_', allines[k + 1])
            ins.append(('RELOC ' if rel else '') + l)
    nd = nodes(ff)
    if len(ins) != len(nd): continue
    for line, (w, kids) in zip(ins, nd):
        if line.startswith('RELOC '): continue
        txt = re.sub(r'\s*//.*$', '', line.split('\t', 2)[2].strip())
        if not re.match(r'^(b(\.[a-z]+)?|cbn?z|adds?|subs?|cmp|cmn)\s', txt + ' '): continue
        pairs.append((os.path.basename(dump), re.sub(r'\s[0-9a-f]+ <[^>]+>$', ' LABEL', txt), w, kids))
r = subprocess.run([T], input=''.join(p[1] + '\n' for p in pairs), capture_output=True, text=True).stdout.split('--\n')
same = differ = untaken = 0
for (f, txt, w, kids), out in zip(pairs, r):
    if out.startswith('ERR'):
        untaken += 1
        if os.environ.get('SHOW'): print('refused: %s | a64 %s %s' % (txt, w, kids))
        continue
    l = out.rstrip('\n').split('\n'); rw = l[0]; rk = [x[2:] for x in l[1:] if not x.startswith('    ')]
    if rw == w and rk == kids: same += 1
    else:
        differ += 1
        if differ <= 10: print('asmx-a64-check: %s: %s: reader %s %s, a64 %s %s' % (f, txt, rw, rk, w, kids))
print('asmx-a64-check: %d the same, %d not, %d the reader does not take' % (same, differ, untaken))
sys.exit(1 if differ else 0)
PY

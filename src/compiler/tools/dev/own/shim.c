/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* the native dev shim: libc in place of tools/rt.ff, tools/c.ff's cp_*,
   fftree.ff's reader, hash and writer and own/shim.ff.txt */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <ctype.h>
struct node { unsigned char hash[32]; long count; long room; struct node **kids; long len; unsigned char *text; };
void *alloc (long n) { void *p = calloc (1, n ? n : 1); if (!p) { fputs ("out of memory\n", stderr); exit (1); } return p; }
long cp_write (int fd, unsigned char *p, long n) { long r = write (fd, p, n); return r < 0 ? -errno : r; }
long cp_create (char *path) { long fd = open (path, O_WRONLY | O_CREAT | O_TRUNC, 0666); return fd < 0 ? -errno : fd; }
long cp_readlink (char *path, unsigned char *buf, long room) { long r = readlink (path, (char *) buf, room); return r < 0 ? -errno : r; }
void cp_exit (int s) { exit (s); }
long s2_open (char *path) { long fd = open (path, O_RDONLY); return fd < 0 ? -errno : fd; }
long s2_exists (char *path) { long fd = open (path, O_PATH); return fd < 0 ? -errno : fd; }
long s2_read (long fd, unsigned char *buf, long n) { long r = read (fd, buf, n); return r < 0 ? -errno : r; }
long s2_close (long fd) { return close (fd); }

static void add (struct node *n, struct node *k)
{
  if (n->count >= n->room) { n->room = n->count * 2 + 4; n->kids = realloc (n->kids, n->room * sizeof *n->kids); }
  n->kids[n->count++] = k;
}
/* FF.pm's read_txt (its unescape and its messages) */
struct node *ow_read_txt (unsigned char *p, long n, char *name)
{
  struct node *root = alloc (sizeof *root), **stack = alloc ((n / 2 + 2) * sizeof *stack);
  long at = 0, line = 0, top = 0;
  root->text = alloc (1);
  while (at < n) {
    long e = at, ind = 0, d, i;
    unsigned char *t;
    struct node *x;
    while (e < n && p[e] != '\n') e++;
    line++;
    if (e == at) { fprintf (stderr, "ff: empty line at %s:%ld\n", name, line); exit (255); }
    while (at + ind < e && p[at + ind] == ' ') ind++;
    if (ind % 2) { fprintf (stderr, "ff: odd indent at %s:%ld\n", name, line); exit (255); }
    d = ind / 2;
    if (d > top) { fprintf (stderr, "ff: indent jumps at %s:%ld\n", name, line); exit (255); }
    x = alloc (sizeof *x);
    t = alloc (e - at - ind + 1);
    x->text = t;
    if (e - at - ind == 2 && p[at + ind] == '\\' && p[at + ind + 1] == 'e') x->len = 0;
    else for (i = at + ind; i < e; i++) {
      if (p[i] != '\\') { t[x->len++] = p[i]; continue; }
      i++;
      if (i < e && p[i] == '\\') t[x->len++] = '\\';
      else if (i < e && p[i] == 'n') t[x->len++] = '\n';
      else if (i + 2 < e && p[i] == 'x' && isxdigit (p[i + 1]) && isxdigit (p[i + 2])) { char h[3] = { p[i + 1], p[i + 2], 0 }; t[x->len++] = strtol (h, 0, 16); i += 2; }
      else { fprintf (stderr, "ff: bad escape \\%c at %s:%ld\n", i < e ? p[i] : ' ', name, line); exit (255); }
    }
    if (d) add (stack[d - 1], x); else add (root, x);
    stack[d] = x;
    top = d + 1;
    at = e + 1;
  }
  return root;
}
static struct node *rd (unsigned char **p, unsigned char *end)
{
  struct node *n = alloc (sizeof *n); long c, i;
  if (*p + 33 > end) { fprintf (stderr, "ff: truncated node\n"); exit (255); }
  memcpy (n->hash, *p, 32); *p += 32; c = *(*p)++;
  for (i = 0; i < c; i++) add (n, rd (p, end));
  n->len = *(*p)++; n->text = *p; *p += n->len;
  return n;
}
struct node *ow_read_ff (unsigned char *p, long n) { return rd (&p, p + n); }

/* sha256 */
static const uint32_t K[64] = {0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
#define R(x,n) (((x)>>(n))|((x)<<(32-(n))))
static void blk (uint32_t *h, const unsigned char *p)
{
  uint32_t w[64], a,b,c,d,e,f,g,hh; int i;
  for (i=0;i<16;i++) w[i]=(uint32_t)p[4*i]<<24|p[4*i+1]<<16|p[4*i+2]<<8|p[4*i+3];
  for (;i<64;i++) w[i]=w[i-16]+(R(w[i-15],7)^R(w[i-15],18)^(w[i-15]>>3))+w[i-7]+(R(w[i-2],17)^R(w[i-2],19)^(w[i-2]>>10));
  a=h[0];b=h[1];c=h[2];d=h[3];e=h[4];f=h[5];g=h[6];hh=h[7];
  for (i=0;i<64;i++){uint32_t t1=hh+(R(e,6)^R(e,11)^R(e,25))+((e&f)^(~e&g))+K[i]+w[i];uint32_t t2=(R(a,2)^R(a,13)^R(a,22))+((a&b)^(a&c)^(b&c));hh=g;g=f;f=e;e=d+t1;d=c;c=b;b=a;a=t1+t2;}
  h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;h[5]+=f;h[6]+=g;h[7]+=hh;
}
static void sha (const unsigned char *p, long n, unsigned char *out)
{
  uint32_t h[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
  unsigned char b[128]; long i=0, r; uint64_t bits=(uint64_t)n*8;
  for (;i+64<=n;i+=64) blk(h,p+i);
  r=n-i; memcpy(b,p+i,r); b[r++]=0x80;
  if (r>56){memset(b+r,0,64-r);blk(h,b);r=0;}
  memset(b+r,0,56-r); for(i=0;i<8;i++) b[56+i]=bits>>(56-8*i); blk(h,b);
  for(i=0;i<8;i++){out[4*i]=h[i]>>24;out[4*i+1]=h[i]>>16;out[4*i+2]=h[i]>>8;out[4*i+3]=h[i];}
}
/* FF.pm's rehash: a first child header: (ffown's log) is left out of its parent's hash */
void ow_hash (struct node *n)
{
  long i, j = 0; unsigned char *buf = malloc (n->count * 32 + 32);
  for (i = 0; i < n->count; i++) {
    ow_hash (n->kids[i]);
    if (i == 0 && n->kids[0]->len == 7 && !memcmp (n->kids[0]->text, "header:", 7)) continue;
    memcpy (buf + 32 * j, n->kids[i]->hash, 32); j++;
  }
  sha (n->text, n->len, buf + 32 * j);
  sha (buf, 32 * j + 32, n->hash);
  free (buf);
}
static void emit (FILE *f, struct node *n)
{
  long i;
  if (n->count > 255) { fprintf (stderr, "ff: %.*s has %ld children (max 255)\n", (int) n->len, n->text, n->count); exit (255); }
  if (n->len > 255) { fprintf (stderr, "ff: %.*s is %ld bytes (max 255)\n", (int) n->len, n->text, n->len); exit (255); }
  fwrite (n->hash, 1, 32, f); fputc ((int) n->count, f);
  for (i = 0; i < n->count; i++) emit (f, n->kids[i]);
  fputc ((int) n->len, f); fwrite (n->text, 1, n->len, f);
}
static void wtxt (FILE *f, struct node *n, int d)
{
  long i;
  for (i = 0; i < d; i++) fputs ("  ", f);
  if (!n->len) fputs ("\\e", f);
  for (i = 0; i < n->len; i++) {
    unsigned c = n->text[i];
    if (c == '\\') fputs ("\\\\", f);
    else if (c == '\n') fputs ("\\n", f);
    else if (c < 32 || c == 127 || (c == ' ' && (i == 0 || i == n->len - 1))) fprintf (f, "\\x%02x", c);
    else fputc (c, f);
  }
  fputc ('\n', f);
  for (i = 0; i < n->count; i++) wtxt (f, n->kids[i], d + 1);
}
/* the tree into path: its text (the top nodes), else its .ff */
void ow_write (struct node *root, char *path, long txt)
{
  FILE *f = fopen (path, "wb");
  long i;
  if (!f) { fprintf (stderr, "ffown: cannot write %s\n", path); exit (1); }
  if (txt) for (i = 0; i < root->count; i++) wtxt (f, root->kids[i], 0);
  else { ow_hash (root); emit (f, root); }
  fclose (f);
}
int ffown_main (int, char **);
int main (int argc, char **argv) { return ffown_main (argc, argv); }

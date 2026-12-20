/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* opt.c: dev source of tools/ffopt.ff, the optimiser of ttpc -O2 (lane S5).
   ttpc -O2 --optimiser PATH runs it as a child: ttpc records the code of a
   function's body as its C layer makes it (gen/patches/s5rec.pl), sends the
   records on ffopt's stdin, and makes the code of the records ffopt answers
   on its stdout, in their order. M0: every record read, checked and
   written back as it came (the plumbing); the optimiser's passes follow.

   A message: its length in bytes (a word), then its records; each record
   is a multiple of 8 bytes, its words 8 bytes, the low byte first:

     1  a primitive of the C layer: 1, its name (ttpc's pointer), its count,
        its 3 numbers, its string (ttpc's pointer, 0 if none), the name's
        length, the string's length + 1 (0 if none); then the name and the
        string, each with a NUL and NULs to a multiple of 8
     4  the same, its first number the number of a label (its address there)
     2  a label: 2, its number
     3  a row of -g's lines: 3, its node, its bit 0, the C place (2 words)
     5  bytes of the code as they are: 5, their count, them, NULs to 8
     6  bytes skipped: 6, their count

   ttpc reads the answer the same way; a pointer of ttpc's that ffopt
   answers is only a hint (ttpc takes it where its string is the one
   sent). */

/* the runtime: tools/rt.ff's alloc, tools/c.ff's cp_*, the page's own op_read (opt/shim.ff.txt; the dev build's shim.c) */
void *alloc (long n);
long cp_write (int fd, unsigned char *p, long n);
void cp_exit (int status);
long op_read (long fd, unsigned char *buf, long n);

static long slen (char *s) { long n = 0; while (s[n]) n++; return n; }
static void stop (char *m)
{
  cp_write (2, (unsigned char *) "ffopt: ", 7);
  cp_write (2, (unsigned char *) m, slen (m));
  cp_write (2, (unsigned char *) "\n", 1);
  cp_exit (1);
}

/* ---- words, low byte first */
static long rd_word (unsigned char *b)
{
  unsigned long w = 0;
  long i = 7;
  while (i >= 0) { w = (w << 8) | b[i]; i--; }
  return (long) w;
}
static void put_word (unsigned char *b, long v)
{
  unsigned long w = (unsigned long) v;
  long i = 0;
  while (i < 8) { b[i] = (unsigned char) (w & 255); w = w >> 8; i++; }
}
static long pad8 (long n) { return (n + 7) & ~7L; }

/* ---- buffers that grow (alloc has no free: the old one stays, the new is twice the need) */
struct buf { unsigned char *p; long room; };
static void need (struct buf *b, long n)
{
  if (n <= b->room) return;
  b->room = 2 * n;
  b->p = alloc (b->room);
}

/* ---- the records */
struct rec {
  long kind;
  long w[8];             /* the words after the kind */
  unsigned char *bytes;  /* the name and the string (1, 4), or the bytes (5), in the message read */
  long nbytes;           /* their room there */
};
static struct rec **recs;   /* each kept for the next message */
static long nrec, rooms;
static struct rec *add_rec (void)
{
  if (nrec == rooms) {
    long n = rooms ? 2 * rooms : 1024, i = 0;
    struct rec **r = alloc (n * (long) sizeof (struct rec *));
    while (i < nrec) { r[i] = recs[i]; i++; }
    while (i < n) { r[i] = alloc ((long) sizeof (struct rec)); i++; }
    recs = r; rooms = n;
  }
  return recs[nrec++];
}

/* the words of each kind after it, and its bytes past them */
static long nwords (long kind)
{
  if (kind == 1 || kind == 4) return 8;
  if (kind == 2 || kind == 6) return 1;
  if (kind == 3) return 4;
  if (kind == 5) return 1;
  return -1;
}
static long room_of (struct rec *r)
{
  if (r->kind == 1 || r->kind == 4) return pad8 (r->w[6] + 1) + (r->w[7] ? pad8 (r->w[7]) : 0);
  if (r->kind == 5) return pad8 (r->w[0]);
  return 0;
}

/* the records of a message's n bytes at m */
static void parse (unsigned char *m, long n)
{
  long at = 0;
  nrec = 0;
  while (at < n) {
    struct rec *r = add_rec ();
    long k, i = 0;
    if (n - at < 8) stop ("a record cut short");
    r->kind = rd_word (m + at);
    k = nwords (r->kind);
    if (k < 0) stop ("a record of an unknown kind");
    at += 8;
    if (n - at < 8 * k) stop ("a record cut short");
    while (i < k) { r->w[i] = rd_word (m + at); at += 8; i++; }
    if ((r->kind == 1 || r->kind == 4) && (r->w[6] < 0 || r->w[6] > 255 || r->w[7] < 0 || r->w[7] > 65536))
      stop ("a primitive's name or string of a length out of range");
    if (r->kind == 5 && (r->w[0] < 0 || r->w[0] > 1048576)) stop ("bytes of a count out of range");
    r->nbytes = room_of (r);
    if (n - at < r->nbytes) stop ("a record cut short");
    r->bytes = m + at;
    if ((r->kind == 1 || r->kind == 4) && (r->bytes[r->w[6]] != 0 || (r->w[7] && r->bytes[pad8 (r->w[6] + 1) + r->w[7] - 1] != 0)))
      stop ("a primitive's name or string without its NUL");
    at += r->nbytes;
  }
}

/* the records as a message: its length, then them */
static long emit_msg (struct buf *out)
{
  long n = 0, i = 0, at;
  while (i < nrec) { n += 8 + 8 * nwords (recs[i]->kind) + recs[i]->nbytes; i++; }
  need (out, n + 8);
  put_word (out->p, n);
  at = 8;
  i = 0;
  while (i < nrec) {
    struct rec *r = recs[i];
    long k = nwords (r->kind), j = 0;
    put_word (out->p + at, r->kind); at += 8;
    while (j < k) { put_word (out->p + at, r->w[j]); at += 8; j++; }
    j = 0;
    while (j < r->nbytes) { out->p[at + j] = r->bytes[j]; j++; }
    at += r->nbytes;
    i++;
  }
  return n + 8;
}

/* ---- the pipes */
static long get (unsigned char *b, long n)   /* n bytes of stdin at b; fewer only at its end */
{
  long got = 0;
  while (got < n) {
    long r = op_read (0, b + got, n - got);
    if (r < 0) stop ("its input cannot be read");
    if (r == 0) break;
    got += r;
  }
  return got;
}
static void put (unsigned char *b, long n)
{
  long done = 0;
  while (done < n) {
    long r = cp_write (1, b + done, n - done);
    if (r <= 0) stop ("its output cannot be written");
    done += r;
  }
}

int ffopt_main (int argc, char **argv)
{
  struct buf in = { 0, 0 }, out = { 0, 0 };
  unsigned char head[8];
  if (argc != 1) stop ("no arguments: ttpc -O2 runs it, the records on its stdin, its answer on its stdout (tools/dev/opt/opt.c)");
  while (1) {
    long n, got = get (head, 8);
    if (got == 0) return 0;
    if (got < 8) stop ("a message cut short");
    n = rd_word (head);
    if (n < 0 || n > 1073741824 || (n & 7)) stop ("a message of a length out of range");
    need (&in, n + 8);
    if (get (in.p, n) < n) stop ("a message cut short");
    parse (in.p, n);
    n = emit_msg (&out);
    put (out.p, n);
  }
}

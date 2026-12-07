/* fieldenum's second unit: a tagged enum declared in a struct's field, its
   last constant of the first unit's name and another value.
   Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
   software under the GNU General Public License, version 3; no warranty.  */
typedef struct { enum sequence { SEQ_CONTROL, SEQ_UNCOMPRESSED_1, SEQ_LZMA, SEQ_COPY } sequence; enum sequence next_sequence; } dec2;
static __attribute__((noinline)) void b_set (dec2 *c) { c->sequence = SEQ_COPY; c->next_sequence = SEQ_LZMA; }
int b_run (int x) { dec2 c = { SEQ_CONTROL, SEQ_CONTROL }; b_set (&c); return (int) c.sequence * 10 + (int) c.next_sequence + x; }

/* A function whose body has fewer than 255 statements but more than its
   node holds beside its type, parameters and comment (OpenSSL's
   curve25519.c fe51_tobytes, 253 beside 4: fftext "has 257 children"):
   csema puts the body in one layer, 0:. Functions of 246 to 254
   statements, each written on one line (one line node).
   Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
   software under the GNU General Public License, version 3; no warranty.  */
#include <stdio.h>
#define S(k) x = x * 3 + (k) + *p;
#define S10(k) S(k) S(k+1) S(k+2) S(k+3) S(k+4) S(k+5) S(k+6) S(k+7) S(k+8) S(k+9)
#define S100(k) S10(k) S10(k+10) S10(k+20) S10(k+30) S10(k+40) S10(k+50) S10(k+60) S10(k+70) S10(k+80) S10(k+90)
static unsigned f246 (const unsigned *p, unsigned x) { S100(0) S100(100) S10(200) S10(210) S10(220) S10(230) S(240) S(241) S(242) S(243) S(244) S(245) return x; }
static unsigned f247 (const unsigned *p, unsigned x) { S100(0) S100(100) S10(200) S10(210) S10(220) S10(230) S(240) S(241) S(242) S(243) S(244) S(245) S(246) return x; }
static unsigned f248 (const unsigned *p, unsigned x) { S100(0) S100(100) S10(200) S10(210) S10(220) S10(230) S(240) S(241) S(242) S(243) S(244) S(245) S(246) S(247) return x; }
static unsigned f249 (const unsigned *p, unsigned x) { S100(0) S100(100) S10(200) S10(210) S10(220) S10(230) S(240) S(241) S(242) S(243) S(244) S(245) S(246) S(247) S(248) return x; }
static unsigned f250 (const unsigned *p, unsigned x) { S100(0) S100(100) S10(200) S10(210) S10(220) S10(230) S10(240) return x; }
static unsigned f251 (const unsigned *p, unsigned x) { S100(0) S100(100) S10(200) S10(210) S10(220) S10(230) S10(240) S(250) return x; }
static unsigned f252 (const unsigned *p, unsigned x) { S100(0) S100(100) S10(200) S10(210) S10(220) S10(230) S10(240) S(250) S(251) return x; }
static unsigned f253 (const unsigned *p, unsigned x) { S100(0) S100(100) S10(200) S10(210) S10(220) S10(230) S10(240) S(250) S(251) S(252) return x; }
static unsigned f254 (const unsigned *p, unsigned x) { S100(0) S100(100) S10(200) S10(210) S10(220) S10(230) S10(240) S(250) S(251) S(252) S(253) return x; }
int main (void)
{
  unsigned v = 7;
  printf ("%u\n", f246 (&v, 246));
  printf ("%u\n", f247 (&v, 247));
  printf ("%u\n", f248 (&v, 248));
  printf ("%u\n", f249 (&v, 249));
  printf ("%u\n", f250 (&v, 250));
  printf ("%u\n", f251 (&v, 251));
  printf ("%u\n", f252 (&v, 252));
  printf ("%u\n", f253 (&v, 253));
  printf ("%u\n", f254 (&v, 254));
  return 0;
}

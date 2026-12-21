/* avx_main.c — ttpc's side of the avx ABI test (avx.h): by c2ff, its
   functions and function types marked avx (avx512) by avx.sh */
#include "avx.h"
#define MK(n) { n, n + 1, n + 2, n + 3, n + 4, n + 5, n + 6, n + 7 }
static int fails;
static int len (const char *s) { int n = 0; while (s[n]) n++; return n; }
static void check (int ok, const char *name)
{ if (ok) g_write ("ok ", 3); else { g_write ("FAIL ", 5); fails++; }
  g_write (name, len (name)); g_write ("\n", 1); }
int cb_y8 (int a, y8 x, int b, y8 y) { return a + 2 * YW8 (x) + 3 * b + 4 * YW8 (y); }
int cb_y8n (y8 a, y8 b, y8 c, y8 d, y8 e, y8 f, y8 g, y8 h, y8 i, int j)
{ return YW8 (a) + 2 * YW8 (b) + 3 * YW8 (c) + 4 * YW8 (d) + 5 * YW8 (e) + 6 * YW8 (f) + 7 * YW8 (g) + 8 * YW8 (h) + 9 * YW8 (i) + 10 * j; }
y8 cb_r_y8 (int a) { y8 r = { a, a + 1, a + 2, a + 3, a + 4, a + 5, a + 6, a + 7 }; return r; }
#ifdef AVX512
int cb_y16 (int a, y8 x, y16 y) { return a + 2 * YW8 (x) + 3 * YW16 (y); }
y16 cb_r_y16 (int a) { y16 r = { a, a + 1, a + 2, a + 3, a + 4, a + 5, a + 6, a + 7, a + 8, a + 9, a + 10, a + 11, a + 12, a + 13, a + 14, a + 15 }; return r; }
#endif
int main (void)
{
  /* (gcc's functions whose result is not an int through pointers of their type: ff knows an asm function's result as a word) */
  y8 (*p_r_y8) (int) = r_y8;
  y8 u = { 1, 2, 3, 4, 5, 6, 7, 8 }, w = { 10, 20, 30, 40, 50, 60, 70, 80 };
  check (f_y8 (3, u, 4, w) == 3 + 2 * 372 + 12 + 4 * 3720, "a 32-byte vector in ymm");
  y8 a1 = MK (1), a2 = MK (2), a3 = MK (3), a4 = MK (4), a5 = MK (5), a6 = MK (6), a7 = MK (7), a8 = MK (8), a9 = MK (9);
  check (f_y8n (a1, a2, a3, a4, a5, a6, a7, a8, a9, 10) == 32200, "32-byte vectors past ymm7");
  y8 r8 = p_r_y8 (3);
  check (r8[0] == 3 && r8[3] == 6 && r8[7] == 10, "a 32-byte vector result in ymm0");
  check (g_y8 () == 3 + 2 * 372 + 12 + 4 * 3720, "gcc calls ttpc: a 32-byte vector in ymm");
  check (g_y8n () == 32200, "gcc calls ttpc: 32-byte vectors past ymm7");
  check (g_r_y8 () == 500, "gcc calls ttpc: a 32-byte vector result in ymm0");
#ifdef AVX512
  y16 (*p_r_y16) (int) = r_y16;
  y16 z = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
  check (f_y16 (3, u, z) == 3 + 2 * 372 + 3 * 2856, "a 64-byte vector in zmm");
  y16 r16 = p_r_y16 (3);
  check (r16[0] == 3 && r16[8] == 11 && r16[15] == 18, "a 64-byte vector result in zmm0");
  check (g_y16 () == 3 + 2 * 372 + 3 * 2856, "gcc calls ttpc: a 64-byte vector in zmm");
  check (g_r_y16 () == 3368, "gcc calls ttpc: a 64-byte vector result in zmm0");
#endif
  return fails;
}

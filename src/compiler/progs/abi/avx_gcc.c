/* avx_gcc.c — gcc's side of the avx ABI test (avx.h), by gcc -mavx (-mavx512f) */
#include "avx.h"
int g_write (const char *s, int n)
{ long r; __asm__ volatile ("syscall" : "=a" (r) : "0" (1L), "D" (1L), "S" (s), "d" ((long) n) : "rcx", "r11", "memory"); return r; }
/* (gcc's vectors through memory, volatile: its element moves have forms s2ff has not) */
typedef union { y8 v; int i[8]; } u8;
static int yw8 (y8 x) { volatile u8 u; u.v = x; int s = 0; for (int k = 0; k < 8; k++) s += (2 * k + 1) * u.i[k]; return s; }
static y8 mk8 (int a, int m) { volatile u8 u; for (int k = 0; k < 8; k++) u.i[k] = (a + k) * m; return u.v; }
int f_y8 (int a, y8 x, int b, y8 y) { return a + 2 * yw8 (x) + 3 * b + 4 * yw8 (y); }
int f_y8n (y8 a, y8 b, y8 c, y8 d, y8 e, y8 f, y8 g, y8 h, y8 i, int j)
{ return yw8 (a) + 2 * yw8 (b) + 3 * yw8 (c) + 4 * yw8 (d) + 5 * yw8 (e) + 6 * yw8 (f) + 7 * yw8 (g) + 8 * yw8 (h) + 9 * yw8 (i) + 10 * j; }
y8 r_y8 (int a) { return mk8 (a, 1); }
int g_y8 (void) { return cb_y8 (3, mk8 (1, 1), 4, mk8 (1, 10)); }
int g_y8n (void) { return cb_y8n (mk8 (1, 1), mk8 (2, 1), mk8 (3, 1), mk8 (4, 1), mk8 (5, 1), mk8 (6, 1), mk8 (7, 1), mk8 (8, 1), mk8 (9, 1), 10); }
int g_r_y8 (void) { return yw8 (cb_r_y8 (3)); }
#ifdef AVX512
typedef union { y16 v; int i[16]; } u16;
static int yw16 (y16 x) { volatile u16 u; u.v = x; int s = 0; for (int k = 0; k < 16; k++) s += (2 * k + 1) * u.i[k]; return s; }
static y16 mk16 (int a) { volatile u16 u; for (int k = 0; k < 16; k++) u.i[k] = a + k; return u.v; }
int f_y16 (int a, y8 x, y16 y) { return a + 2 * yw8 (x) + 3 * yw16 (y); }
y16 r_y16 (int a) { return mk16 (a); }
int g_y16 (void) { return cb_y16 (3, mk8 (1, 1), mk16 (1)); }
int g_r_y16 (void) { return yw16 (cb_r_y16 (3)); }
#endif

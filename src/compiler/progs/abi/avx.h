/* avx.h — the ABI of code compiled for AVX on x86_64 (progs/abi/avx.sh):
   gcc's functions by gcc -mavx (-mavx512f with AVX512), ttpc's marked avx
   (avx512) in their ff: a vector of 32 bytes in a ymm register (64 bytes
   in a zmm register under avx512), past ymm7 on the stack, results in
   ymm0 (zmm0), both ways */
int g_write (const char *s, int n);
typedef int y8 __attribute__ ((vector_size (32)));
typedef int y16 __attribute__ ((vector_size (64)));
/* (v a name: c2ff reads (v)[i] as *(v + i)) */
#define YW8(v) (v[0] + 3 * v[1] + 5 * v[2] + 7 * v[3] + 9 * v[4] + 11 * v[5] + 13 * v[6] + 15 * v[7])
#define YW16(v) (YW8 (v) + 17 * v[8] + 19 * v[9] + 21 * v[10] + 23 * v[11] + 25 * v[12] + 27 * v[13] + 29 * v[14] + 31 * v[15])
int f_y8 (int a, y8 x, int b, y8 y);
int f_y8n (y8 a, y8 b, y8 c, y8 d, y8 e, y8 f, y8 g, y8 h, y8 i, int j);
y8 r_y8 (int a);
int cb_y8 (int a, y8 x, int b, y8 y);
int cb_y8n (y8 a, y8 b, y8 c, y8 d, y8 e, y8 f, y8 g, y8 h, y8 i, int j);
y8 cb_r_y8 (int a);
int g_y8 (void);
int g_y8n (void);
int g_r_y8 (void);
#ifdef AVX512
int f_y16 (int a, y8 x, y16 y);
y16 r_y16 (int a);
int cb_y16 (int a, y8 x, y16 y);
y16 cb_r_y16 (int a);
int g_y16 (void);
int g_r_y16 (void);
#endif

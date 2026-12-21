typedef int y8 __attribute__ ((vector_size (32)));
int plain (y8 x) { return x[0]; }
#pragma GCC push_options
#pragma GCC target ("avx2")
int inavx (y8 x) { return x[1]; }
int avx = 3;
#pragma GCC pop_options
__attribute__ ((target ("avx512f"))) int attr512 (y8 x) { return x[2] + avx; }
int proto (y8 x) __attribute__ ((target ("arch=haswell,fma")));
int proto (y8 x) { return x[3]; }
#pragma GCC target ("no-avx")
int noavx (y8 x) { return x[4]; }
#pragma GCC target ("fma")
int withfma (y8 x) { return x[5]; }
#pragma GCC reset_options
int after (y8 x) { return x[6]; }

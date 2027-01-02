static _Alignas (16) char al16[3];
struct s { char c; _Alignas (32) char m[2]; char __attribute__ ((aligned (8))) n; } sv;
static char __attribute__ ((aligned (64))) a64[5];
unsigned long vals[] = { _Alignof (al16), __alignof__ (sv.m), __alignof__ (sv.n), __alignof__ (a64) };
struct __attribute__ ((packed)) p { char c; int m; } vp, *pp;
typedef struct __attribute__ ((packed)) { char c; long m; } tp;
tp vtp;
struct r { char c; int m; };
struct w { char c; struct r in; } __attribute__ ((packed)) vw;
struct pa { char c; int m __attribute__ ((aligned (8))); } __attribute__ ((packed)) vpa;
unsigned long pk[] = { _Alignof (vp.m), __alignof__ (vtp.m), __alignof__ (vw.in), __alignof__ ((pp->m)), __alignof__ (vpa.m) };
unsigned long get (void)
{
  return vals[0] + _Alignof (al16) + __alignof__ (sv.m) + pk[0];
}

/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* csema.c: dev source of tools/csema.ff */
#include "c.h"
#include "cs.h"
/* clang's builtins as a unit uses them (their types as clang declares them), then clang-prelude.h's */
static char *builtins[] = {
  "long __builtin_expect (long, long);",
  "_Bool __atomic_always_lock_free (SZ, const volatile void *);",
  "_Bool __atomic_is_lock_free (SZ, const volatile void *);",
  "int __builtin_constant_p ();",
  "unsigned short __builtin_bswap16 (unsigned short);",
  "unsigned int __builtin_bswap32 (unsigned int);",
  "U64 __builtin_bswap64 (U64);",
  "int __builtin_popcount (unsigned int);", "int __builtin_popcountl (unsigned long);", "int __builtin_popcountll (unsigned long long);",
  "int __builtin_ctz (unsigned int);", "int __builtin_ctzl (unsigned long);", "int __builtin_ctzll (unsigned long long);",
  "int __builtin_clz (unsigned int);", "int __builtin_clzl (unsigned long);", "int __builtin_clzll (unsigned long long);",
  "int __builtin_ffs (int);", "int __builtin_ffsl (long);", "int __builtin_ffsll (long long);",
  "int __builtin_parity (unsigned int);", "int __builtin_parityl (unsigned long);", "int __builtin_parityll (unsigned long long);",
  "void *__builtin_mempcpy (void *, const void *, SZ);", "void *__builtin_memcpy (void *, const void *, SZ);",
  "void *__builtin_memmove (void *, const void *, SZ);", "void *__builtin_memset (void *, int, SZ);",
  "int __builtin_memcmp (const void *, const void *, SZ);", "SZ __builtin_strlen (const char *);",
  "char *__builtin_strcpy (char *, const char *);", "char *__builtin_stpcpy (char *, const char *);",
  "int __builtin_strcmp (const char *, const char *);", "char *__builtin_strchr (const char *, int);",
  "void __atomic_thread_fence (int);", "void __atomic_signal_fence (int);",
  "void *__builtin_alloca (SZ);", "void *__builtin_alloca_with_align (SZ, SZ);",
  "void __builtin_unreachable (void) __attribute__ ((__noreturn__));", "void __builtin_trap (void) __attribute__ ((__noreturn__));",
  "void __builtin_abort (void) __attribute__ ((__noreturn__));",
  "_Bool __builtin_add_overflow ();", "_Bool __builtin_sub_overflow ();", "_Bool __builtin_mul_overflow ();",
  "void __builtin_va_start (VA);", "void __builtin_va_end (VA);", "void __builtin_va_copy (VA);",
  "unsigned long long __builtin_ia32_rdtsc (void);", "__float128 __builtin_fabsf128 (__float128);", "_Float128 __builtin_copysignf128 (_Float128, _Float128);", "_Float128 __builtin_huge_valf128 (void);",
  "int __builtin_signbit ();", "int __builtin_isnan ();", "int __builtin_isinf ();", "int __builtin_isinf_sign ();",
  "int __builtin_isfinite ();", "int __builtin_isnormal ();", "int __builtin_issignaling ();",
  "int __builtin_isless ();", "int __builtin_islessequal ();", "int __builtin_isgreater ();", "int __builtin_isgreaterequal ();",
  "int __builtin_isunordered ();", "int __builtin_islessgreater ();",
  "int __builtin_fpclassify (int, int, int, int, int, ...);",
  "void *__builtin_extract_return_addr (void *);", "void *__builtin_return_address (unsigned int);",
  "void *__builtin_frame_address (unsigned int);", "void *__builtin_thread_pointer (void);",
  "long double __builtin_huge_vall (void);", "double __builtin_huge_val (void);", "float __builtin_huge_valf (void);",
  "long double __builtin_infl (void);", "double __builtin_inf (void);", "float __builtin_inff (void);",
  "float __builtin_fmaf (float, float, float);", "double __builtin_fma (double, double, double);",
  "long double __builtin_fmal (long double, long double, long double);",
  "float __builtin_sqrtf (float);", "double __builtin_sqrt (double);", "long double __builtin_sqrtl (long double);",
  "float __builtin_fabsf (float);", "double __builtin_fabs (double);", "long double __builtin_fabsl (long double);",
  "float __builtin_fmodf (float, float);", "double __builtin_fmod (double, double);", "long double __builtin_fmodl (long double, long double);",
  "float __builtin_remainderf (float, float);", "double __builtin_remainder (double, double);", "long double __builtin_remainderl (long double, long double);",
  "float __builtin_copysignf (float, float);", "double __builtin_copysign (double, double);",
  "long double __builtin_copysignl (long double, long double);",
  "float __builtin_nanf (const char *);", "double __builtin_nan (const char *);", "long double __builtin_nanl (const char *);",
  "float __builtin_nansf (const char *);", "double __builtin_nans (const char *);", "long double __builtin_nansl (const char *);",
  "int __builtin_signbitf (float);", "int __builtin_signbitl (long double);",
  "void __builtin_prefetch (const void *, ...);", "SZ __builtin_object_size (const void *, int);",
  "SZ __builtin_dynamic_object_size (const void *, int);",
  "char *__builtin___strcpy_chk (char *, const char *, SZ);", "char *__builtin___stpcpy_chk (char *, const char *, SZ);",
  "char *__builtin___strcat_chk (char *, const char *, SZ);", "char *__builtin___strncpy_chk (char *, const char *, SZ, SZ);",
  "char *__builtin___stpncpy_chk (char *, const char *, SZ, SZ);", "char *__builtin___strncat_chk (char *, const char *, SZ, SZ);",
  "void *__builtin___memcpy_chk (void *, const void *, SZ, SZ);", "void *__builtin___mempcpy_chk (void *, const void *, SZ, SZ);",
  "void *__builtin___memmove_chk (void *, const void *, SZ, SZ);", "void *__builtin___memset_chk (void *, int, SZ, SZ);", "void *__builtin_assume_aligned (const void *, SZ, ...);",
  "int __builtin___sprintf_chk (char *, int, SZ, const char *, ...);", "int __builtin___snprintf_chk (char *, SZ, int, SZ, const char *, ...);",
  "int __builtin___vsprintf_chk (char *, int, SZ, const char *, VA);", "int __builtin___vsnprintf_chk (char *, SZ, int, SZ, const char *, VA);",
  "int __builtin_classify_type ();", "void __builtin___clear_cache (char *, char *);",
  "float __builtin_floorf (float);", "double __builtin_floor (double);", "float __builtin_ceilf (float);", "double __builtin_ceil (double);",
  "float __builtin_truncf (float);", "double __builtin_trunc (double);", "float __builtin_roundf (float);", "double __builtin_round (double);",
  "float __builtin_roundevenf (float);", "double __builtin_roundeven (double);", "float __builtin_rintf (float);", "double __builtin_rint (double);",
  "float __builtin_nearbyintf (float);", "double __builtin_nearbyint (double);",
  "float __builtin_fmaxf (float, float);", "double __builtin_fmax (double, double);", "float __builtin_fminf (float, float);", "double __builtin_fmin (double, double);",
  "long __builtin_lrintf (float);", "long __builtin_lrint (double);", "long long __builtin_llrintf (float);", "long long __builtin_llrint (double);",
  "long __builtin_lroundf (float);", "long __builtin_lround (double);", "long long __builtin_llroundf (float);", "long long __builtin_llround (double);",
  "extern void __builtin_complex ();",
  "typedef int __csema_mid;",
  "extern int __builtin_va_arg_pack_len (void);", "extern int __builtin_va_arg_pack (void);",
  "extern double __builtin_tgmath ();",
  "__fp16 __builtin_copysignf16 (__fp16, __fp16);", "_Float16 __builtin_huge_valf16 (void);", "unsigned int __builtin_arm_get_fpscr (void);",
  "extern _Bool __builtin_add_overflow_p (unsigned long, unsigned long, unsigned long);",
  "extern _Bool __builtin_mul_overflow_p (unsigned long, unsigned long, long);",
  0
};
static char *stdc[] = {
  "u leading_zeros", "u leading_ones", "u trailing_zeros", "u trailing_ones", "u first_leading_zero", "u first_leading_one",
  "u first_trailing_zero", "u first_trailing_one", "u count_zeros", "u count_ones", "b has_single_bit", "u bit_width",
  "s bit_floor", "s bit_ceil", "r rotate_left", "r rotate_right", 0
};
static char *utypes[] = { "unsigned char", "unsigned short", "unsigned int", "unsigned long", "unsigned long long", 0 };
/* (and unsigned __int128 where ttpc has it: stdbit128.ff.txt; arm none) */
static char *utypes128[] = { "unsigned char", "unsigned short", "unsigned int", "unsigned long", "unsigned long long", "unsigned __int128", 0 };
static char *pick (int c, char *a, char *b) { if (c) return a; return b; }
static void put (unsigned char *b, long *n, char *s, int target)
{
  while (*s) {
    if (s[0] == 'S' && s[1] == 'Z') { put (b, n, pick (target == 3, "unsigned int", "unsigned long"), 0); s += 2; continue; }
    if (s[0] == 'U' && s[1] == '6' && s[2] == '4') { put (b, n, pick (target == 3, "unsigned long long", "unsigned long"), 0); s += 3; continue; }
    if (s[0] == 'V' && s[1] == 'A' && (s[2] == ')' || s[2] == ' ')) { put (b, n, "__builtin_va_list", 0); s += 2; continue; }
    b[(*n)++] = *s++;
  }
}
/* (setjmp and longjmp: cp_jump, c.c's; what -k cannot translate goes back to the reach through them) */
/* (arm's fixed-bit.c of an unsigned mode, whose INTunion has unsigned members: its INTunion
   and INTstruct as INTunioU and INTstrucU, of the same length, the names clangfix.pl gives
   them in clang's copy, which c2ff.pl's pages have) */
static int fx_word (unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }
static int fx_line (unsigned char *p, long n, char *s)
{
  long i = 0, k = cstrlen (s);
  while (i + k <= n) {
    if ((i == 0 || p[i - 1] == '\n') && same (p + i, k, s)) return 1;
    i++;
  }
  return 0;
}
static void fx_rename (unsigned char *p, long n, char *from, char *to)
{
  long i = 0, k = cstrlen (from), j;
  while (i + k <= n) {
    if (same (p + i, k, from) && (i == 0 || !fx_word (p[i - 1])) && (i + k == n || !fx_word (p[i + k]))) {
      j = 0;
      while (j < k) { p[i + j] = to[j]; j++; }
      i += k;
    } else i++;
  }
}
static void fx_names (unsigned char *p, long n)
{
  if (!fx_line (p, n, "typedef _Fract QQtype ") || !fx_line (p, n, "  UDItype ll;")) return;
  fx_rename (p, n, "INTunion", "INTunioU");
  fx_rename (p, n, "INTstruct", "INTstrucU");
}
/* the unit's text after the prelude, parsed and its semantics worked out; with -l its pass */
static void one_unit (char *file, char *name, int target, int mode)
{
  long bytes = 0, n = 0, i = 0;
  unsigned char *src, *buf;
  struct node *root;
  int cxx;
  src = cp_file (file, &bytes);
  buf = alloc (bytes + 65536);
  /* a .ii is C++ (gcc's driver), its unit parsed as C++ (lane A-cxx) */
  { long fl = cstrlen (file); cxx = fl > 3 && same ((unsigned char *) file + fl - 3, 3, ".ii"); c_lang (cxx); }
  /* the target's va_list (clang's __builtin_va_list): AAPCS64's and AAPCS's records, the SysV x86_64 one's array */
  if (target == 1) put (buf, &n, "struct __va_list_tag { unsigned int gp_offset; unsigned int fp_offset; void *overflow_arg_area; void *reg_save_area; };\ntypedef struct __va_list_tag __builtin_va_list[1];\n", 0);
  if (target == 2) put (buf, &n, "typedef float __Float32x4_t __attribute__ ((__vector_size__ (16)));\ntypedef double __Float64x2_t __attribute__ ((__vector_size__ (16)));\ntypedef int __SVFloat32_t;\ntypedef int __SVFloat64_t;\ntypedef int __SVBool_t;\ntypedef int __SVInt32_t;\ntypedef int __SVInt64_t;\ntypedef int __SVUint32_t;\ntypedef int __SVUint64_t;\n", 0);
  if (target == 2) put (buf, &n, "struct __va_list { void *__stack; void *__gr_top; void *__vr_top; int __gr_offs; int __vr_offs; };\ntypedef struct __va_list __builtin_va_list;\n", 0);
  if (target == 3) put (buf, &n, "struct __va_list { void *__ap; };\ntypedef struct __va_list __builtin_va_list;\n", 0);
  /* (x86_64's SSE4 units: what gcc's headers call and clangvec.pl leaves) */
  if (target == 1) put (buf, &n, "typedef char __csema_v16qi __attribute__ ((__vector_size__ (16)));\nint __builtin_ia32_pmovmskb128 (__csema_v16qi);\n__csema_v16qi __builtin_ia32_pshufb128 (__csema_v16qi, __csema_v16qi);\ntypedef double __csema_v2df __attribute__ ((__vector_size__ (16)));\ntypedef float __csema_v4sf __attribute__ ((__vector_size__ (16)));\n__csema_v4sf __builtin_ia32_cvtpd2ps (__csema_v2df);\n", 0);
  while (builtins[i]) {
    /* (C++'s, builtins too: libstdc++'s std::abs and glibc's C++ index and rindex call them) */
    if (cxx && same ((unsigned char *) builtins[i], 23, "typedef int __csema_mid"))
      put (buf, &n, "long __builtin_labs (long);\nlong long __builtin_llabs (long long);\nchar *__builtin_index (const char *, int);\nchar *__builtin_rindex (const char *, int);\n", 0);
    /* (x86_64's va_list an array: its builtins take the pointer it decays to, va_start more) */
    if (target == 1 && same ((unsigned char *) builtins[i], 23, "void __builtin_va_start")) put (buf, &n, "void __builtin_va_start (__builtin_va_list, ...);", 0);
    else if (target == 1 && same ((unsigned char *) builtins[i], 25, "void __builtin_va_copy (V")) put (buf, &n, "void __builtin_va_copy (__builtin_va_list, __builtin_va_list);", 0);
    else put (buf, &n, builtins[i], target);
    buf[n++] = '\n';
    i++;
  }
  i = 0;
  while (stdc[i]) {
    long j = 0;
    char **ut = target == 3 ? utypes : utypes128;
    while (ut[j]) {
      char *s = stdc[i];
      put (buf, &n, "extern ", 0);
      if (s[0] == 'u') put (buf, &n, "unsigned int", 0); else if (s[0] == 'b') put (buf, &n, "_Bool", 0); else put (buf, &n, ut[j], 0);
      put (buf, &n, " __builtin_stdc_", 0);
      put (buf, &n, s + 2, 0);
      put (buf, &n, " (", 0);
      put (buf, &n, ut[j], 0);
      if (s[0] == 'r') put (buf, &n, ", unsigned int", 0);
      put (buf, &n, ") __attribute__ ((__overloadable__));\n", 0);
      j++;
    }
    i++;
  }
  if (target == 2) put (buf, &n, "extern unsigned int __builtin_aarch64_get_fpcr (void);\nextern void __builtin_aarch64_set_fpcr (unsigned int);\nextern unsigned int __builtin_aarch64_get_fpsr (void);\nextern void __builtin_aarch64_set_fpsr (unsigned int);\n", 0);
  /* (C++, Q10: the global operator new and delete, the C++ runtime's of M1 (the user's plan of 2026-12-16): malloc and
     free; where malloc gives none, what g++'s program does with the std::bad_alloc nothing catches: libstdc++'s
     message, abort; the [] ones call them, as libsupc++'s do (a program's own operator new is then theirs too). A
     unit's tree has them where a new or delete calls them (M4: libsupc++'s, the same names); what they call is
     declared in a namespace of their own (its extern "C" functions keep their C names), so that a program's own
     declaration of malloc, free or fputs (copies.cc's malloc (unsigned long), on arm too) is no overload of it) */
  if (cxx) put (buf, &n, "struct _IO_FILE; namespace __csema_rt { extern \"C\" { void *malloc (SZ); void free (void *); void abort (void) __attribute__ ((__noreturn__)); "
    "extern struct _IO_FILE *stderr; int fputs (const char *, struct _IO_FILE *); } }\n"
    "void *operator new (SZ __n) { void *__p = __csema_rt::malloc (__n ? __n : 1); if (!__p) { __csema_rt::fputs (\"terminate called after throwing an instance of 'std::bad_alloc'\\n  what():  std::bad_alloc\\n\", __csema_rt::stderr); __csema_rt::abort (); } return __p; }\n"
    "void *operator new[] (SZ __n) { return operator new (__n); }\n"
    "void operator delete (void *__p) noexcept { __csema_rt::free (__p); }\nvoid operator delete[] (void *__p) noexcept { operator delete (__p); }\n"
    /* (M2 Q20: the slot of a pure virtual function: what libsupc++'s does where nothing catches, its message, then
       std::terminate's, abort) */
    "extern \"C\" void __cxa_pure_virtual (void) { __csema_rt::fputs (\"pure virtual method called\\nterminate called without an active exception\\n\", __csema_rt::stderr); __csema_rt::abort (); }\n", target);
  put (buf, &n, "typedef int __csema_end;\n", 0);
  i = 0;
  while (i < bytes) { buf[n + i] = src[i]; i++; }
  if (mode == 2 && target == 3) fx_names (buf + n, bytes);
  root = c_parse (buf, n + bytes, file);
  cs_run (root, buf, n + bytes, n, target, mode, name);
}
/* @file: its lines, the arguments of all of glibc's units and roots */
static char **expand_args (int argc, char **argv, long *count)
{
  long room = argc + 1, n = 0, i = 0;
  char **v;
  long extra = 0;
  unsigned char **texts = alloc (argc * sizeof (unsigned char *));
  long *sizes = alloc (argc * sizeof (long));
  while (i < argc) {
    if (argv[i][0] == '@' && i > 0) {
      long j = 0;
      texts[i] = cp_file (argv[i] + 1, &sizes[i]);
      while (j < sizes[i]) { if (texts[i][j] == '\n') extra++; j++; }
      extra++;
    }
    i++;
  }
  v = alloc ((room + extra) * sizeof (char *));
  i = 0;
  while (i < argc) {
    if (argv[i][0] == '@' && i > 0) {
      long b = 0;
      while (b < sizes[i]) {
        long e;
        while (b < sizes[i] && (texts[i][b] == ' ' || texts[i][b] == '\t')) b++;
        e = b;
        while (e < sizes[i] && texts[i][e] != '\n') e++;
        if (e > b) {
          char *l = alloc (e - b + 1);
          long q = 0;
          while (q < e - b) { l[q] = texts[i][b + q]; q++; }
          v[n] = l;
          n++;
        }
        b = e + 1;
      }
    } else { v[n] = argv[i]; n++; }
    i++;
  }
  *count = n;
  return v;
}
int csema_main (int argc0, char **argv0)
{
  long a = 1, argc;
  char **argv = expand_args (argc0, argv0, &argc);
  int target = 0, mode = 0;
  char *page = "glibc", *gsrc = 0, *lsrc = 0, *shared = 0, *iname = 0, *program = 0, *indexf = 0, *staticsf = 0, *staticsout = 0, *rtfile = 0;
  char **zero = alloc (argc * sizeof (char *)), **weak = alloc (argc * sizeof (char *)), **asmn = alloc (argc * sizeof (char *));
  long nzero = 0, nweak = 0, nasmn = 0, nwith = 0, wi;
  char **with = alloc (argc * sizeof (char *));
  int start = 0, keep_going = 0, pagegiven = 0;
  char *tree = 0, *tree_spdx = 0, *tree_copying = 0, *tree_build = 0;
  char **xt = alloc ((argc + 1) * sizeof (char *));
  long nxt = 0, xi;
  /* (M3 step 2: -C file.ii, the count of tests/hdr: the unit's C++ parsed, each declaration at a namespace's scope alone,
     a line for each: T (a template's) or D, its line, ok, or stop, the stop's line and message; nothing made) */
  if (argc == 3 && same ((unsigned char *) argv[1], 2, "-C")) {
    long size = 0;
    unsigned char *src = cp_file (argv[2], &size);
    c_lang (1);
    c_tcount_on ();
    c_parse (src, size, argv[2]);
    out_flush ();
    return 0;
  }
  while (a < argc && argv[a][0] == '-') {
    /* (-O belongs to the file after it: tst-printf-format-*'s first object lost it, its destructor no root) */
    if (same ((unsigned char *) argv[a], 2, "-O")) break;
    if (cstrlen (argv[a]) == 6 && same ((unsigned char *) argv[a], 6, "--with") && a + 1 < argc) { a++; with[nwith] = argv[a]; nwith++; a++; continue; }
    if (same ((unsigned char *) argv[a], 2, "-d")) mode = 1;
    else if (same ((unsigned char *) argv[a], 2, "-l")) mode = 2;
    else if (same ((unsigned char *) argv[a], 2, "-p") && a + 1 < argc) { page = argv[++a]; pagegiven = 1; }
    else if (same ((unsigned char *) argv[a], 2, "-B") && a + 1 < argc) tree_build = argv[++a];
    else if (cstrlen (argv[a]) == 6 && same ((unsigned char *) argv[a], 6, "--tree") && a + 5 < argc) { xi = 1; while (xi <= 5) { xt[nxt] = argv[a + xi]; nxt++; xi++; } a += 5; }
    else if (same ((unsigned char *) argv[a], 2, "-N") && a + 3 < argc) { tree = argv[a + 1]; tree_spdx = argv[a + 2]; tree_copying = argv[a + 3]; a += 3; }
    else if (same ((unsigned char *) argv[a], 2, "-s") && a + 1 < argc) gsrc = argv[++a];
    else if (same ((unsigned char *) argv[a], 2, "-g") && a + 1 < argc) lsrc = argv[++a];
    else if (same ((unsigned char *) argv[a], 2, "-S") && a + 1 < argc) shared = argv[++a];
    else if (same ((unsigned char *) argv[a], 2, "-n") && a + 1 < argc) iname = argv[++a];
    else if (same ((unsigned char *) argv[a], 2, "-P") && a + 1 < argc) program = argv[++a];
    else if (same ((unsigned char *) argv[a], 2, "-R") && a + 1 < argc) rtfile = argv[++a];
    else if (same ((unsigned char *) argv[a], 2, "-I") && a + 1 < argc) indexf = argv[++a];
    else if (same ((unsigned char *) argv[a], 2, "-J") && a + 1 < argc) staticsf = argv[++a];
    else if (same ((unsigned char *) argv[a], 2, "-K") && a + 1 < argc) staticsout = argv[++a];
    else if (same ((unsigned char *) argv[a], 2, "-T")) start = 1;
    else if (same ((unsigned char *) argv[a], 2, "-k")) keep_going = 1;
    else if (same ((unsigned char *) argv[a], 2, "-M") && a + 2 < argc) {
      /* (-M file GB: the heap in that file, past what memory holds) */
      char *nb = argv[a + 2];
      long gb = 0, q = 0;
      while (nb[q]) { gb = gb * 10 + (nb[q] - '0'); q++; }
      cp_heap_file (argv[a + 1], gb * 1024 * 1024 * 1024);
      a += 2;
    }
    else if (same ((unsigned char *) argv[a], 2, "-Z") && a + 1 < argc) { a++; zero[nzero] = argv[a]; nzero++; }
    else if (same ((unsigned char *) argv[a], 2, "-W") && a + 1 < argc) { a++; weak[nweak] = argv[a]; nweak++; }
    /* (-X name: a name the asm defines, which csema reads none of: a tag of that name takes its kind word, struct flock's
       flock struct beside syscall-template's flock) */
    else if (same ((unsigned char *) argv[a], 2, "-X") && a + 1 < argc) { a++; asmn[nasmn] = argv[a]; nasmn++; }
    else if (same ((unsigned char *) argv[a], 2, "-t") && a + 1 < argc) {
      char *t = argv[++a];
      long tl = cstrlen (t);
      target = same ((unsigned char *) t, tl, "x86_64") ? 1 : same ((unsigned char *) t, tl, "aarch64") ? 2 : same ((unsigned char *) t, tl, "arm") ? 3 : 0;
    }
    a++;
  }
  if (mode == 2) {
    /* csema -l [-t target] [-p page] [-n name.i] -s GLIBC_SRC [-g LIBGCC_SRC] -S shared.ff file.i root ...: the C layer of what the roots reach from one unit;
       csema -l ... [-O] file.i[=name.i] ... -- root ...: from many, as c2ff.pl's tu.json=tu.i ... -- root ... (-O: the next is an object, its constructors roots);
       -N name spdx copying: the files under -s are of the tree name (a program's: sed-4.10), spdx and copying a file's of no header of its own; -B dir: its build's folder, the files it makes (shown as build/...);
       --tree src build name spdx copying: another tree the units come from too (a port this program builds on: nettle's GMP), its files shown under its src or build/, named name, of license spdx (copying) where a file has no header;
       -p page with -P: a program's definitions in groups by folder, page folder:, each with its files' headers, as a page's (the root's license is the caller's) */
    long dd = a, i;
    if (a + 1 >= argc || !shared) { err_str ("usage: csema -l [-t target] [-p page] [-n name.i] -s glibc-src [-g libgcc-src] -S shared.ff file.i root ...\n"); cp_exit (2); }
    /* (an empty one is none) */
    if (gsrc && !gsrc[0]) gsrc = 0;
    if (lsrc && !lsrc[0]) lsrc = 0;
    while (dd < argc && !same ((unsigned char *) argv[dd], cstrlen (argv[dd]), "--")) dd++;
    if (dd == argc) {
      cl_options (page, gsrc, lsrc, shared, argv + a + 1, argc - a - 1);
      cl_options2 (program, indexf, start, zero, nzero, weak, nweak, keep_going);
      cl_asm_names (asmn, nasmn);
      for (wi = 0; wi < nwith; wi++) cl_option_with (with[wi]);
      cl_statics_file (staticsf);
      cl_statics_out (staticsout);
      cl_tree (tree, tree_spdx, tree_copying, tree_build, pagegiven && program);
      for (xi = 0; xi + 4 < nxt; xi += 5) cl_tree_more (xt[xi], xt[xi + 1], xt[xi + 2], xt[xi + 3], xt[xi + 4]);
      if (!iname) iname = argv[a];
      cl_new_unit (iname, 0);
      one_unit (argv[a], iname, target, mode);
    } else {
      int object = 0;
      cl_options (page, gsrc, lsrc, shared, argv + dd + 1, argc - dd - 1);
      cl_options2 (program, indexf, start, zero, nzero, weak, nweak, keep_going);
      cl_asm_names (asmn, nasmn);
      for (wi = 0; wi < nwith; wi++) cl_option_with (with[wi]);
      cl_statics_file (staticsf);
      cl_statics_out (staticsout);
      cl_tree (tree, tree_spdx, tree_copying, tree_build, pagegiven && program);
      for (xi = 0; xi + 4 < nxt; xi += 5) cl_tree_more (xt[xi], xt[xi + 1], xt[xi + 2], xt[xi + 3], xt[xi + 4]);
      i = a;
      while (i < dd) {
        char *f = argv[i], *nm = f;
        long q = 0;
        if (same ((unsigned char *) f, cstrlen (f), "-O")) { object = 1; i++; continue; }
        while (f[q] && f[q] != '=') q++;
        if (f[q]) { f[q] = 0; nm = f + q + 1; }
        cl_new_unit (nm, object);
        cl_unit_path (f);
        object = 0;
        one_unit (f, nm, target, mode);
        i++;
      }
    }
    /* (C++, Q23c, the master's (ii) of 2027-01-01: -R rt.ii, the C++ runtime's RTTI, a unit of its own after the
       program's, read only where a unit has a dynamic_cast or a typeid; <typeinfo>'s std::type_info in it and in a unit
       of the program is one class, as any class two units define alike) */
    if (rtfile && cs_rtti_used) {
      cl_new_unit ("csema-rtti.ii", 0);
      cl_unit_path (rtfile);
      one_unit (rtfile, "csema-rtti.ii", target, mode);
      cl_rtti_roots ();
    }
    cl_finish ();
    return 0;
  }
  if (a + 1 != argc) { err_str ("usage: csema [-d] [-t target] file.i\n"); cp_exit (2); }
  one_unit (argv[a], argv[a], target, mode);
  out_flush ();
  return 0;
}

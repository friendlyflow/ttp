// cpp's C++ mode: what its lexer and #if do differently from C's
#define CAT(a, b) a ## b
#define STR(x) #x
#define XSTR(x) STR (x)
#define PRIu64 "lu"
#define ID(x) x
#if true && !false
int t1;
#endif
#if 1 and not 0 or 0
int t2;
#endif
#if (3 bitand 1) == 1 and (2 bitor 1) == 3 and (compl 0) == -1 and (6 xor 3) == 5 and 1 not_eq 2
int t3;
#endif
#if defined __has_c_attribute && __has_c_attribute (nodiscard)
int c_attribute_too;
#endif
#if __has_cpp_attribute (nodiscard) && __has_cpp_attribute (gnu::always_inline)
int cxx_attr;
#endif
#if __cplusplus >= 201703L
int cxx17;
#endif
int a = 1 and 2, b = x or_eq y, c = not z;
const char *s = STR (and) STR (a and b) XSTR (ID (bitor));
struct P { int m; int f (); };
int P::*pm = &P::m;
int (P::*pf) () = &P::f;
int g (P *p, P &r) { return p->*pm + r.*pm + (p->*pf) () + (r.*pf) (); }
template <class T> struct V {};
V<::P> v1;
int q <::P::* > 0;
int r[2] = { 1 <: 0 :> };
const char *u1 = "abc"_x, *u2 = "%"PRIu64, *u3 = "a"__y, *u4 = R"(raw)"_r, *u5 = u8"x"sv;
char c1 = 'c'_ch, c2 = u8'a';
long n1 = 1'000'000, n2 = 0x1'ffff'ffff, n3 = 0b1010'0101;
double d1 = 1'000.5'5e1'0;
int k = CAT (.,*) ID (->*) CAT (-, >);
int ws = ID (a)ID (.*)ID (b) ID(-)ID(>*);

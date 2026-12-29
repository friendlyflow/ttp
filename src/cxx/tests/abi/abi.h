// The classes both sides of the C++ ABI test know (src/cxx/abi): Buf and Small are not trivially copyable
// (a copy constructor, a move constructor, a destructor), so the Itanium C++ ABI passes them by the address of
// the caller's temporary and returns them in memory, whatever their size; Pt is trivially copyable and goes
// by the C ABI. The counters are the main side's (extern "C").
extern "C" int n_copies, n_moves, n_dtors;
struct Buf {
  int n, id;
  Buf (int k);
  Buf (const Buf &o);
  Buf (Buf &&o);
  ~Buf ();
};
struct Small {
  int v;
  Small (int k);
  Small (const Small &o);
  ~Small ();
};
struct Pt { int x, y; };
// M2 (Q18): single inheritance across the two sides: Der's d and s in Base's tail padding (Base has a constructor:
// not POD for layout), PodD's d after Pod's padding (a POD base), WithE's empty base no bytes; Der, PodD, WithE and
// FDer are trivially copyable: by the C ABI by value, FDer's floats through a base (an HFA on aarch64 and arm, fp
// registers on riscv64 and x86_64)
struct Base { int i; char c; Base (int k); int get () const; };
struct Der : Base { char d; short s; Der (int k); int sum () const; };
struct Pod { int a; char b; };
struct PodD : Pod { char d; };
struct Empty { };
struct WithE : Empty { int v; };
struct FBase { float x; };
struct FDer : FBase { float y; };
// NDer is not trivially copyable through its base (NBase's copy constructor and destructor): by address
struct NBase { int k; NBase (int v); NBase (const NBase &o); ~NBase (); };
struct NDer : NBase { int m; NDer (int v); };
// M2 (Q19): virtual functions across the two sides: objects built by csema's side (its vtables, its constructors:
// main.cc has VBase's and VDer's members, g++'s side none, so it makes no vtable), called through their vtables by
// g++'s code (the vptr at 0, the slots in g++'s order: f, g, then VDer's own h; the RTTI slot 0 here, g++ -fno-rtti)
struct VBase { int k; VBase (int v); virtual int f () const; virtual int g (int x) const; int both () const { return f () * 100 + g (2); } };
struct VDer : VBase { int m; VDer (int v); int f () const override; virtual int h () const; };
// the g++ side's functions (abi/gxx.cc), each a mirror of one of the main side's (abi/main.cc)
extern "C" {
int g_take (Buf b);
int g_keep (Buf b);
Buf g_give (int k);
Small g_small (int k);
int g_sv (Small s);
int g_pt (Pt p);
int g_many (long a, long b, long c, long d, long e, long f, long g, long h, Buf x, Small y);
int g_calls (void);
int g_der (Der *p);
int g_base (const Base &b);
int g_dval (Der d);
int g_podd (PodD *p);
int g_withe (WithE w);
float g_fder (FDer f);
long long g_layout (void);
FDer g_mkf (float a, float b);
int g_nder (NDer n);
int g_vcall (const VBase *p);
int g_vder (VDer *p);
int g_vref (const VBase &b);
int t_take (Buf b);
int t_keep (Buf b);
Buf t_give (int k);
Small t_small (int k);
int t_sv (Small s);
int t_pt (Pt p);
int t_many (long a, long b, long c, long d, long e, long f, long g, long h, Buf x, Small y);
int t_dval (Der d);
float t_fder (FDer f);
FDer t_mkf (float a, float b);
int t_nder (NDer n);
}

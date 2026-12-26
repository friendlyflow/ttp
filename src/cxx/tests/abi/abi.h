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
int t_take (Buf b);
int t_keep (Buf b);
Buf t_give (int k);
Small t_small (int k);
int t_sv (Small s);
int t_pt (Pt p);
int t_many (long a, long b, long c, long d, long e, long f, long g, long h, Buf x, Small y);
}

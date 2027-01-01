// virtual bases (Q22, batch 3, step (d)): the std streams' shape as libstdc++ has it: ios_base (dynamic, its destructor
// virtual), basic_ios : ios_base (its primary base), istream and ostream each with a virtual basic_ios, iostream : istream,
// ostream sharing one basic_ios, ostringstream and istringstream (a stringbuf member over a streambuf with virtual
// functions); each constructor calls init on the virtual base as libstdc++'s do (its part built by its base variant),
// the state, flags, tie and rdbuf reached through either base, an ostream & and istream & bound to the iostream; as g++'s
extern "C" int printf (const char *, ...);
static int trail;
struct streambuf {
  char buf[64]; int put, get;
  streambuf () : put (0), get (0) {}
  virtual ~streambuf () { trail = trail * 10 + 1; }
  virtual int overflow (int c) { if (put >= 63) return -1; buf[put++] = (char) c; buf[put] = 0; return c; }
  virtual int underflow () { return get < put ? (unsigned char) buf[get] : -1; }
  int sputc (int c) { return overflow (c); }
  int sbumpc () { int c = underflow (); if (c >= 0) get++; return c; }
};
struct stringbuf : streambuf {
  int puts_;
  stringbuf () : puts_ (0) {}
  ~stringbuf () { trail = trail * 10 + 2; }
  int overflow (int c) override { puts_++; return streambuf::overflow (c >= 'a' && c <= 'z' ? c - 32 : c); }
};
enum ios_iostate { goodbit = 0, eofbit = 1, failbit = 2, badbit = 4 };
struct ios_base {
  int flags_, width_;
  ios_base () : flags_ (0), width_ (0) {}
  virtual ~ios_base () { trail = trail * 10 + 3; }
  int flags () const { return flags_; }
  int flags (int f) { int o = flags_; flags_ = f; return o; }
};
struct ostream;
struct basic_ios : ios_base {
  int state; streambuf *sb; ostream *tied; char fill_;
protected:
  basic_ios () : state (goodbit), sb (nullptr), tied (nullptr), fill_ (' ') {}
  void init (streambuf *b) { sb = b; state = b ? goodbit : badbit; }
public:
  ~basic_ios () { trail = trail * 10 + 4; }
  int rdstate () const { return state; }
  void setstate (int s) { state |= s; }
  bool good () const { return state == 0; }
  streambuf *rdbuf () const { return sb; }
  ostream *tie (ostream *t) { ostream *o = tied; tied = t; return o; }
  char fill (char c) { char o = fill_; fill_ = c; return o; }
};
struct ostream : virtual basic_ios {
  explicit ostream (streambuf *b) { init (b); }
  ~ostream () { trail = trail * 10 + 5; }
  ostream &put (char c) { if (!sb || sb->sputc (c) < 0) setstate (badbit); return *this; }
  ostream &operator<< (const char *s) { while (*s) put (*s++); return *this; }
  ostream &operator<< (int v)
  {
    char d[12]; int n = 0; unsigned u = v < 0 ? -v : v;
    do { d[n++] = (char) ('0' + u % 10); u /= 10; } while (u);
    if (v < 0) d[n++] = '-';
    for (int k = n; k < width_; k++) put (fill_);
    width_ = 0;
    while (n) put (d[--n]);
    return *this;
  }
protected:
  ostream () {}
};
struct istream : virtual basic_ios {
  int gcount_;
  explicit istream (streambuf *b) : gcount_ (0) { init (b); }
  ~istream () { trail = trail * 10 + 6; }
  int get () { int c = sb ? sb->sbumpc () : -1; if (c < 0) setstate (eofbit | failbit); else gcount_ = 1; return c; }
  istream &operator>> (int &v)
  {
    v = 0; int c = get ();
    if (c < '0' || c > '9') { setstate (failbit); return *this; }
    while (c >= '0' && c <= '9') { v = v * 10 + c - '0'; c = sb->underflow (); if (c >= '0' && c <= '9') sb->sbumpc (); }
    return *this;
  }
protected:
  istream () : gcount_ (0) {}
};
struct iostream : istream, ostream {
  explicit iostream (streambuf *b) : istream (b), ostream () {}
  ~iostream () { trail = trail * 10 + 7; }
};
struct ostringstream : ostream {
  stringbuf buf;
  ostringstream () : ostream () { init (&buf); }
  ~ostringstream () { trail = trail * 10 + 8; }
  const char *str () const { return buf.buf; }
};
struct istringstream : istream {
  stringbuf buf;
  istringstream (const char *s) : istream (nullptr) { init (&buf); while (*s) buf.streambuf::overflow (*s++); }
  ~istringstream () { trail = trail * 10 + 9; }
};
static void say (ostream &o, int v) { o.width_ = 4; o.fill ('.'); o << "v=" << v << ";"; }
int main ()
{
  ostringstream os;
  say (os, 42);
  os << -7;
  printf ("[%s] %d %d %d\n", os.str (), os.rdstate (), os.buf.puts_, os.good ());
  istringstream is ("123x");
  int v = 0; is >> v;
  int c = is.get ();
  int s1 = is.rdstate ();
  is >> v;
  printf ("%d %c %d %d %d\n", v, c, s1, is.rdstate (), is.gcount_);
  stringbuf sb;
  iostream io (&sb);
  ostream &o = io; istream &i = io;
  io.tie (&os);
  say (o, 5);
  int got = i.get ();
  basic_ios *b1 = &o, *b2 = &i;
  ios_base *ib = &io;
  ib->flags (9);
  printf ("%c %d %d %d %d %d %s\n", got, b1 == b2, io.flags (), o.flags (), i.rdbuf () == &sb, io.tied == &os, sb.buf);
  ios_base *h = new ostringstream;
  trail = 0; delete h; printf ("%d\n", trail);
  trail = 0;
  return 0;
}

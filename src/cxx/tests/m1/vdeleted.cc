// a class with virtual functions and deleted members (its copy constructor and operator=, private and not): ttpc gives
// a deleted constructor no vptr store (gen/patches/cxxvdel.pl; std::type_info has both)
struct T {
  int k;
  virtual ~T () {}
  virtual int get () const { return k; }
  T () : k (3) {}
  T &operator= (const T &) = delete;
private:
  T (const T &) = delete;
};
struct U : T { int get () const { return k + 4; } };
int main () { T t; U u; T *p = &u; return t.get () * 10 + p->get (); }

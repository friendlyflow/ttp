// Q21: empty bases after the first, at offset 0 as Itanium puts them: as gdb's compile_program (five private policy
// classes) and gdb_disassembler (a dynamic base, then a private empty one)
#include <stdio.h>
struct PushPolicy { static int push () { return 1; } };
struct PopPolicy { static int pop () { return 2; } };
struct HeaderPolicy { int header () const { return 3; } };
struct FooterPolicy { int footer () const { return 4; } };
struct InputPolicy { };
struct Program : private PushPolicy, private PopPolicy, private HeaderPolicy, private FooterPolicy, private InputPolicy {
  int lang;
  Program (int l) : lang (l) {}
  int sum () const { return push () + pop () + header () + footer () + lang; }
  int at0 () const                                   // each base at the object's address
  {
    const void *p = this;
    return (const PushPolicy *) this == p && (const PopPolicy *) this == p && (const HeaderPolicy *) this == p
           && (const FooterPolicy *) this == p && (const InputPolicy *) this == p;
  }
};
struct Printer {
  int x;
  Printer (int v) : x (v) {}
  virtual ~Printer () {}
  virtual int print () const { return x; }
};
struct Reader { static int read () { return 30; } };
struct Dis : public Printer, private Reader {
  long y;
  Dis () : Printer (7), y (8) {}
  int print () const override { return x + read () + (int) y; }
  int at0 () const { return (const void *) (const Reader *) this == (const void *) this; }
};
int main ()
{
  Program p (10);
  Dis d;
  Printer *pr = &d;
  printf ("%d %d %d %d %d %d %d\n", p.sum (), p.at0 (), sizeof (Program) == sizeof (int), pr->print (), d.at0 (),
          (int) (sizeof (Dis) / sizeof (void *)), (int) ((char *) &d.y - (char *) &d) == (int) sizeof (void *) * 2);
  return 0;
}

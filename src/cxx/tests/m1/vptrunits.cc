// vptrunits: a class whose virtuals are all defined in the second unit (vptrunits/def.cc): this unit's class is the
// program's, with its vptr and slots (csema wrote it as a plain struct, or stopped: unknown name f)
struct K { virtual ~K (); virtual int f (); int a; };
K *mk ();
int main () { K *k = mk (); return k->a + k->f (); }

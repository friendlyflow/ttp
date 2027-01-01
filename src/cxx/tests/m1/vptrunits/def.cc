struct K { virtual ~K (); virtual int f (); int a; };
K::~K () {}
int K::f () { return 30; }
K *mk () { K *k = new K; k->a = 12; return k; }

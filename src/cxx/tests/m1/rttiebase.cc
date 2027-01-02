// rttiebase: the type_info of a dynamic class over an empty base and over one with a field, at their offsets
// (batch 4 item 4)
#include <stdio.h>
#include <typeinfo>
struct E { };
struct F { int x; };
struct S : E { virtual ~S () {} };
struct T : F { virtual ~T () {} };
int main () { S s; T t; printf ("%s %s %d %d\n", typeid (s).name (), typeid (t).name (), (int) ((char *) (E *) &s - (char *) &s), (int) ((char *) (F *) &t - (char *) &t)); return 0; }

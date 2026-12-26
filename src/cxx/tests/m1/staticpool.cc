// Q13's example (the user's (b)): a class's static data members and methods beside its own operator new and delete (flat, Q10)
#include <stdio.h>
#include <stdlib.h>
static int allocs = 0;
struct Pool {
  static int count;                               // one int for the whole class, not in any object: defined below
  static const int limit = 4;                     // a constant, its value in the class
  static inline int made = 0;                     // C++17: defined in the class
  int id;
  Pool () : id (++count) { made++; }
  static int left () { return limit - count; }    // a static method: no this, no object
  int rank () const { return id * 10 + left (); } // a method names the static members bare
  static Pool *make () { return new Pool; }
  void *operator new (size_t n) { allocs++; return malloc (n); }   // static without the word (Q10)
  void operator delete (void *p) { free (p); }
};
int Pool::count = 0;                              // the definition of the static data member
int main ()
{
  Pool a, b;
  Pool *p = Pool::make ();
  int x = Pool::left ();                          // called through the class
  int y = a.left ();                              // through an object: a is not passed
  int (*f) () = Pool::left;                       // its address is a plain function's
  int *c = &Pool::count;                          // a static data member's address is a plain int's
  printf ("%d %d %d %d %d %d %d %d\n", Pool::count, Pool::limit, Pool::made, x, y, p->rank (), f () + *c, allocs);
  delete p;
  return 0;
}

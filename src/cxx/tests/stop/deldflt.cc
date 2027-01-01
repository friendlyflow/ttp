// stops: a call of a deleted function (= delete)
// (the constructor C++ makes for T is deleted: Buf has none taking no arguments; g++: use of deleted function T::T ())
struct Buf { Buf (int n) : v (n) { } int v; };
struct T { Buf b; int k; };
int main ()
{
  T x;
  return x.k;
}

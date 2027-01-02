// stops, not yet: a pointer to member
struct S { int a, b; };
int main ()
{
  int S::*p = &S::b;
  S s = { 1, 0 };
  return s.*p;
}

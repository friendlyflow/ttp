// stops, not yet: a structured binding
struct P { int x, y; };
int main ()
{
  P p = { 1, 2 };
  auto [a, b] = p;
  return a + b - 3;
}

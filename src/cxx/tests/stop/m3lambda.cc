// stops, not yet: a lambda
int main ()
{
  int k = 2;
  auto add = [k] (int v) { return v + k; };
  return add (1) - 3;
}

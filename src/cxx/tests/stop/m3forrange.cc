// stops, not yet: a range-based for
int main ()
{
  int a[3] = { 1, 2, 3 }, s = 0;
  for (int v : a) s += v;
  return s - 6;
}

// stops, not yet: try and catch
int step (int v) { return v + 1; }
int main ()
{
  int v = 0;
  try { v = step (v); } catch (...) { v = 9; }
  return v - 1;
}

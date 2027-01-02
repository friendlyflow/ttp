// stops, not yet: ::new and ::delete
int main ()
{
  int *p = ::new int (0);
  int v = *p;
  ::delete p;
  return v;
}

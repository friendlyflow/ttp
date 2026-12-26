// stops: static assertion failed
// C++17's static_assert without a message, false in a function: g++ stops (static assertion failed)
int main ()
{
  static_assert (sizeof (int) == 2);
  return 0;
}

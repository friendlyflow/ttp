// stops: an if constexpr whose condition is no constant
// if constexpr of a value known only at run time: g++ stops (the value of 'argc' is not usable in a constant expression)
int main (int argc, char **argv)
{
  (void) argv;
  if constexpr (argc > 1) return 1;
  return 0;
}

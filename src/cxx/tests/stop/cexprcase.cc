// stops: a value C++ needs as a constant that is none
// a case of a call of a function that is not constexpr: g++ stops (call to non-'constexpr' function)
int one () { return 1; }
int main (int argc, char **argv)
{
  (void) argv;
  switch (argc) { case one (): return 1; default: return 0; }
}

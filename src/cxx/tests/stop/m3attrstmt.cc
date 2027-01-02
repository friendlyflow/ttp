// stops, not yet: attributes before a statement
int main (int argc, char **argv)
{
  (void) argv;
  if (argc > 0) [[likely]] return 0;
  return 1;
}

// stops, not yet: a namespace's alias in a block
namespace outer { int zero = 0; }
int main ()
{
  namespace o = outer;
  return o::zero;
}

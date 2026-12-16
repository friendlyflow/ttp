// M1 (Q9): libstdc++'s <cstdlib> and <cstring>, their std:: names (using ::strlen; in namespace std, std::abs's and
// std::div's overloads, __gnu_cxx::div through a using-declaration) and a using-directive of std at the unit's scope
#include <cstdlib>
#include <cstring>
#include <stdio.h>
namespace text {
  std::size_t count (const char *s, char c)       // std::size_t, a typedef of namespace std
  {
    std::size_t n = 0;
    for (const char *p = std::strchr (s, c); p; p = std::strchr (p + 1, c)) n++;   // const char *strchr (const char *, int)
    return n;
  }
}
using namespace std;                              // a using-directive at the unit's scope: std's names seen everywhere after it
int main ()
{
  char buf[32];
  strcpy (buf, "namespaces");                     // std::strcpy, ::strcpy
  size_t n = strlen (buf);
  char *q = std::strchr (buf, 's');               // char *strchr (char *, int)
  *q = 'S';
  std::div_t d = std::div (17, 5);                // ::div
  ldiv_t ld = div (17L, 5L);                      // std::div (long, long)
  std::lldiv_t lld = std::div (-17LL, 5LL);       // __gnu_cxx::div (long long, long long), through using ::__gnu_cxx::div
  int a = std::abs (-3);                          // ::abs
  long la = abs (-4L);                            // std::abs (long)
  double fa = std::abs (-2.5);                    // std::abs (double)
  char *e = (char *) std::malloc (8);
  std::memset (e, 'x', 7);
  e[7] = 0;
  printf ("%s %d %s %d %d %d %d %d %d %d %d %d %s %d\n", buf, (int) n, q, d.quot, d.rem, (int) ld.quot, (int) ld.rem,
          (int) lld.quot, (int) lld.rem, a, (int) la, (int) (fa * 10), e, (int) text::count (buf, 'a'));
  std::free (e);
  return std::strcmp (buf, "nameSpaces") != 0;
}

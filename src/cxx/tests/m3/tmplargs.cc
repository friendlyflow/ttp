// tmplargs: type_info names of instances whose arguments are const, volatile, references (& and &&), bool, char and
// negative long values, an enum's value and type, the char types, long double and unsigned long long (M3 step 3)
#include <stdio.h>
#include <typeinfo>
template <typename T> struct Box { int z; };
template <bool B, char C, long L> struct V { int z; };
enum Color { red, green };
template <Color C> struct E { int z; };
int main ()
{
  const char *n[] = { typeid (Box<const int>).name (), typeid (Box<int &>).name (), typeid (Box<const int &>).name (), typeid (Box<volatile long>).name (),
    typeid (V<true, 'a', -5L>).name (), typeid (E<green>).name (), typeid (Box<signed char>).name (), typeid (Box<char>).name (), typeid (Box<long double>).name (),
    typeid (Box<Color>).name (), typeid (Box<int &&>).name (), typeid (Box<unsigned long long>).name () };
  for (int i = 0; i < 12; i++) printf ("%s\n", n[i]);
  return 0;
}

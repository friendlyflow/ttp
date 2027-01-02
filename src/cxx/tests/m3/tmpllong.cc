// tmpllong: an instance's name over 200 bytes (the user's 5 (a)): cut after the last ", " that fits, then ...# and the
// 16 hex digits of FNV-1a 64 of its full name, which a comment under the class holds, in lines of at most 255 bytes
template <typename A, typename B, typename C, typename D> struct Quad { A a; B b; C c; D d; };
struct Long_name_number_one_aaaaaaaaaaaaaaaaaaaaaaaaaaaaa { int x; };
struct Long_name_number_two_bbbbbbbbbbbbbbbbbbbbbbbbbbbbb { int x; };
typedef Quad<Long_name_number_one_aaaaaaaaaaaaaaaaaaaaaaaaaaaaa, Long_name_number_two_bbbbbbbbbbbbbbbbbbbbbbbbbbbbb, Long_name_number_one_aaaaaaaaaaaaaaaaaaaaaaaaaaaaa, Long_name_number_two_bbbbbbbbbbbbbbbbbbbbbbbbbbbbb> Q1;
int main () { Q1 q; Quad<Q1, Q1, int, int> r; q.a.x = 1; r.c = 2; return q.a.x + r.c - 3; }

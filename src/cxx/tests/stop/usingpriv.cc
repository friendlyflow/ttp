// stops: 'R::x' is private within this context
// a using-declaration of a base's private member: g++ refuses it (as csema's message)
class R { int x = 0; public: int y = 0; };
struct U : R { using R::x; };
int main () { U u; return u.y; }

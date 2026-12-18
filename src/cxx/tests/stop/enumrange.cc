// stops: an enum's constant whose value its underlying type has not
// a constant out of its underlying type's range: g++ refuses it (enumerator value 300 is outside the range of underlying type)
enum class Small : unsigned char { a = 1, b = 300 };
int main () { return static_cast<int> (Small::a); }

// stops: unknown name
// a scoped enum's constant named alone: g++ refuses it (red was not declared in this scope)
enum class Color { red, green };
int main () { Color c = red; return static_cast<int> (c); }

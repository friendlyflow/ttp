// stops: a scoped enum's value converted without a cast
// a scoped enum in arithmetic: g++ refuses it (no match for operator+)
enum class Color { red, green };
int main () { Color c = Color::green; return c + 1; }

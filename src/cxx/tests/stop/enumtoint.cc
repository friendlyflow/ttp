// stops: a scoped enum's value converted without a cast
// a scoped enum to an int without a cast: g++ refuses it (cannot convert Color to int)
enum class Color { red, green };
int main () { int n = Color::green; return n; }

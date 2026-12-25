// stops: a scoped enum's value converted without a cast
// a scoped enum as a condition: g++ refuses it (could not convert c from Color to bool)
enum class Color { red, green };
int main () { Color c = Color::green; if (c) return 1; return 0; }

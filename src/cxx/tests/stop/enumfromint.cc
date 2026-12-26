// stops: a scoped enum's value converted without a cast
// an int to a scoped enum without a cast: g++ refuses it (cannot convert int to Color)
enum class Color { red, green };
int main () { Color c = 1; return static_cast<int> (c); }

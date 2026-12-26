// stops: a scoped enum's value converted without a cast
// a value of one scoped enum to another: g++ refuses it (cannot convert Color to Light)
enum class Color { red, green };
enum class Light { red, green };
int main () { Light l = Color::red; return static_cast<int> (l); }

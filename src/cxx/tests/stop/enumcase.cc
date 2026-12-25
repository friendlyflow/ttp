// stops: a scoped enum's value converted without a cast
// a case of an int in a switch on a scoped enum: g++ refuses it (could not convert 1 from int to Color)
enum class Color { red, green };
int main () { Color c = Color::green; switch (c) { case 1: return 1; default: return 0; } }

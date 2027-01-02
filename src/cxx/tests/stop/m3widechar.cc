// stops, not yet: wchar_t, char16_t, char32_t or char8_t in a template's argument
template <typename T> struct Box { T v; };
int main () { Box<wchar_t> b; b.v = 0; return b.v; }

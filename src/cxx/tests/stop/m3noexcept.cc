// stops, not yet: noexcept (e)
int f () noexcept { return 0; }
int main () { return noexcept (f ()) ? 0 : 1; }

// stops: static_cast between an address and a number
// static_cast of an address to a number: g++ refuses it (invalid static_cast)
int main () { int i = 0; long n = static_cast<long> (&i); return n == 0; }

// stops: const_cast of more than const or volatile
// const_cast of a value, not an address: g++ refuses it (invalid use of const_cast)
int main () { double d = 3.5; return const_cast<int> (d); }

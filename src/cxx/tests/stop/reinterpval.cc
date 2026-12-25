// stops: reinterpret_cast of a value
// reinterpret_cast converts no value: g++ refuses a double to an int (invalid cast)
int main () { double d = 3.5; return reinterpret_cast<int> (d); }

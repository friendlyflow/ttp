// stops: an auto variable of a void value
// auto of a call that returns nothing: g++ stops (variable or field 'v' declared void)
void nothing () {}
int main () { auto v = nothing (); return 0; }

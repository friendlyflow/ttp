// stops: unable to deduce auto * from a value that is no address
// auto * of a number: g++ stops (unable to deduce 'auto*' from '5')
int main () { auto *p = 5; return p != 0; }

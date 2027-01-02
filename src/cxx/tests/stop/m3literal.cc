// stops, not yet: a literal operator
unsigned long long operator"" _k (unsigned long long v) { return v * 1000; }
int main () { return 2_k == 2000 ? 0 : 1; }

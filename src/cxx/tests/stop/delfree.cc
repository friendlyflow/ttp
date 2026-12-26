// stops: a call of a deleted function (= delete)
// A function = delete that overloading picks: twice (2.0)
int twice (int k) { return 2 * k; }
int twice (double) = delete;
int main () { return twice (2.0); }

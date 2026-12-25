// stops: a call of a deleted function (= delete)
// A copy constructor = delete: a copy stops
struct Once { int v; Once (int k) : v (k) { } Once (const Once &) = delete; };
int main () { Once o (1); Once p = o; return p.v; }

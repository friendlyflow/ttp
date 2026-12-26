// stops: 'List::size_type' is private within this context
// a private member typedef named outside its class: g++ refuses it ('typedef int List::size_type' is private within this context)
class List { typedef int size_type; size_type n = 0; public: int get () const { return n; } };
int main () { List::size_type k = 2; return k; }

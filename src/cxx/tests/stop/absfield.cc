// stops: cannot declare field 'Holder::s' to be of abstract type 'Shape'
// a field of an abstract class: g++ refuses it (as csema's message)
struct Shape { int id; Shape (int i) : id (i) {} virtual ~Shape () {} virtual int area () const = 0; };
struct Holder { Shape s; };
int main () { return 0; }

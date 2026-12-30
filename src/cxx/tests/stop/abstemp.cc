// stops: cannot allocate an object of abstract type 'Shape'
// a temporary of an abstract class, Shape (1): g++ refuses it (as csema's message)
struct Shape { int id; Shape (int i) : id (i) {} virtual ~Shape () {} virtual int area () const = 0; };
int main () { return Shape (1).id; }

// stops: cannot declare variable 's' to be of abstract type 'Shape'
// a variable of an abstract class (a pure virtual function nothing overrides): g++ refuses it (as csema's message)
struct Shape { int id; Shape (int i) : id (i) {} virtual ~Shape () {} virtual int area () const = 0; };
int main () { Shape s (1); return s.id; }

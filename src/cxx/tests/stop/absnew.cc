// stops: invalid new-expression of abstract class type 'Shape'
// new of an abstract class: g++ refuses it (as csema's message)
struct Shape { int id; Shape (int i) : id (i) {} virtual ~Shape () {} virtual int area () const = 0; };
int main () { Shape *p = new Shape (1); return p->id; }

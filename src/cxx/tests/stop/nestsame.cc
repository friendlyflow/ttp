// stops: no such member: v
// a class inside a class named as a class outside it: two types, ::Node and List::Node; g++ refuses the program for its last line (::Node has no v)
struct Node { int tag; };
struct List { struct Node { int v; Node *next; }; Node *head; };
int main () { Node g = { 9 }; return g.v; }

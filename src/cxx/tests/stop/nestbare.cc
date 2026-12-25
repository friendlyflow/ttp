// stops: expected ; at 'n'
// a nested class named without its class outside it: g++ refuses it ('Node' was not declared in this scope)
struct List { struct Node { int v; }; Node *head; };
int main () { Node n = { 1 }; return n.v; }

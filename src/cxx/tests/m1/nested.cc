// nested types (Q16 "b 2"): nested classes and enums under their class, one defined outside, a private one, member types, the global Node beside List::Node
#include <stdio.h>
#include <stddef.h>
struct Node { int tag; };                // a Node of the global namespace: another type than List::Node
class List {
public:
  struct Node {                          // a nested class: List::Node, a member of List
    int v;
    Node *next;                          // inside List, Node is List::Node
    int get () const;                    // defined outside, below: List::Node::get
    static int made;                     // List::Node::made
  };
  enum Kind { small, big };              // a nested enum: List::Kind, its constants List::small, List::big
  enum class Mode { on, off };           // a nested scoped enum: List::Mode::on
  typedef int size_type;                 // a member type: List::size_type
  using value_type = long;               // the same, as using
  struct Iter;                           // declared here, defined outside: List::Iter
  List () : head (0), kind (small), mode (Mode::on) {}
  void push (Node *n) { n->next = head; head = n; Node::made++; }
  size_type size () const;
  Iter begin () const;
private:
  struct Impl { int pushes; };           // a private nested class: only List's members and friends name it
  Node *head;
  Kind kind;
  Mode mode;
  Impl impl = { 0 };
  friend struct Iter;
};
int List::Node::made = 0;
int List::Node::get () const { return v; }
struct List::Iter {                      // a nested class defined outside its class
  const List::Node *at;
  bool more () const { return at != 0; }
  void next () { at = at->next; }
  int peek (const List &l) const { return l.impl.pushes; }   // a nested class is a member: it may use List's private names
};
List::size_type List::size () const { size_type k = 0; for (Iter i = begin (); i.more (); i.next ()) k++; return k; }
List::Iter List::begin () const { return Iter { head }; }
int main ()
{
  List l;
  List::Node a = { 3, 0 }, b = { 4, 0 };
  ::Node g = { 9 };
  l.push (&a);
  l.push (&b);
  List::value_type s = 0;
  for (List::Iter i = l.begin (); i.more (); i.next ()) s += i.at->get ();
  List::Kind k = List::big;
  List::Mode m = List::Mode::off;
  printf ("%ld %d %d %d %d %d %zu %zu\n", s, (int) l.size (), List::Node::made, (int) k, m == List::Mode::off, g.tag,
          sizeof (List::Node), sizeof (List));
  return 0;   // g++: 7 2 2 1 1 9 16 24
}

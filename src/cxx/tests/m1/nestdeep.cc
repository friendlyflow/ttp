// nested types (Q16): nested in nested, one defined outside with its constructor outside, a protected one, member
// types used inside and outside, an enum's constants through the class, a nested class using its class's private names
#include <stdio.h>
#include <stddef.h>
class Tree {
public:
  struct Leaf {
    struct Tag { int id; };                // nested in nested: Tree::Leaf::Tag
    Tag tag;
    int w;
    Leaf (int i, int ww);                  // defined outside: Tree::Leaf::Leaf
  };
  enum Color { red, green = 5, blue };     // Tree::red, Tree::green, Tree::blue
  typedef unsigned long count_type;
  using weight = int;
  class Walker;                            // defined outside, below
  Tree () : n (0), col (green) {}
  void add (const Leaf &l) { if (n < 4) { leaves[n] = l.w; n++; } }
  count_type count () const { return n; }
  weight total () const;
protected:
  struct Box { weight cap; };              // protected: Tree's own members name it
  Box box () const { Box b = { 40 }; return b; }
private:
  weight leaves[4];
  count_type n;
  Color col;
  friend class Walker;
};
Tree::Leaf::Leaf (int i, int ww) : w (ww) { tag.id = i; }
class Tree::Walker {
  const Tree *t;
  size_t at;
public:
  Walker (const Tree &tr) : t (&tr), at (0) {}
  bool more () const { return at < t->n; }      // a nested class names its class's private members
  Tree::weight take () { at++; return t->leaves[at - 1]; }
};
Tree::weight Tree::total () const { Walker k (*this); weight s = 0; while (k.more ()) s += k.take (); return s + box ().cap - 40; }
int main ()
{
  Tree t;
  Tree::Leaf a (1, 10), b (2, 20);
  Tree::Leaf::Tag x = { 7 };
  t.add (a);
  t.add (b);
  Tree::count_type c = t.count ();
  Tree::Color k = Tree::blue;
  int sw = 0;
  switch (k) { case Tree::red: sw = 1; break; case Tree::blue: sw = 3; break; default: sw = 2; }
  printf ("%d %lu %d %d %d %d %zu %zu\n", t.total (), c, (int) k, sw, x.id + b.tag.id, a.w, sizeof (Tree::Leaf), sizeof (Tree::Leaf::Tag));
  return 0;   // g++: 30 2 6 3 9 10 8 4
}

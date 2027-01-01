// unitsdefn: one class over two units, its members (constructor, destructor, method, static method, static data member)
// defined outside it in one unit; an inline method in the class and one outside it in this header, in both
struct Counter {
  int n;
  static int made;             // a static data member, defined in the other unit
  Counter (int start);         // a constructor, defined there
  ~Counter ();                 // a destructor, defined there
  int add (int k);             // a method, defined there
  static int total ();         // a static method, defined there
  int twice () const { return n * 2; }   // inline in the class: every unit has it
  inline int thrice () const;            // inline outside the class, in this header: every unit has it
};
inline int Counter::thrice () const { return n * 3; }
extern int dropped;

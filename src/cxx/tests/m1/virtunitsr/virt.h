// virtunitsr: a dynamic class whose key function (~Shape) and one virtual are defined in the second unit, one inline; a
// derived class in the third unit overrides the out-of-line one
struct Shape {
  int id;
  Shape (int i);
  virtual ~Shape ();
  virtual int area () const;
  virtual int sides () const { return 0; }
};
struct Square : Shape {
  int s;
  Square (int i, int side);
  int area () const override;
  int sides () const override { return 4; }
};
Shape *make (int k);
extern int gone;

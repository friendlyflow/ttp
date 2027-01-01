// virtunitsr: virtunits's units in another order: the derived class's first (this one), main (virtunitsr/main.cc), the key
// function's last (virtunitsr/shape.cc)
#include "virtunitsr/virt.h"
Square::Square (int i, int side) : Shape (i), s (side) {}
int Square::area () const { return s * s; }
Shape *make (int k) { if (k) return new Square (k, k + 1); return new Shape (7); }

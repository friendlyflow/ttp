#include "virt.h"
Square::Square (int i, int side) : Shape (i), s (side) {}
int Square::area () const { return s * s; }
Shape *make (int k) { if (k) return new Square (k, k + 1); return new Shape (7); }

#include "virt.h"
int gone = 0;
Shape::Shape (int i) : id (i) {}
Shape::~Shape () { gone += id; }
int Shape::area () const { return 0; }

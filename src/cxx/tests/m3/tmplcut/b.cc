#include "../tmplcut.h"
int other (QC *c, QL *l) { return c->d + (int) l->d + c->tag () * 100 + l->tag () * 1000; }

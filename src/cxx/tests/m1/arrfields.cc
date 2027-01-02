// arrfields: classes with array fields of classes with a constructor (blockranges' range[1] of blockrange (long, long),
// msym_bunch's contents of a class with default member initializers) that the program never builds, only uses in memory
// it has (gdb's block.h, minsyms.c): their constructors C++ would make are not made, and nothing stops
struct blockrange { blockrange (long s, long e) : m_start (s), m_end (e) { } long m_start, m_end; };
struct blockranges { int nranges; struct blockrange range[1]; };
struct sym { long v = 0; int k = 1; };
struct bunch { bunch *next; sym contents[4]; };
int main () { static long buf[16]; blockranges *r = (blockranges *) buf; r->nranges = 1; bunch *b = (bunch *) buf; b->contents[1].k = 3; return r->nranges - 1 + b->contents[1].k - 3; }

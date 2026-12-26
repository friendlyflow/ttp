// Buf's and Small's members, the same on both sides (each side has its own copy of them)
Buf::Buf (int k) : n (k), id (k) { }
Buf::Buf (const Buf &o) : n (o.n), id (o.id + 1000) { n_copies++; }
Buf::Buf (Buf &&o) : n (o.n), id (o.id) { o.n = 0; n_moves++; }
Buf::~Buf () { n_dtors += n; }
Small::Small (int k) : v (k) { }
Small::Small (const Small &o) : v (o.v + 1) { n_copies++; }
Small::~Small () { n_dtors += 100; }
Base::Base (int k) : i (k), c ('b') { }
int Base::get () const { return i; }
Der::Der (int k) : Base (k), d ('d'), s (300) { }
int Der::sum () const { return i + c + d + s; }
NBase::NBase (int v) : k (v) { }
NBase::NBase (const NBase &o) : k (o.k + 1) { n_copies++; }
NBase::~NBase () { n_dtors += k; }
NDer::NDer (int v) : NBase (v), m (v * 2) { }


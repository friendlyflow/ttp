// Buf's and Small's members, the same on both sides (each side has its own copy of them)
Buf::Buf (int k) : n (k), id (k) { }
Buf::Buf (const Buf &o) : n (o.n), id (o.id + 1000) { n_copies++; }
Buf::Buf (Buf &&o) : n (o.n), id (o.id) { o.n = 0; n_moves++; }
Buf::~Buf () { n_dtors += n; }
Small::Small (int k) : v (k) { }
Small::Small (const Small &o) : v (o.v + 1) { n_copies++; }
Small::~Small () { n_dtors += 100; }

int fb () { struct L { long y, z; long get () const { return y * z; } }; L l { 2, 3 }; return (int) l.get () * 100 + (int) (sizeof (L) / sizeof (long)); }

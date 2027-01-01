namespace { struct W { long v, w; long get () const { return v + w; } }; }
int fb () { W w { 4, 5 }; return (int) w.get () * 100 + (int) (sizeof (W) / sizeof (long)); }

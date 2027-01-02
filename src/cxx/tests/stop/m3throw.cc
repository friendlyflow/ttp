// stops, not yet: a throw expression
int check (int v) { if (v < 0) throw v; return v; }
int main () { return check (0); }

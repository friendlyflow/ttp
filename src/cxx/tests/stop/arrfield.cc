// stops, not yet: an array of a class with a constructor or destructor
struct W { int x; W () : x (7) { } };
struct S { W a[2]; int n; };
int main () { S s; return s.a[1].x - 7; }

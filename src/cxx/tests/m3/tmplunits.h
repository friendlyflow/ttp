template <typename T> struct Box { T v; Box (T x) : v (x) { } T get () const { return v; } T twice () const; static int made; };
template <typename T> T Box<T>::twice () const { return v + v; }
template <typename T> int Box<T>::made = 5;

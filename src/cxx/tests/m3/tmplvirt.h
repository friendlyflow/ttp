template <typename T> struct Shape { T k; Shape (T x) : k (x) { } virtual T area () const { return k; } virtual ~Shape () { } static int made; };
template <typename T> int Shape<T>::made = 7;
template <typename T> struct Sq : Shape<T> { Sq (T x) : Shape<T> (x) { } T area () const { return this->k * this->k; } };

// stops: static_cast takes const or volatile away
// static_cast may not take const away (const_cast does): g++ refuses it
int main () { const int i = 3; int *p = static_cast<int *> (&i); return *p; }

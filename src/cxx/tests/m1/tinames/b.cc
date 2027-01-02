// tinames' second unit: a class of its own unnamed namespace, named as tinames.cc's
#include <typeinfo>
namespace { struct U { virtual ~U () { } }; }
static U ub0;
const std::type_info &ub () { return typeid (ub0); }

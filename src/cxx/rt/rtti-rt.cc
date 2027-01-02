// The C++ runtime's RTTI (A-cxx batch 4, Q23c of 2027-01-01): read after the unit, libstdc++'s <typeinfo> first (its
// include guard makes it nothing where the unit has it); type_info's out-of-line members, the Itanium ABI's three
// class type_infos (their fields as libsupc++'s cxxabi.h has them: ttpc makes the objects, typeinfo for S), and
// __dynamic_cast. M4 reads libsupc++'s tinfo.cc, class_type_info.cc, si_class_type_info.cc, vmi_class_type_info.cc and
// dyncast.cc in its place, of the same names and layouts.
#include <typeinfo>
namespace __cxxabiv1 {
  class __class_type_info : public std::type_info {
  public:
    // (no constructor: ttpc makes the objects, as data; libsupc++'s explicit __class_type_info (const char *) is for g++'s
    // code, and csema does not yet take a base named with :: in a constructor's inits, nor the bare type_info there)
    virtual ~__class_type_info ();
  };
  class __si_class_type_info : public __class_type_info {
  public:
    const __class_type_info *__base_type;
    virtual ~__si_class_type_info ();
  };
  struct __base_class_type_info {
    const __class_type_info *__base_type;
    long __offset_flags;
    enum __offset_flags_masks { __virtual_mask = 0x1, __public_mask = 0x2, __hwm_bit = 2, __offset_shift = 8 };
  };
  class __vmi_class_type_info : public __class_type_info {
  public:
    unsigned int __flags;
    unsigned int __base_count;
    __base_class_type_info __base_info[1];
    virtual ~__vmi_class_type_info ();
  };
  __class_type_info::~__class_type_info () { }
  __si_class_type_info::~__si_class_type_info () { }
  __vmi_class_type_info::~__vmi_class_type_info () { }
}
namespace std {
  type_info::~type_info () { }
  bool type_info::__is_pointer_p () const { return false; }
  bool type_info::__is_function_p () const { return false; }
  bool type_info::__do_catch (const type_info *__t, void **, unsigned) const { return *this == *__t; }
  bool type_info::__do_upcast (const __cxxabiv1::__class_type_info *, void **) const { return false; }
#if !__GXX_TYPEINFO_EQUALITY_INLINE
  // (arm's EABI: the comparisons out of line, as libsupc++'s tinfo.cc and tinfo2.cc have them; as <typeinfo>'s inline
  // ones elsewhere, a name with * first, a unit's own class's, equal only at its own address)
  bool type_info::__equal (const type_info &__arg) const _GLIBCXX_NOEXCEPT
  { return __name[0] != '*' && __builtin_strcmp (__name, __arg.name ()) == 0; }
  bool type_info::operator== (const type_info &__arg) const _GLIBCXX_NOEXCEPT
  { return __name == __arg.__name || __equal (__arg); }
  bool type_info::before (const type_info &__arg) const _GLIBCXX_NOEXCEPT
  {
    if (__name[0] != '*' || __arg.__name[0] != '*') return __builtin_strcmp (__name, __arg.__name) < 0;
    return __name < __arg.__name;
  }
#endif
}
#include "dyncast.inc"
// ttpc's calls for what g++ writes inline: dynamic_cast<void *> (p), the most derived object's address (its offset to
// top, vtable word -2); typeid of an object reached through an address, its vtable's word -1; an object at 0 there is
// g++'s std::bad_typeid, which nothing catches until M4: libstdc++'s message, then abort (item 6)
namespace __csema_rt { extern "C" { void abort (void) __attribute__ ((__noreturn__)); extern struct _IO_FILE *stderr; int fputs (const char *, struct _IO_FILE *); } }
extern "C" void *__csema_dynamic_whole (const void *p)
{
  if (!p) return 0;
  const __csema_dc::off_t *vt = *reinterpret_cast<const __csema_dc::off_t *const *> (p);
  return const_cast<char *> (static_cast<const char *> (p) + vt[-2]);
}
extern "C" const std::type_info *__csema_typeid (const void *p)
{
  if (!p) {
    __csema_rt::fputs ("terminate called after throwing an instance of 'std::bad_typeid'\n  what():  std::bad_typeid\n", __csema_rt::stderr);
    __csema_rt::abort ();
  }
  return reinterpret_cast<const std::type_info *const *> (*reinterpret_cast<const void *const *> (p))[-1];
}
// (what csema wants of the runtime where the program uses RTTI, besides __dynamic_cast: the three classes' vtables,
// which the type_infos ttpc makes point into; a root of csema's, never called)
extern "C" void __csema_rtti_keep (__cxxabiv1::__class_type_info *a, __cxxabiv1::__si_class_type_info *b, __cxxabiv1::__vmi_class_type_info *c)
{
  a->~__class_type_info ();
  b->~__si_class_type_info ();
  c->~__vmi_class_type_info ();
}

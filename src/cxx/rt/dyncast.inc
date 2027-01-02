// __dynamic_cast of the C++ runtime (A-cxx batch 4, Q23c: read after the unit; M4 takes libsupc++'s in its place):
// C++'s rules ([expr.dynamic.cast] 8) over the Itanium type_infos, walked in full (no hint used): (1) where the object
// at src is a public base of exactly one object of the type dst derived from it, that one; else (2) where it is a
// public base of the most derived object, that object's one public dst, if its dst is unambiguous; else 0
namespace __csema_dc {
  typedef __PTRDIFF_TYPE__ off_t;
  struct node { const char *addr; const __cxxabiv1::__class_type_info *t; int up; int epub; int pub; };  // epub: its edge from up is public; pub: all the way from the most derived
  enum { ROOM = 512, VIRT = 1, PUB = 2, SHIFT = 8 };  // (__base_class_type_info's __virtual_mask, __public_mask, __offset_shift)
  struct walk { node n[ROOM]; int count; int full; };
  // every subobject of the object at a (type t), its parent up and whether the path to it is public all the way
  static void visit (walk &w, const char *a, const __cxxabiv1::__class_type_info *t, int up, int epub)
  {
    if (w.count >= ROOM) { w.full = 1; return; }
    int me = w.count++;
    w.n[me].addr = a; w.n[me].t = t; w.n[me].up = up; w.n[me].epub = epub; w.n[me].pub = epub && (up < 0 || w.n[up].pub);
    if (typeid (*t) == typeid (__cxxabiv1::__si_class_type_info)) {
      const __cxxabiv1::__si_class_type_info *s = static_cast<const __cxxabiv1::__si_class_type_info *> (t);
      visit (w, a, s->__base_type, me, 1);
    } else if (typeid (*t) == typeid (__cxxabiv1::__vmi_class_type_info)) {
      const __cxxabiv1::__vmi_class_type_info *v = static_cast<const __cxxabiv1::__vmi_class_type_info *> (t);
      for (unsigned i = 0; i < v->__base_count; i++) {
        long of = v->__base_info[i].__offset_flags;
        off_t o = of >> SHIFT;
        if (of & VIRT) o = *reinterpret_cast<const off_t *> (*reinterpret_cast<const char *const *> (a) + o);
        visit (w, a + o, v->__base_info[i].__base_type, me, (of & PUB) != 0);
      }
    }
  }
  static int same (const std::type_info *x, const std::type_info *y) { return *x == *y; }
}
namespace __cxxabiv1 {
  extern "C" void *__dynamic_cast (const void *src, const __class_type_info *src_t, const __class_type_info *dst_t, __csema_dc::off_t hint)
  {
    using namespace __csema_dc;
    (void) hint;
    // (0 is 0: g++'s caller checks it, ttpc's call leaves it to here)
    if (!src) return 0;
    const off_t *vt = *reinterpret_cast<const off_t *const *> (src);
    const char *whole = static_cast<const char *> (src) + vt[-2];
    const __class_type_info *whole_t = reinterpret_cast<const __class_type_info *const *> (vt)[-1];
    static walk w;
    w.count = 0; w.full = 0;
    visit (w, whole, whole_t, -1, 1);
    if (w.full) return 0;
    // (1) the dst objects the object at src is a public base of, by every path to it
    const char *one = 0; int ones = 0, srcpub = 0;
    for (int i = 0; i < w.count; i++) {
      if (w.n[i].addr != src || !same (w.n[i].t, src_t)) continue;
      if (w.n[i].pub) srcpub = 1;
      int pub = 1;
      for (int k = i, j = w.n[i].up; j >= 0; k = j, j = w.n[j].up) {
        pub = pub && w.n[k].epub;
        if (!pub) break;
        if (same (w.n[j].t, dst_t)) { if (!ones) { one = w.n[j].addr; ones = 1; } else if (w.n[j].addr != one) ones = 2; }
      }
    }
    if (ones == 1) return const_cast<char *> (one);
    if (!srcpub) return 0;
    // (2) the most derived object's dst, one and public
    const char *d = 0; int ds = 0, dpub = 0;
    for (int i = 0; i < w.count; i++) {
      if (!same (w.n[i].t, dst_t)) continue;
      if (!d) { d = w.n[i].addr; ds = 1; } else if (w.n[i].addr != d) ds++;
      if (w.n[i].pub) dpub = 1;
    }
    return ds == 1 && dpub ? const_cast<char *> (d) : 0;
  }
}

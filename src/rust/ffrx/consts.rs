// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// consts.rs: consts and statics held in memory (q7 c). rustc works a const
// (or a static's initializer) out into an allocation: its bytes in rustc's
// layout and, at some offsets, the address of another allocation, a static,
// a function or a vtable. ffrx writes each allocation as a global:
//
//   typed   when its type is only numbers, bool, char, pointers (&str,
//           Option<&T> among them), arrays, tuples and structs of those,
//           with nothing uninitialised but padding: one item per field
//   bytes   else: a `<name> bytes` struct of `at K:` fields, runs of bytes
//           and the pointers among them, and its items
//
// Names: `<const path> alloc N` for a const's allocations (numbered as
// ffrx meets them), a static by its path, `<name> + K` an alias global for
// a pointer into an array allocation (a global's item cannot add to an
// address).

use super::*;
use rustc_abi::Size;
use rustc_middle::mir::interpret::{alloc_range, AllocId, Allocation, GlobalAlloc, Scalar};

// what an allocation's global was written as: its type when typed
#[derive(Clone)]
pub(super) struct AllocG<'tcx> {
    pub name: String,
    pub ty: Option<Ty<'tcx>>,
}

impl<'tcx> Prog<'tcx> {
    // the other crates' statics in .init_array (std's ARGV_INIT_ARRAY, its
    // #[used] function that keeps glibc's argc and argv for env::args, at
    // .init_array.00099; aarch64's RUST_LSE_INIT at .init_array.90): no use
    // names them, so each is a constructor here, of the section's priority
    // (99, 90; the C layer's section mark has none), that calls the static's
    // function with what glibc's start passes .init_array's (argc, argv,
    // envp)
    pub(super) fn init_array_fns(&mut self) -> Res<()> {
        let tcx = self.tcx;
        for c in super::code_crates(tcx) {
            for i in 0..tcx.num_extern_def_ids(c) {
                let d = DefId { krate: c, index: rustc_hir::def_id::DefIndex::from_usize(i) };
                if !matches!(tcx.def_kind(d), DefKind::Static { .. }) || tcx.is_foreign_item(d) {
                    continue;
                }
                let Some(sec) = tcx.codegen_fn_attrs(d).link_section else { continue };
                let sec = sec.as_str();
                let prio = if sec == ".init_array" {
                    None
                } else if let Some(n) = sec.strip_prefix(".init_array.") {
                    Some(n.parse::<u32>().map_err(|_| format!("not yet: the section {} of {}", sec, path_str(tcx, d)))?)
                } else {
                    continue;
                };
                let t = tcx.type_of(d).instantiate_identity().skip_normalization();
                let ty::FnPtr(sig_tys, _) = t.kind() else {
                    return Err(format!("not yet: the .init_array static {} of {}", path_str(tcx, d), show(t)));
                };
                let n = sig_tys.skip_binder().inputs().len();
                let ca = tcx.eval_static_initializer(d).map_err(|_| format!("the static {} does not work out", path_str(tcx, d)))?;
                let a = ca.inner();
                let none = || format!("not yet: the .init_array static {} of no function", path_str(tcx, d));
                let Ok(Scalar::Ptr(ptr, _)) = a.read_scalar(&tcx, alloc_range(Size::ZERO, Size::from_bytes(self.ty.word)), true) else {
                    return Err(none());
                };
                let GlobalAlloc::Function { instance } = tcx.global_alloc(ptr.provenance.alloc_id()) else {
                    return Err(none());
                };
                let f = self.want(Instance::new_raw(instance.def_id(), instance.args))?;
                let pp = || vec![leaf("u8"), leaf("* pointer"), leaf("* pointer")];
                let params = [("argc", vec![leaf("i32")]), ("argv", pp()), ("envp", pp())];
                if n > params.len() {
                    return Err(format!("not yet: the .init_array function of {} takes {}", path_str(tcx, d), n));
                }
                // constructor / 99: the priority its child
                let mut k = vec![match prio {
                    Some(q) => node("constructor", vec![leaf(q.to_string())]),
                    None => leaf("constructor"),
                }];
                k.push(leaf("void"));
                for (q, ty) in &params[..n] {
                    k.push(node(format!("{}:", q), ty.clone()));
                }
                k.push(if n == 0 { leaf(f) } else { node(f, params[..n].iter().map(|(q, _)| leaf(*q)).collect()) });
                k.push(leaf("return"));
                self.funcs.push(node(fit_name(&format!("{} init", path_str(tcx, d))) + ":", k));
            }
        }
        Ok(())
    }
    // the global of a Memory allocation; pointee: the type a pointer to it
    // reads at off (its global is typed as that, or an array of it, if it can)
    pub(super) fn alloc_global(&mut self, id: AllocId, owner: &str, pointee: Option<Ty<'tcx>>, off: u64) -> Res<AllocG<'tcx>> {
        if let Some(g) = self.allocs.get(&id) {
            return Ok(g.clone());
        }
        let tcx = self.tcx;
        let ca = match tcx.global_alloc(id) {
            GlobalAlloc::Memory(ca) => ca,
            _ => return Err("not yet: a const's address that is not memory".into()),
        };
        let a = ca.inner();
        let size = a.size().bytes();
        let k = self.alloc_n.entry(owner.to_string()).or_insert(0);
        *k += 1;
        let name = fit_name(&format!("{} alloc {}", owner, k));
        if size == 0 {
            // an empty allocation (an empty slice's, a ZST's: rg's
            // &Logger(())): no bytes, but an address of its alignment: a
            // zero of an int that wide
            let w = match a.align.bytes() {
                1 => "u8",
                2 => "u16",
                4 => "u32",
                _ => "u64",
            };
            let g = AllocG { name: name.clone(), ty: None };
            self.allocs.insert(id, g.clone());
            self.globals.push(node(format!("{}:", name), vec![leaf(w), leaf("0")]));
            return Ok(g);
        }
        // the type to write it as
        let mut want = None;
        if let Some(u) = pointee {
            if let Ok((us, _)) = self.ty.size_align(u) {
                if us == size && off == 0 {
                    want = Some(u);
                } else if us > 0 && size % us == 0 && off % us == 0 {
                    want = Some(Ty::new_array(tcx, u, size / us));
                }
            }
        }
        let want = match want {
            Some(t) if self.typeable(a, 0, t) => Some(t),
            _ => None,
        };
        let g = AllocG { name: name.clone(), ty: want };
        self.allocs.insert(id, g.clone());
        self.write_global(&name, a, want, owner)?;
        Ok(g)
    }

    // a literal's bytes that are no text of the C layer (past 255 bytes, a
    // NUL in them, not UTF-8): a global u8 array, `<function> alloc N`
    pub(super) fn lit_global(&mut self, owner: &str, b: &[u8]) -> Res<String> {
        if b.is_empty() {
            return Err("not yet: an empty byte text".into());
        }
        // one global of the same bytes in a function (both of its passes)
        let key = (owner.to_string(), b.to_vec());
        if let Some(n) = self.lits.get(&key) {
            return Ok(n.clone());
        }
        let k = self.alloc_n.entry(owner.to_string()).or_insert(0);
        *k += 1;
        let name = fit_name(&format!("{} alloc {}", owner, k));
        let mut kids = vec![node("array", vec![leaf("u8"), leaf(b.len().to_string())])];
        kids.extend(groups(b.iter().map(|x| leaf(x.to_string())).collect())?);
        self.globals.push(node(format!("{}:", name), kids));
        self.lits.insert(key, name.clone());
        Ok(name)
    }

    // a static's global: its path (a foreign one's link name, written by
    // the C side), its initializer as an allocation
    pub(super) fn static_global(&mut self, d: DefId) -> Res<AllocG<'tcx>> {
        if let Some(g) = self.statics.get(&d) {
            return Ok(g.clone());
        }
        let tcx = self.tcx;
        if matches!(tcx.def_kind(d), DefKind::Static { nested: true, .. }) {
            // a static's nested allocation (the memory a static's pointer
            // reaches, bstr's ALIGNED::{nested#0}): no type of its own, its
            // bytes under its path
            let name = fit_name(&path_str(tcx, d));
            let ca = tcx.eval_static_initializer(d).map_err(|_| format!("the static {} does not work out", name))?;
            let g = AllocG { name: name.clone(), ty: None };
            self.statics.insert(d, g.clone());
            self.write_global(&name, ca.inner(), None, &name)?;
            return Ok(g);
        }
        let t = tcx.type_of(d).instantiate_identity().skip_normalization();
        let t = tcx.normalize_erasing_regions(self.ty.env, ty::Unnormalized::new_wip(t));
        if tcx.is_foreign_item(d) && matches!(tcx.codegen_fn_attrs(d).import_linkage, Some(rustc_hir::attrs::Linkage::ExternalWeak)) {
            // #[linkage = "extern_weak"] static NAME: Option<fn ..> (std's
            // weak! and syscall!): its value is the symbol's address, in a
            // global of its own (rustc's _rust_extern_with_linkage_NAME)
            let ln = self.link_name(d);
            let name = fit_name(&format!("{} weak", ln));
            if self.index.as_ref().is_some_and(|x| !x.contains(ln.trim_end_matches('\''))) && self.weak_decl.insert(ln.clone()) {
                // one glibc in ff has not (std's posix_spawn_file_actions_addchdir):
                // a weak declaration, its address 0, as ld leaves an undefined weak
                self.globals.push(node(format!("{}:", ln), vec![leaf("weak"), leaf("function"), leaf("void")]));
            }
            let mut k = self.ty.run(t)?;
            k.push(node(":", vec![leaf(ln), leaf("& address")]));
            self.globals.push(node(format!("{}:", name), k));
            let g = AllocG { name, ty: Some(t) };
            self.statics.insert(d, g.clone());
            return Ok(g);
        }
        if tcx.is_foreign_item(d) {
            let g = AllocG { name: self.link_name(d), ty: Some(t) };
            self.statics.insert(d, g.clone());
            return Ok(g);
        }
        let attrs = tcx.codegen_fn_attrs(d);
        let name = if attrs.flags.intersects(CodegenFnAttrFlags::NO_MANGLE | CodegenFnAttrFlags::RUSTC_STD_INTERNAL_SYMBOL) || attrs.symbol_name.is_some() {
            self.link_name(d)
        } else {
            fit_name(&path_str(tcx, d))
        };
        let ca = tcx.eval_static_initializer(d).map_err(|_| format!("the static {} does not work out", name))?;
        let a = ca.inner();
        let want = if self.typeable(a, 0, t) { Some(t) } else { None };
        let g = AllocG { name: name.clone(), ty: want };
        self.statics.insert(d, g.clone());
        self.write_global(&name, a, want, &name)?;
        if tcx.is_thread_local_static(d) {
            // #[thread_local]: the C layer's thread local (TLS; arm's a global)
            self.globals.last_mut().unwrap().kids.insert(0, leaf("thread local"));
        }
        if let Some(sec) = tcx.codegen_fn_attrs(d).link_section {
            // #[link_section]: the C layer's section; .init_array.00099's
            // priority dropped (the C layer lays out .init_array, the
            // startup's, by its whole name)
            let sec = sec.as_str();
            let sec = [".preinit_array", ".init_array", ".fini_array"].into_iter().find(|a| sec == *a || sec.starts_with(&format!("{}.", a))).unwrap_or(sec);
            let k = &mut self.globals.last_mut().unwrap().kids;
            k.insert(0, leaf(sec));
            k.insert(0, leaf("section"));
        }
        Ok(g)
    }

    // name: / type / items, typed or as bytes
    fn write_global(&mut self, name: &str, a: &Allocation, t: Option<Ty<'tcx>>, owner: &str) -> Res<()> {
        let kids = match t {
            Some(t) => {
                let mut k = self.ty.run(t)?;
                let it = self.items(a, 0, t, owner)?;
                k.extend(groups(it)?);
                k
            }
            None => self.bytes_items(name, a, owner)?,
        };
        self.globals.push(node(format!("{}:", name), kids));
        Ok(())
    }

    // can a value of type t at off be written typed: every byte that is
    // not padding initialised, a pointer only where t has one
    fn typeable(&mut self, a: &Allocation, off: u64, t: Ty<'tcx>) -> bool {
        let tcx = self.tcx;
        if self.ty.is_zst(t) {
            return true;
        }
        let Ok((size, _)) = self.ty.size_align(t) else { return false };
        if off + size > a.size().bytes() {
            return false;
        }
        let w = self.ty.word;
        let plain = |a: &Allocation, off: u64, n: u64| a.read_scalar(&tcx, alloc_range(Size::from_bytes(off), Size::from_bytes(n)), false).is_ok();
        let ptr_ok = |a: &Allocation, off: u64| match a.read_scalar(&tcx, alloc_range(Size::from_bytes(off), Size::from_bytes(w)), true) {
            Ok(Scalar::Ptr(p, _)) => !matches!(tcx.global_alloc(p.provenance.alloc_id()), GlobalAlloc::TypeId { .. }),
            Ok(Scalar::Int(_)) => true,
            Err(_) => false,
        };
        match t.kind() {
            _ if self.ty.is_pair(t) => false,
            ty::Bool | ty::Char | ty::Int(_) | ty::Uint(_) => plain(a, off, size),
            // a finite float: its exact hex literal
            ty::Float(ty::FloatTy::F32 | ty::FloatTy::F64) => match a.read_scalar(&tcx, alloc_range(Size::from_bytes(off), Size::from_bytes(size)), false) {
                Ok(s) => s.to_bits(Size::from_bytes(size)).discard_err().is_some_and(|b| float_item(b, size).is_some()),
                Err(_) => false,
            },
            ty::Ref(..) | ty::RawPtr(..) if self.ty.is_fat_ptr(t) => ptr_ok(a, off) && (ptr_ok(a, off + w)),
            ty::Ref(..) | ty::RawPtr(..) | ty::FnPtr(..) => ptr_ok(a, off),
            ty::Array(e, _) => {
                let n = match self.ty.layout(t) {
                    Ok(l) => l.fields.count() as u64,
                    Err(_) => return false,
                };
                if n == 0 {
                    return true;
                }
                let es = size / n;
                if self.ty.is_pair(*e) {
                    return false;
                }
                if matches!(e.kind(), ty::Int(_) | ty::Uint(_) | ty::Bool | ty::Char) {
                    // numbers: all of it initialised, no pointer in it
                    return plain(a, off, size.min(16)) && a.init_mask().is_range_initialized(alloc_range(Size::from_bytes(off), Size::from_bytes(size))).is_ok()
                        && a.provenance().range_empty(alloc_range(Size::from_bytes(off), Size::from_bytes(size)), &tcx);
                }
                (0..n).all(|i| self.typeable(a, off + i * es, *e))
            }
            ty::Adt(adt, _) if adt.is_enum() => match self.ty.enum_repr(t) {
                Ok(Some(EnumRepr::NullPtr { .. })) => ptr_ok(a, off),
                _ => false,
            },
            ty::Adt(adt, _) if adt.is_union() => false,
            ty::Adt(..) | ty::Tuple(..) | ty::Closure(..) => {
                let Ok(fl) = self.ty.fields(t, 0) else { return false };
                fl.iter().all(|f| f.ty.is_none_or(|ft| self.typeable(a, off + f.offset, ft)))
            }
            _ => false,
        }
    }

    // a value's items, as a declaration of type t takes them after its type
    fn items(&mut self, a: &Allocation, off: u64, t: Ty<'tcx>, owner: &str) -> Res<Vec<Node>> {
        let tcx = self.tcx;
        let w = self.ty.word;
        let (size, _) = self.ty.size_align(t)?;
        Ok(match t.kind() {
            ty::Bool | ty::Char | ty::Int(_) | ty::Uint(_) => {
                let s = a.read_scalar(&tcx, alloc_range(Size::from_bytes(off), Size::from_bytes(size)), false).map_err(|_| "a const's number".to_string())?;
                let bits = s.to_bits(Size::from_bytes(size)).discard_err().ok_or("a const's number")?;
                vec![leaf(int_item(bits, matches!(t.kind(), ty::Int(_)), size * 8))]
            }
            ty::Float(_) => {
                let s = a.read_scalar(&tcx, alloc_range(Size::from_bytes(off), Size::from_bytes(size)), false).map_err(|_| "a const's float".to_string())?;
                let bits = s.to_bits(Size::from_bytes(size)).discard_err().ok_or("a const's float")?;
                let (neg, lit) = float_item(bits, size).ok_or("a const's float that is not finite")?;
                // a negative one: a - before it, in a : of its own
                if neg { vec![node(":", vec![leaf("-"), leaf(lit)])] } else { vec![leaf(lit)] }
            }
            ty::Ref(_, p, _) | ty::RawPtr(p, _) if self.ty.is_fat_ptr(t) => {
                let meta = a.read_scalar(&tcx, alloc_range(Size::from_bytes(off + w), Size::from_bytes(w)), true).map_err(|_| "a fat pointer's metadata".to_string())?;
                let mut k = Vec::new();
                match (p.kind(), meta) {
                    (ty::Str | ty::Slice(_), Scalar::Int(len)) => {
                        let len = len.to_bits_unchecked() as u64;
                        let elem = match p.kind() {
                            ty::Slice(e) => *e,
                            _ => tcx.types.u8,
                        };
                        match self.text_at(a, off, len) {
                            Some(s) if p.is_str() => {
                                k.push(node("cast", vec![leaf("u8"), leaf("* pointer")]));
                                k.push(crate::tree::text_leaf(s));
                            }
                            _ => k.push(self.ptr_item(a, off, Some(elem), owner)?),
                        }
                        k.push(leaf(len.to_string()));
                    }
                    (ty::Dynamic(..), Scalar::Ptr(vp, _)) => {
                        // the data's type: the vtable's
                        let data = match tcx.global_alloc(vp.provenance.alloc_id()) {
                            GlobalAlloc::VTable(c, _) if !self.ty.is_zst(c) => Some(c),
                            _ => None,
                        };
                        k.push(self.ptr_item(a, off, data, owner)?);
                        k.push(self.ptr_item(a, off + w, None, owner)?);
                    }
                    // a struct whose last field is a slice (regex-automata's
                    // &AlignAs<[u8], u32>): its address, the tail's length
                    (ty::Adt(..), Scalar::Int(len)) if matches!(tcx.struct_tail_for_codegen(*p, self.ty.env).kind(), ty::Slice(_) | ty::Str) => {
                        k.push(self.ptr_item(a, off, None, owner)?);
                        k.push(leaf((len.to_bits_unchecked() as u64).to_string()));
                    }
                    _ => return Err(format!("not yet: a const {} in memory", show(t))),
                }
                k
            }
            ty::Ref(_, p, _) | ty::RawPtr(p, _) => {
                let p = if self.ty.is_zst(*p) { None } else { Some(*p) };
                vec![self.ptr_item(a, off, p, owner)?]
            }
            ty::FnPtr(..) => vec![self.ptr_item(a, off, None, owner)?],
            ty::Array(e, _) => {
                let n = self.ty.layout(t)?.fields.count() as u64;
                let es = if n == 0 { 0 } else { size / n };
                let mut k = Vec::new();
                for i in 0..n {
                    k.push(self.item(a, off + i * es, *e, owner)?);
                }
                k
            }
            ty::Adt(adt, _) if adt.is_enum() => {
                // Option<&T>: the pointer alone (q2's NullPtr)
                let Some(EnumRepr::NullPtr { data_variant, .. }) = self.ty.enum_repr(t)? else {
                    return Err(format!("not yet: a const enum {} typed", show(t)));
                };
                let pt = self.ty.fields(t, data_variant)?[0].ty.ok_or("a NullPtr enum")?;
                self.items(a, off, pt, owner)?
            }
            ty::Adt(..) | ty::Tuple(..) | ty::Closure(..) => {
                // the fields in memory order, a `:` for each pad struct_def puts
                let fl = self.ty.fields(t, 0)?;
                let pads = self.ty.pads(&fl, self.ty.size_align(t)?.1)?;
                let mut k = Vec::new();
                for (f, pad) in fl.iter().zip(pads) {
                    if pad {
                        k.push(node(":", vec![]));
                    }
                    match f.ty {
                        Some(ft) => k.push(self.item(a, off + f.offset, ft, owner)?),
                        None => k.push(node(":", vec![])),
                    }
                }
                k
            }
            _ => return Err(format!("not yet: a const {} in memory", show(t))),
        })
    }

    // a value as one item among a struct's or an array's: a `:` around an
    // aggregate's (and a fat pointer's) items
    fn item(&mut self, a: &Allocation, off: u64, t: Ty<'tcx>, owner: &str) -> Res<Node> {
        let agg = match t.kind() {
            ty::Array(..) | ty::Tuple(..) | ty::Closure(..) => true,
            ty::Adt(adt, _) => !adt.is_enum(),
            _ => self.ty.is_fat_ptr(t),
        };
        let k = self.items(a, off, t, owner)?;
        if agg || k.len() != 1 {
            return Ok(node(":", groups(k)?));
        }
        Ok(k.into_iter().next().unwrap())
    }

    // what a thin pointer type points to (through Option<&T>'s NullPtr)
    pub(super) fn thin_pointee(&mut self, t: Ty<'tcx>) -> Option<Ty<'tcx>> {
        match t.kind() {
            ty::Ref(_, p, _) | ty::RawPtr(p, _) => (!self.ty.is_zst(*p) && self.ty.is_thin_ptr(t)).then_some(*p),
            ty::Adt(adt, _) if adt.is_enum() => match self.ty.enum_repr(t) {
                Ok(Some(EnumRepr::NullPtr { data_variant, .. })) => {
                    let pt = self.ty.fields(t, data_variant).ok()?.first()?.ty?;
                    self.thin_pointee(pt)
                }
                _ => None,
            },
            _ => None,
        }
    }

    // the bytes at off as a text, when they are one ttpc writes as a leaf
    fn text_at(&self, a: &Allocation, off: u64, len: u64) -> Option<String> {
        let tcx = self.tcx;
        let Ok(Scalar::Ptr(p, _)) = a.read_scalar(&tcx, alloc_range(Size::from_bytes(off), Size::from_bytes(self.ty.word)), true) else {
            return None;
        };
        let (prov, at) = p.prov_and_relative_offset();
        let GlobalAlloc::Memory(ca) = tcx.global_alloc(prov.alloc_id()) else { return None };
        let t = ca.inner();
        if at.bytes() != 0 || t.size().bytes() != len || len == 0 || len > 255 {
            return None;
        }
        let r = alloc_range(Size::ZERO, t.size());
        if t.init_mask().is_range_initialized(r).is_err() || !t.provenance().range_empty(r, &tcx) {
            return None;
        }
        let b = t.inspect_with_uninit_and_ptr_outside_interpreter(0..len as usize);
        let s = std::str::from_utf8(b).ok()?;
        if s.contains('\0') {
            return None;
        }
        Some(s.to_string())
    }

    // a pointer's item: a global's (or a function's, a vtable's) address,
    // an alias for one into an array, or the number of one without a target
    pub(super) fn ptr_item(&mut self, a: &Allocation, off: u64, pointee: Option<Ty<'tcx>>, owner: &str) -> Res<Node> {
        let tcx = self.tcx;
        let s = a.read_scalar(&tcx, alloc_range(Size::from_bytes(off), Size::from_bytes(self.ty.word)), true).map_err(|_| "a const's pointer".to_string())?;
        match s {
            // an address without a target (a dangling one, 0): a number, cast
            Scalar::Int(i) => Ok(node(":", vec![node("cast", vec![leaf("void"), leaf("* pointer")]), leaf(lit_u(i.to_bits_unchecked()))])),
            Scalar::Ptr(p, _) => {
                let (prov, at) = p.prov_and_relative_offset();
                if let GlobalAlloc::TypeId { .. } = tcx.global_alloc(prov.alloc_id()) {
                    // a TypeId's part: no target, its offset is the hash's
                    // bits (as rustc's codegen writes it)
                    return Ok(node(":", vec![node("cast", vec![leaf("void"), leaf("* pointer")]), leaf(lit_u(at.bytes() as u128))]));
                }
                let (n, rest) = self.target(prov.alloc_id(), at.bytes(), pointee, owner)?;
                let ad = node(":", vec![leaf(n), leaf("& address")]);
                if rest == 0 {
                    return Ok(ad);
                }
                Ok(node(":", vec![node("cast", vec![leaf("u8"), leaf("* pointer")]), ad, leaf("+"), leaf(rest.to_string())]))
            }
        }
    }

    // the name whose address a pointer to (id, at) is
    pub(super) fn target(&mut self, id: AllocId, at: u64, pointee: Option<Ty<'tcx>>, owner: &str) -> Res<(String, u64)> {
        let tcx = self.tcx;
        let g = match tcx.global_alloc(id) {
            GlobalAlloc::Memory(ca) if ca.inner().size().bytes() == 0 => {
                return Ok((self.alloc_global(id, owner, pointee, 0)?.name, 0));
            }
            GlobalAlloc::Memory(_) => self.alloc_global(id, owner, pointee, at)?,
            GlobalAlloc::Static(d) => self.static_global(d)?,
            GlobalAlloc::Function { instance } => {
                if at != 0 {
                    return Err("a function's address plus some".into());
                }
                let i = match instance.def {
                    InstanceKind::Item(_) | InstanceKind::Shim(ty::ShimKind::Reify(..)) => Instance::new_raw(instance.def_id(), instance.args),
                    _ => instance,
                };
                return Ok((self.want(i)?, 0));
            }
            GlobalAlloc::VTable(t, preds) => {
                if at != 0 {
                    return Err("a vtable's address plus some".into());
                }
                let dyn_ty = Ty::new_dynamic(tcx, preds, tcx.lifetimes.re_erased);
                return Ok((self.vtable(t, dyn_ty)?, 0));
            }
            GlobalAlloc::TypeId { .. } => return Err("not yet: a TypeId in a const".into()),
        };
        if at == 0 {
            return Ok((g.name, 0));
        }
        // into an array: an alias at an element
        let es = match g.ty.map(|t| *t.kind()) {
            Some(ty::Array(e, _)) => self.ty.size_align(e)?.0,
            _ => 0,
        };
        if es == 0 || at % es != 0 {
            // else (a field of a struct of tables: encoding_rs's
            // SINGLE_BYTE_DATA) the global and the bytes past it, which
            // ptr_item adds (alias takes an array's element only)
            return Ok((g.name, at));
        }
        let n = fit_name(&format!("{} + {}", g.name, at));
        if self.aliases.insert(n.clone()) {
            self.globals.push(node(format!("{}:", n), vec![leaf("alias"), leaf(g.name), leaf(at.to_string())]));
        }
        Ok((n, 0))
    }

    // an allocation as bytes: its `<name> bytes` struct (runs of bytes, the
    // pointers among them), the global's type and items
    fn bytes_items(&mut self, name: &str, a: &Allocation, owner: &str) -> Res<Vec<Node>> {
        let tcx = self.tcx;
        let w = self.ty.word;
        let size = a.size().bytes();
        let ptrs: Vec<u64> = a.provenance().ptrs().iter().map(|(o, _)| o.bytes()).collect();
        let sname = fit_name(&format!("{} bytes", name));
        let mut fields = vec![leaf("struct")];
        let natural = if ptrs.is_empty() { 1 } else { w };
        if a.align.bytes() > natural {
            fields.push(node("align", vec![leaf(a.align.bytes().to_string())]));
        }
        let mut items = vec![leaf(sname.clone())];
        let mut cur = 0u64;
        let run = |fields: &mut Vec<Node>, items: &mut Vec<Node>, from: u64, to: u64| {
            if to <= from {
                return;
            }
            fields.push(node(format!("at {}:", from), vec![node("array", vec![leaf("u8"), leaf((to - from).to_string())])]));
            let b = a.inspect_with_uninit_and_ptr_outside_interpreter(from as usize..to as usize);
            let bl: Vec<Node> = b.iter().map(|x| leaf(x.to_string())).collect();
            items.push(node(":", groups(bl).unwrap_or_default()));
        };
        for o in ptrs {
            if o % w != 0 || o < cur {
                return Err(format!("not yet: a pointer at {} in the bytes of {}", o, name));
            }
            run(&mut fields, &mut items, cur, o);
            fields.push(node(format!("at {}:", o), vec![leaf("u8"), leaf("* pointer")]));
            items.push(self.ptr_item(a, o, None, owner)?);
            cur = o + w;
        }
        run(&mut fields, &mut items, cur, size);
        if size == 0 {
            return Err(format!("not yet: the empty allocation {}", name));
        }
        let _ = tcx;
        if fields.len() > 255 {
            // past a node's 255: the runs and pointers in parts, a struct
            // `<name> bytes <k>` each of 254 at most, its item theirs in a :
            // (each part starts at a word's multiple: a pointer's offset or
            // the end of one, so no padding comes between them)
            let head = if fields.len() > 1 && fields[1].is("align") { 2 } else { 1 };
            let fl = fields.split_off(head);
            let it = items.split_off(1);
            let parts = fl.len().div_ceil(254);
            if head + parts > 255 {
                return Err(format!("not yet: the bytes of {} in more than {} runs", name, 254 * (255 - head)));
            }
            for (k, (fc, ic)) in fl.chunks(254).zip(it.chunks(254)).enumerate() {
                let pname = fit_name(&format!("{} bytes {}", name, k));
                let at = fc[0].content_str();
                let mut pf = vec![leaf("struct")];
                pf.extend(fc.iter().cloned());
                self.ty.defs.push(node(format!("{}:", pname), pf));
                fields.push(node(at, vec![leaf(pname)]));
                items.push(node(":", ic.to_vec()));
            }
        }
        let items = groups(items)?;
        self.ty.defs.push(node(format!("{}:", sname), fields));
        Ok(items)
    }
}

// a number's item: signed ones as the C layer reads them
fn int_item(bits: u128, signed: bool, size: u64) -> String {
    if signed && size < 128 && size > 0 {
        let v = ((bits << (128 - size)) as i128) >> (128 - size);
        if v < 0 && v >= i32::MIN as i128 {
            return format!("-{}", -v);
        }
        if v < 0 {
            return format!("0x{:x}", bits & ((1u128 << size) - 1));
        }
    }
    lit_u(bits)
}

// a list of items past the 255 children a node holds: items words of 255
// each (language.ff.txt)
fn groups(v: Vec<Node>) -> Res<Vec<Node>> {
    if v.len() <= 255 {
        return Ok(v);
    }
    if v.len() > 255 * 254 {
        return Err("not yet: a const of more than 64770 items".into());
    }
    Ok(v.chunks(255).map(|c| node("items", c.to_vec())).collect())
}

// a float's exact hex literal (f after a float's) and its sign; infinity
// and a NaN one exponent past the range, a NaN's payload its fraction (the
// C layer's IEEE bits: 0x1p+1024, 0x1.8p+1024)
pub(super) fn float_item(bits: u128, size: u64) -> Option<(bool, String)> {
    let (mbits, ebits) = match size {
        4 => (23u32, 8u32),
        8 => (52, 11),
        _ => return None,
    };
    let neg = (bits >> (mbits + ebits)) & 1 == 1;
    let e = ((bits >> mbits) & ((1 << ebits) - 1)) as i64;
    let m = bits & ((1u128 << mbits) - 1);
    let bias = (1i64 << (ebits - 1)) - 1;
    // the fraction's hex digits: mbits rounded up to a multiple of 4
    let digits = mbits.div_ceil(4);
    let frac = m << (digits * 4 - mbits);
    let (lead, exp) = if e == 0 { (0, 1 - bias) } else if e == (1 << ebits) - 1 { (1, bias + 1) } else { (1, e - bias) };
    let mut s = if frac == 0 { format!("0x{}p{:+}", lead, if e == 0 && m == 0 { 0 } else { exp }) } else {
        let f = format!("{:0w$x}", frac, w = digits as usize);
        format!("0x{}.{}p{:+}", lead, f.trim_end_matches('0'), exp)
    };
    if size == 4 {
        s.push('f');
    }
    Some((neg, s))
}

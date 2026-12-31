// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// types.rs: Rust's types as the ff C layer's, laid out as rustc 1.99.1 lays
// them out (q0 a): a type run per type; a struct per struct, tuple and
// closure, its fields in rustc's memory order at rustc's offsets (a padding
// field where the C layer's own layout of that order would differ); an enum
// with several variants a union of one struct per variant (q2), a tag field
// in each variant that has one, and a `... variant` function that reads which
// variant a value is; an enum whose niche is a thin pointer the pointer alone;
// a fat pointer a struct per pointee (q4: `&[u32]`, `&str`, `&dyn T`).
// Names are paths with their generic arguments (q1 a), tuple fields _0.

use crate::tree::{fit_name, leaf, node, Node};
use rustc_abi::{FieldIdx, Primitive, Size, TagEncoding, VariantIdx, Variants};
use rustc_middle::ty::layout::{LayoutCx, TyAndLayout};
use rustc_middle::ty::print::{with_no_trimmed_paths, with_no_visible_paths, with_resolve_crate_name};
use rustc_middle::ty::{self, Ty, TyCtxt};
use rustc_span::def_id::DefId;
use std::collections::{HashMap, HashSet};

pub type Res<T> = Result<T, String>;

// a printed type or path: crate names first, definition paths, closures by
// their def path (-Zspan-free-formats)
pub fn show<T: std::fmt::Display>(t: T) -> String {
    unlife(with_resolve_crate_name!(with_no_trimmed_paths!(with_no_visible_paths!(format!("{}", t)))))
}

fn path_str0(tcx: TyCtxt<'_>, def: DefId) -> String {
    unlife(with_resolve_crate_name!(with_no_trimmed_paths!(with_no_visible_paths!(tcx.def_path_str(def)))))
}

pub fn path_str(tcx: TyCtxt<'_>, def: DefId) -> String {
    numbered(tcx, def, path_str0(tcx, def))
}

pub fn path_args_str<'tcx>(tcx: TyCtxt<'tcx>, def: DefId, args: ty::GenericArgsRef<'tcx>) -> String {
    let args = tcx.erase_and_anonymize_regions(args);
    let s = unlife(with_resolve_crate_name!(with_no_trimmed_paths!(with_no_visible_paths!(tcx.def_path_str_with_args(def, args)))));
    numbered(tcx, def, s)
}

// q9 (a): a named segment of the path (an item, not a closure or an impl)
// whose disambiguator N is over 0 is written name#N: two fn do_panic in one
// function's blocks print the same path, rustc keeps them apart by N
fn numbered(tcx: TyCtxt<'_>, def: DefId, mut s: String) -> String {
    let mut d = Some(def);
    // the deepest first: an insertion there leaves the shallower prefixes as they are
    while let Some(id) = d {
        let key = tcx.def_key(id);
        let dd = key.disambiguated_data;
        if dd.disambiguator > 0 && dd.data.get_opt_name().is_some() && !matches!(dd.data, rustc_hir::definitions::DefPathData::Closure) {
            let pre = path_str0(tcx, id);
            if s.starts_with(&pre) && !s[pre.len()..].starts_with('#') {
                s.insert_str(pre.len(), &format!("#{}", dd.disambiguator));
            }
        }
        d = key.parent.map(|p| DefId { krate: id.krate, index: p });
    }
    s
}

// erased lifetimes say nothing in a name: Location<'_> is Location; a
// closure's type is its path, {closure@main::{closure#0}} main::{closure#0}
fn unlife(s: String) -> String {
    let s = s.replace("<'_>", "").replace("'_, ", "").replace(", '_", "").replace("&'_ ", "&").replace("<'static>", "");
    // a path's lifetime arguments gone: no :: left alone (as_ref::<'_>)
    let mut s = s.replace("::::", "::");
    while s.ends_with("::") {
        s.truncate(s.len() - 2);
    }
    let mut out = String::new();
    let mut rest = s.as_str();
    while let Some(i) = rest.find("{closure@") {
        out.push_str(&rest[..i]);
        let body = &rest[i + 9..];
        let mut depth = 1;
        let mut end = body.len();
        for (j, c) in body.char_indices() {
            match c {
                '{' => depth += 1,
                '}' => {
                    depth -= 1;
                    if depth == 0 {
                        end = j;
                        break;
                    }
                }
                _ => {}
            }
        }
        out.push_str(&body[..end]);
        rest = if end < body.len() { &body[end + 1..] } else { "" };
    }
    out.push_str(rest);
    out
}

#[derive(Clone)]
pub struct Field<'tcx> {
    pub idx: Option<usize>, // the Rust field's index; None for padding and the tag
    pub name: String,
    pub ty: Option<Ty<'tcx>>, // None: padding (an array of u8) or the tag
    pub offset: u64,
}

#[derive(Clone)]
pub enum EnumRepr {
    // a union of variant structs; tag_offset0: the union has a tag member too
    Union { name: String, variant_fn: String, variants: Vec<String> },
    // the niche is a thin pointer that fills the whole value (Option<&T>):
    // the pointer alone, 0 for the one variant without data
    NullPtr { variant_fn: String, data_variant: usize, null_variant: usize },
}

pub struct Types<'tcx> {
    pub tcx: TyCtxt<'tcx>,
    pub env: ty::TypingEnv<'tcx>,
    pub defs: Vec<Node>,
    pub fns: Vec<Node>, // the variant functions
    names: HashMap<Ty<'tcx>, String>,
    fields: HashMap<(Ty<'tcx>, usize), Vec<Field<'tcx>>>,
    enums: HashMap<Ty<'tcx>, EnumRepr>,
    pub reserved: HashSet<String>,
    pub word: u64, // the pointer size in bytes
    pub store: crate::store::Stores<'tcx>, // the other crates' THIR
    // the dyn types whose vtable struct a type names (a pointer to a dyn
    // that no vtable of one type reaches still needs the struct)
    pub vt_named: std::cell::RefCell<Vec<Ty<'tcx>>>,
    // arm's u128 pair: whether a type names it, the helpers a value uses
    pub pair_used: std::cell::Cell<bool>,
    pub pair_helpers: std::cell::RefCell<std::collections::BTreeSet<String>>,
}

// a pattern type (core's `*const T is !null`, `u32 is 1..`) is its base
// type: the pattern only tells rustc of a niche, which the layout has
pub fn unpat<'tcx>(t: Ty<'tcx>) -> Ty<'tcx> {
    match t.kind() {
        ty::Pat(b, _) => unpat(*b),
        _ => t,
    }
}

pub fn int_word(bits: u64, signed: bool) -> &'static str {
    match (bits, signed) {
        (8, false) => "u8",
        (16, false) => "u16",
        (32, false) => "u32",
        (64, false) => "u64",
        (128, false) => "u128",
        (8, true) => "i8",
        (16, true) => "i16",
        (32, true) => "i32",
        (64, true) => "i64",
        _ => "i128",
    }
}

impl<'tcx> Types<'tcx> {
    pub fn new(tcx: TyCtxt<'tcx>, reserved: HashSet<String>) -> Self {
        let word = tcx.data_layout.pointer_size().bytes();
        Types {
            tcx,
            env: ty::TypingEnv::fully_monomorphized(),
            defs: Vec::new(),
            fns: Vec::new(),
            names: HashMap::new(),
            fields: HashMap::new(),
            enums: HashMap::new(),
            reserved,
            word,
            store: crate::store::Stores::new(tcx),
            vt_named: std::cell::RefCell::new(Vec::new()),
            pair_used: std::cell::Cell::new(false),
            pair_helpers: std::cell::RefCell::new(std::collections::BTreeSet::new()),
        }
    }

    // a u128 or an i128 on a target of 4-byte words: a u128 pair (pair.rs)
    pub fn is_pair(&self, t: Ty<'tcx>) -> bool {
        self.word == 4 && matches!(unpat(t).kind(), ty::Int(ty::IntTy::I128) | ty::Uint(ty::UintTy::U128))
    }

    // a call of the pair helper op (signed: its i128 one) on args
    pub fn pair_call(&self, op: &str, signed: bool, args: Vec<Node>) -> Node {
        let n = crate::pair::name(op, signed);
        self.pair_used.set(true);
        self.pair_helpers.borrow_mut().insert(n.clone());
        node(n, args)
    }

    pub fn layout(&self, t: Ty<'tcx>) -> Res<TyAndLayout<'tcx>> {
        self.tcx.layout_of(self.env.as_query_input(t)).map_err(|e| format!("no layout of {}: {:?}", show(t), e))
    }

    pub fn is_zst(&self, t: Ty<'tcx>) -> bool {
        if t.is_never() {
            return true;
        }
        self.layout(t).map(|l| l.is_zst()).unwrap_or(false)
    }

    pub fn needs_drop(&self, t: Ty<'tcx>) -> bool {
        t.needs_drop(self.tcx, self.env)
    }

    // a name for a local, parameter or field: not one of the shared page's
    // words (instructions, registers, keywords): those get a ' as csema's
    pub fn safe(&self, s: &str) -> String {
        if self.reserved.contains(s) || s == "tag" || s == "header" { format!("{}'", s) } else { s.to_string() }
    }

    fn usize_word(&self, signed: bool) -> &'static str {
        int_word(self.word * 8, signed)
    }

    pub fn is_thin_ptr(&self, t: Ty<'tcx>) -> bool {
        match t.kind() {
            ty::Ref(_, p, _) | ty::RawPtr(p, _) => p.is_sized(self.tcx, self.env),
            ty::FnPtr(..) => true,
            _ => false,
        }
    }

    pub fn is_fat_ptr(&self, t: Ty<'tcx>) -> bool {
        match t.kind() {
            ty::Ref(_, p, _) | ty::RawPtr(p, _) => !p.is_sized(self.tcx, self.env),
            _ => false,
        }
    }

    // the type run of a type that is not zero-sized
    // a closure's captures: rustc's for one of this crate, the store's else
    pub fn captures(&mut self, def: DefId) -> Res<Vec<crate::store::Cap>> {
        let tcx = self.tcx;
        match def.as_local() {
            Some(l) => Ok(tcx
                .closure_captures(l)
                .iter()
                .map(|c| crate::store::Cap {
                    var: c.get_root_variable(),
                    whole: c.place.projections.is_empty(),
                    by_ref: c.is_by_ref(),
                    name: c.to_string(tcx),
                    proj: crate::store::projs(&c.place),
                })
                .collect()),
            None => self.store.captures(def),
        }
    }

    pub fn run(&mut self, t: Ty<'tcx>) -> Res<Vec<Node>> {
        let t = unpat(self.tcx.erase_and_anonymize_regions(t));
        Ok(match t.kind() {
            ty::Bool => vec![leaf("u8")],
            ty::Char => vec![leaf("u32")],
            ty::Int(ty::IntTy::I128) | ty::Uint(ty::UintTy::U128) if self.word == 4 => {
                self.pair_used.set(true);
                vec![leaf(crate::pair::TYPE)]
            }
            ty::Int(i) => vec![leaf(match i {
                ty::IntTy::Isize => self.usize_word(true),
                _ => int_word(i.bit_width().unwrap(), true),
            })],
            ty::Uint(u) => vec![leaf(match u {
                ty::UintTy::Usize => self.usize_word(false),
                _ => int_word(u.bit_width().unwrap(), false),
            })],
            ty::Float(f) => vec![leaf(match f {
                ty::FloatTy::F32 => "float",
                ty::FloatTy::F64 => "double",
                _ => return Err(format!("not yet: {}", show(t))),
            })],
            ty::Never => vec![leaf("void")],
            ty::Tuple(l) if l.is_empty() => vec![leaf("void")],
            ty::Ref(_, p, _) | ty::RawPtr(p, _) => {
                if self.is_fat_ptr(t) {
                    vec![leaf(self.fat_name(*p)?)]
                } else if self.is_zst(*p) || matches!(p.kind(), ty::Foreign(_)) {
                    vec![leaf("void"), leaf("* pointer")]
                } else {
                    let mut r = self.run(*p)?;
                    r.push(leaf("* pointer"));
                    r
                }
            }
            ty::Array(e, _) => {
                let n = self.layout(t)?.fields.count();
                let mut k = self.run(*e)?;
                k.push(leaf(n.to_string()));
                vec![node("array", k)]
            }
            ty::FnPtr(..) => {
                let n = self.fn_type(t)?;
                vec![leaf(n), leaf("* pointer")]
            }
            // an uninhabited type (an empty enum): never a value, as !
            ty::Adt(..) | ty::Tuple(..) if matches!(self.layout(t)?.variants, Variants::Empty) => vec![leaf("void")],
            ty::Adt(..) | ty::Tuple(..) | ty::Closure(..) => {
                let n = self.aggregate(t)?;
                if let Some(EnumRepr::NullPtr { data_variant, .. }) = self.enums.get(&t).cloned() {
                    // the pointer alone
                    let pt = self.fields[&(t, data_variant)][0].ty.unwrap();
                    return self.run(pt);
                }
                vec![leaf(n)]
            }
            _ => {
                if std::env::var("FFRX_BT").is_ok() {
                    eprintln!("{}", std::backtrace::Backtrace::force_capture());
                }
                return Err(format!("not yet: the type {}", show(t)));
            }
        })
    }

    // a function pointer's type: name: / function / result / parameters
    pub fn fn_type(&mut self, t: Ty<'tcx>) -> Res<String> {
        if let Some(n) = self.names.get(&t) {
            return Ok(n.clone());
        }
        let sig = t.fn_sig(self.tcx);
        let sig = self.tcx.normalize_erasing_late_bound_regions(self.env, sig);
        let name = fit_name(&show(t));
        let mut kids = vec![leaf("function")];
        let rust = rust_abi(sig.abi());
        kids.extend(self.ret_run_abi(sig.output(), rust)?);
        let mut i = 0;
        for a in sig.inputs() {
            if self.is_zst(*a) {
                continue;
            }
            kids.push(node(format!("a{}:", i), self.arg_run(*a, rust)?));
            i += 1;
        }
        if self.sret(sig.output(), rust)? {
            kids.push(node(format!("a{}:", i), self.ptr_run(sig.output())?));
        }
        self.names.insert(t, name.clone());
        self.defs.push(node(format!("{}:", name), kids));
        Ok(name)
    }

    pub fn ret_run(&mut self, t: Ty<'tcx>) -> Res<Vec<Node>> {
        if self.is_zst(t) { Ok(vec![leaf("void")]) } else { self.pass_run(t) }
    }

    // does a Rust-ABI call pass a value of t by address (rustc's
    // PassMode::Indirect)? A struct, enum, tuple, closure or array (as
    // its struct, q8 a) past 16 bytes, on every target (a scalar, a pair
    // of words or less goes as itself). The callee owns what it gets:
    // it copies it to its own local first
    pub fn indirect(&mut self, t: Ty<'tcx>) -> Res<bool> {
        if !matches!(t.kind(), ty::Adt(..) | ty::Tuple(..) | ty::Closure(..) | ty::Array(..)) || self.is_zst(t) || !t.is_sized(self.tcx, self.env) {
            return Ok(false);
        }
        Ok(self.size_align(t)?.0 > INDIRECT)
    }

    // does a Rust-ABI function give a result of t in the caller's place
    // (indirect, as an argument): its address the last parameter, the
    // function void
    pub fn sret(&mut self, t: Ty<'tcx>, rust: bool) -> Res<bool> {
        Ok(rust && !t.is_never() && self.indirect(t)?)
    }

    // a result's type run by the ABI: void for an sret
    pub fn ret_run_abi(&mut self, t: Ty<'tcx>, rust: bool) -> Res<Vec<Node>> {
        if self.sret(t, rust)? { Ok(vec![leaf("void")]) } else { self.ret_run(t) }
    }

    // the address of a value of t as it crosses a call: pass_run, * pointer
    pub fn ptr_run(&mut self, t: Ty<'tcx>) -> Res<Vec<Node>> {
        let mut r = self.pass_run(t)?;
        r.push(leaf("* pointer"));
        Ok(r)
    }

    // a parameter's type run, by the call's ABI: a Rust one's big
    // aggregate by address (indirect)
    pub fn arg_run(&mut self, t: Ty<'tcx>, rust: bool) -> Res<Vec<Node>> {
        if rust && self.indirect(t)? {
            let mut r = self.run(t)?;
            r.push(leaf("* pointer"));
            return Ok(r);
        }
        self.pass_run(t)
    }

    // a parameter's or a result's type run: an array crosses a call as a
    // struct of it (q8 a), every other type as itself
    pub fn pass_run(&mut self, t: Ty<'tcx>) -> Res<Vec<Node>> {
        if matches!(t.kind(), ty::Array(..)) && !self.is_zst(t) {
            return Ok(vec![leaf(self.arr_struct(t)?)]);
        }
        self.run(t)
    }

    // the struct an array type crosses a call as (q8 a): named as Rust
    // writes the type, its one field _0 the array
    pub fn arr_struct(&mut self, t: Ty<'tcx>) -> Res<String> {
        let t = unpat(self.tcx.erase_and_anonymize_regions(t));
        if let Some(n) = self.names.get(&t) {
            return Ok(n.clone());
        }
        let name = fit_name(&show(t));
        let run = self.run(t)?;
        self.names.insert(t, name.clone());
        self.defs.push(node(format!("{}:", name), vec![leaf("struct"), node("_0:", run)]));
        Ok(name)
    }

    // the struct of a fat pointer to an unsized pointee: &[T], &str, &dyn T
    pub fn fat_name(&mut self, pointee: Ty<'tcx>) -> Res<String> {
        let key = Ty::new_imm_ref(self.tcx, self.tcx.lifetimes.re_erased, pointee);
        if let Some(n) = self.names.get(&key) {
            return Ok(n.clone());
        }
        let name = fit_name(&format!("&{}", show(pointee)));
        let w = self.usize_word(false);
        let def = match pointee.kind() {
            ty::Slice(e) => {
                let mut p = if self.is_zst(*e) { vec![leaf("void")] } else { self.run(*e)? };
                p.push(leaf("* pointer"));
                node(format!("{}:", name), vec![leaf("struct"), node("ptr:", p), node("len:", vec![leaf(w)])])
            }
            ty::Str => node(
                format!("{}:", name),
                vec![leaf("struct"), node("ptr:", vec![leaf("u8"), leaf("* pointer")]), node("len:", vec![leaf(w)])],
            ),
            ty::Dynamic(..) => {
                let vt = self.vtable_struct_name(pointee);
                node(
                    format!("{}:", name),
                    vec![
                        leaf("struct"),
                        node("data:", vec![leaf("void"), leaf("* pointer")]),
                        node("vtable:", vec![leaf(vt), leaf("* pointer")]),
                    ],
                )
            }
            ty::Adt(..) if matches!(self.dst_tail(pointee).kind(), ty::Slice(_) | ty::Str) => {
                // a custom DST: its struct's address and the tail's length
                let s = self.aggregate(pointee)?;
                node(format!("{}:", name), vec![leaf("struct"), node("ptr:", vec![leaf(s), leaf("* pointer")]), node("len:", vec![leaf(w)])])
            }
            ty::Adt(..) if matches!(self.dst_tail(pointee).kind(), ty::Dynamic(..)) => {
                // a custom DST with a dyn tail (RcInner<dyn T>): its struct's
                // address and the tail's vtable
                let s = self.aggregate(pointee)?;
                let vt = self.vtable_struct_name(self.dst_tail(pointee));
                node(format!("{}:", name), vec![leaf("struct"), node("ptr:", vec![leaf(s), leaf("* pointer")]), node("vtable:", vec![leaf(vt), leaf("* pointer")])])
            }
            _ => return Err(format!("not yet: a pointer to {}", show(pointee))),
        };
        self.names.insert(key, name.clone());
        self.defs.push(def);
        Ok(name)
    }

    // the unsized tail of a type (a slice, str, dyn), or the type
    pub fn dst_tail(&self, t: Ty<'tcx>) -> Ty<'tcx> {
        self.tcx.struct_tail_for_codegen(t, self.env)
    }

    pub fn vtable_struct_name(&self, dyn_ty: Ty<'tcx>) -> String {
        self.vt_named.borrow_mut().push(dyn_ty);
        self.vtable_struct_name_quiet(dyn_ty)
    }

    pub fn vtable_struct_name_quiet(&self, dyn_ty: Ty<'tcx>) -> String {
        fit_name(&format!("{} vtable", show(dyn_ty).trim_start_matches("dyn ")))
    }

    // the name of a struct, tuple, closure or enum; defines it the first time
    pub fn aggregate(&mut self, t: Ty<'tcx>) -> Res<String> {
        let t = self.tcx.erase_and_anonymize_regions(t);
        if let Some(n) = self.names.get(&t) {
            return Ok(n.clone());
        }
        let name = fit_name(&show(t));
        self.names.insert(t, name.clone());
        let l = self.layout(t)?;
        match l.variants {
            Variants::Multiple { .. } => self.define_enum(t, &name, l)?,
            Variants::Empty => {
                // uninhabited: never a value, as ! (void)
                self.names.insert(t, "void".to_string());
                return Ok("void".to_string());
            }
            Variants::Single { index } => {
                let is_union = matches!(t.kind(), ty::Adt(adt, _) if adt.is_union());
                let fl = self.variant_fields(t, l, index)?;
                let def = if is_union {
                    self.union_def(&name, &fl, l.size.bytes(), l.align.abi.bytes())?
                } else {
                    self.struct_def(&name, &fl, l.size.bytes(), l.align.abi.bytes())?
                };
                self.fields.insert((t, index.as_usize()), fl);
                self.defs.push(def);
            }
        }
        Ok(name)
    }

    // the fields of one variant (or of a struct), in rustc's memory order
    fn variant_fields(&mut self, t: Ty<'tcx>, l: TyAndLayout<'tcx>, v: VariantIdx) -> Res<Vec<Field<'tcx>>> {
        let cx = LayoutCx::new(self.tcx, self.env);
        let vl = l.for_variant(&cx, v);
        let mut fl = Vec::new();
        let (names, tys): (Vec<String>, Vec<Ty<'tcx>>) = match t.kind() {
            ty::Adt(adt, args) => {
                let var = adt.variant(v);
                (
                    var.fields.iter().map(|f| f.name.to_string()).collect(),
                    var.fields.iter().map(|f| f.ty(self.tcx, args).skip_normalization()).collect(),
                )
            }
            ty::Tuple(l) => ((0..l.len()).map(|i| i.to_string()).collect(), l.iter().collect()),
            ty::Closure(def, args) => {
                let tys: Vec<Ty<'tcx>> = args.as_closure().upvar_tys().iter().collect();
                let names = self.captures(*def)?.into_iter().map(|c| c.name).collect();
                (names, tys)
            }
            _ => return Err(format!("not yet: the fields of {}", show(t))),
        };
        for (i, fty) in tys.iter().enumerate() {
            let fty = unpat(self.tcx.normalize_erasing_regions(self.env, ty::Unnormalized::new_wip(*fty)));
            if fty.is_sized(self.tcx, self.env) && self.is_zst(fty) {
                continue;
            }
            let n = &names[i];
            let n = if n.chars().all(|c| c.is_ascii_digit()) { format!("_{}", n) } else { self.safe(n) };
            let n = n.replace('.', " ");
            fl.push(Field { idx: Some(i), name: n, ty: Some(fty), offset: vl.fields.offset(i).bytes() });
        }
        fl.sort_by_key(|f| f.offset);
        Ok(fl)
    }

    // name: / struct / [align / n] / fields at rustc's offsets, padding where
    // the C layer's layout of that order would put a field elsewhere
    fn struct_def(&mut self, name: &str, fl: &[Field<'tcx>], size: u64, align: u64) -> Res<Node> {
        let mut kids = vec![leaf("struct")];
        // repr(packed): the C layer's packed record, each field aligned to 1
        // and placed at rustc's offset by pads; repr(packed(N)), N > 1, an
        // align N after it (the record's alignment and size rustc's), its
        // fields' offsets still rustc's by pads
        let packed = self.is_packed(fl, align)?;
        if packed {
            kids.push(leaf("packed"));
        }
        let mut body = Vec::new();
        let mut off = 0u64;
        let mut cal = 1u64;
        let mut npad = 0;
        for f in fl {
            // a custom DST's dyn tail: no field (its offset is the vtable's
            // align's; field_place computes it)
            // (or a struct of one, Request's Tagged<dyn Erased>)
            if let Some(t) = f.ty && matches!(self.tcx.struct_tail_for_codegen(t, self.env).kind(), ty::Dynamic(..)) {
                continue;
            }
            let (fs, fa, run) = match f.ty {
                // a custom DST's slice or str tail: an array without a count (C's flexible array)
                Some(t) if !t.is_sized(self.tcx, self.env) => {
                    // (or a struct of nothing but such a tail, OsStr's Slice:
                    // the tail's array in its place)
                    let tail = self.dst_tail(t);
                    let e = match tail.kind() {
                        ty::Slice(e) if t == tail || self.layout(t)?.size.bytes() == 0 => *e,
                        ty::Str if t == tail || self.layout(t)?.size.bytes() == 0 => self.tcx.types.u8,
                        _ => return Err(format!("not yet: the unsized field {} of {}", show(t), name)),
                    };
                    (0, self.layout(e)?.align.abi.bytes(), vec![node("array", self.run(e)?)])
                }
                Some(t) => {
                    let l = self.layout(t)?;
                    (l.size.bytes(), l.align.abi.bytes(), self.run(t)?)
                }
                None => (0, 1, vec![]),
            };
            let fa = if packed { 1 } else { fa };
            let at = (off + fa - 1) / fa * fa;
            if at > f.offset {
                return Err(format!("not yet: {} lays {} at {}, before the C layer's {}", name, f.name, f.offset, at));
            }
            if at < f.offset {
                body.push(node(format!("pad {}:", npad), vec![node("array", vec![leaf("u8"), leaf((f.offset - off).to_string())])]));
                npad += 1;
            }
            body.push(node(format!("{}:", f.name), run));
            off = f.offset + fs;
            cal = cal.max(fa);
        }
        if align > cal {
            kids.push(node("align", vec![leaf(align.to_string())]));
            cal = align;
        }
        let csize = (off + cal - 1) / cal * cal;
        if csize < size {
            body.push(node(format!("pad {}:", npad), vec![node("array", vec![leaf("u8"), leaf((size - off).to_string())])]));
        } else if csize > size {
            return Err(format!("not yet: {} is {} bytes, the C layer's {}", name, size, csize));
        }
        kids.extend(body);
        Ok(node(format!("{}:", name), kids))
    }

    // for each field (in memory order), whether struct_def puts a pad
    // member before it
    pub fn pads(&mut self, fl: &[Field<'tcx>], align: u64) -> Res<Vec<bool>> {
        let packed = self.is_packed(fl, align)?;
        let mut off = 0u64;
        let mut out = Vec::new();
        for f in fl {
            let (fs, fa) = match f.ty {
                Some(t) => {
                    let l = self.layout(t)?;
                    (l.size.bytes(), if packed { 1 } else { l.align.abi.bytes() })
                }
                None => (0, 1),
            };
            let at = (off + fa - 1) / fa * fa;
            out.push(at < f.offset);
            off = f.offset + fs;
        }
        Ok(out)
    }

    // a repr(packed) record's fields (align its record's, rustc's): one is
    // more aligned than the record
    fn is_packed(&mut self, fl: &[Field<'tcx>], align: u64) -> Res<bool> {
        for f in fl {
            if let Some(t) = f.ty
                && t.is_sized(self.tcx, self.env)
                && self.layout(t)?.align.abi.bytes() > align
            {
                return Ok(true);
            }
        }
        Ok(false)
    }

    // a Rust union: name: / union / [align / n] / its fields, all at 0, and a
    // pad: array when rustc's size is more than the largest field's
    fn union_def(&mut self, name: &str, fl: &[Field<'tcx>], size: u64, align: u64) -> Res<Node> {
        let mut kids = vec![leaf("union")];
        let mut body = Vec::new();
        let mut cal = 1u64;
        let mut big = 0u64;
        for f in fl {
            if let Some(t) = f.ty {
                let l = self.layout(t)?;
                big = big.max(l.size.bytes());
                cal = cal.max(l.align.abi.bytes());
                body.push(node(format!("{}:", f.name), self.run(t)?));
            }
        }
        if align > cal {
            kids.push(node("align", vec![leaf(align.to_string())]));
            cal = align;
        }
        let csize = (big + cal - 1) / cal * cal;
        if csize < size {
            body.push(node("pad:", vec![node("array", vec![leaf("u8"), leaf(size.to_string())])]));
        } else if csize > size {
            return Err(format!("not yet: {} is {} bytes, the C layer's {}", name, size, csize));
        }
        kids.extend(body);
        Ok(node(format!("{}:", name), kids))
    }

    // the fields of a variant that are ZSTs and need a drop (a guard in a
    // struct, a closure's capture), by their Rust index: no field of the C
    // layer (fields() leaves ZSTs out), dropped by their glue of a dangling
    // address
    pub fn zst_drop_fields(&mut self, t: Ty<'tcx>, v: usize) -> Res<Vec<(usize, Ty<'tcx>)>> {
        let t = self.tcx.erase_and_anonymize_regions(t);
        let tys: Vec<Ty<'tcx>> = match t.kind() {
            ty::Adt(adt, args) if !adt.is_union() => adt.variant(VariantIdx::from_usize(v)).fields.iter().map(|f| f.ty(self.tcx, args).skip_normalization()).collect(),
            ty::Tuple(l) => l.iter().collect(),
            ty::Closure(_, args) => args.as_closure().upvar_tys().iter().collect(),
            _ => vec![],
        };
        let mut out = Vec::new();
        for (i, fty) in tys.into_iter().enumerate() {
            let fty = unpat(self.tcx.normalize_erasing_regions(self.env, ty::Unnormalized::new_wip(fty)));
            if fty.is_sized(self.tcx, self.env) && self.is_zst(fty) && self.needs_drop(fty) {
                out.push((i, fty));
            }
        }
        Ok(out)
    }

    // a dangling address of t's alignment (a ZST's place), as one value
    pub fn dangling_ptr(&self, t: Ty<'tcx>) -> Res<Node> {
        let a = self.layout(t)?.align.abi.bytes();
        Ok(node(":", vec![node("cast", vec![leaf("void"), leaf("* pointer")]), leaf(a.to_string())]))
    }

    pub fn fields(&mut self, t: Ty<'tcx>, v: usize) -> Res<Vec<Field<'tcx>>> {
        let t = self.tcx.erase_and_anonymize_regions(t);
        self.aggregate(t)?;
        if let Some(f) = self.fields.get(&(t, v)) {
            return Ok(f.clone());
        }
        // a variant rustc's layout has not (an enum of one inhabited variant,
        // Result<T, Infallible>'s Err): no fields, it is never there
        match self.layout(t)?.variants {
            Variants::Single { index } if index.as_usize() != v => return Ok(vec![]),
            Variants::Empty => return Ok(vec![]),
            _ => {}
        }
        Err(format!("no fields of {} variant {}", show(t), v))
    }

    pub fn field_name(&mut self, t: Ty<'tcx>, v: usize, idx: usize) -> Res<Option<String>> {
        Ok(self.fields(t, v)?.iter().find(|f| f.idx == Some(idx)).map(|f| f.name.clone()))
    }

    pub fn enum_repr(&mut self, t: Ty<'tcx>) -> Res<Option<EnumRepr>> {
        let t = self.tcx.erase_and_anonymize_regions(t);
        if let ty::Adt(adt, _) = t.kind() {
            if adt.is_enum() {
                let _ = self.aggregate(t)?;
                return Ok(self.enums.get(&t).cloned());
            }
        }
        Ok(None)
    }

    // the tag of an enum: its offset, its integer word, its encoding
    pub fn tag(&self, t: Ty<'tcx>) -> Res<(u64, &'static str, u64, TagEncoding<VariantIdx>)> {
        let l = self.layout(t)?;
        if let Variants::Multiple { tag, tag_encoding, tag_field, .. } = &l.variants {
            let off = l.fields.offset(tag_field.as_usize()).bytes();
            let (bits, signed) = match tag.primitive() {
                Primitive::Int(i, s) => (i.size().bits(), s),
                Primitive::Pointer(_) => (self.word * 8, false),
                _ => return Err(format!("not yet: the tag of {}", show(t))),
            };
            return Ok((off, int_word(bits, signed), bits, tag_encoding.clone()));
        }
        Err(format!("{} has no tag", show(t)))
    }

    fn define_enum(&mut self, t: Ty<'tcx>, name: &str, l: TyAndLayout<'tcx>) -> Res<()> {
        let ty::Adt(adt, _) = t.kind() else { return Err(format!("not yet: {}", show(t))) };
        let (toff, tword, bits, enc) = self.tag(t)?;
        let nv = adt.variants().len();
        let variant_fn = fit_name(&format!("{} variant", name));
        // a thin pointer's niche that fills the value: the pointer alone
        if let TagEncoding::Niche { untagged_variant, ref niche_variants, niche_start } = enc {
            if toff == 0 && l.size.bytes() == self.word && niche_start == 0 && nv == 2 {
                let fl = self.variant_fields(t, l, untagged_variant)?;
                let other = if untagged_variant.as_usize() == 0 { 1 } else { 0 };
                let ofl = self.variant_fields(t, l, VariantIdx::from_usize(other))?;
                if fl.len() == 1 && ofl.is_empty() && self.is_thin_ptr(fl[0].ty.unwrap()) && niche_variants.contains(&VariantIdx::from_usize(other)) {
                    let pt = fl[0].ty.unwrap();
                    let run = self.run(pt)?;
                    self.names.insert(t, String::new());
                    // the enum's type is the pointer's: no name of its own
                    let mut f = fl.clone();
                    f[0].name = String::new();
                    self.fields.insert((t, untagged_variant.as_usize()), f);
                    self.fields.insert((t, other), vec![]);
                    let mut ep = run.clone();
                    ep.push(leaf("* pointer"));
                    self.fns.push(node(
                        format!("{}:", variant_fn),
                        vec![
                            leaf("u64"),
                            node("e:", ep),
                            node(
                                "if",
                                vec![
                                    leaf("e"),
                                    leaf("* pointer"),
                                    leaf("=="),
                                    leaf("0"),
                                    node("return", vec![leaf(other.to_string())]),
                                ],
                            ),
                            node("return", vec![leaf(untagged_variant.as_usize().to_string())]),
                        ],
                    ));
                    self.enums.insert(
                        t,
                        EnumRepr::NullPtr { variant_fn, data_variant: untagged_variant.as_usize(), null_variant: other },
                    );
                    return Ok(());
                }
            }
        }
        let mut vnames = Vec::new();
        let mut members = Vec::new();
        for (vi, var) in adt.variants().iter_enumerated() {
            let mut fl = self.variant_fields(t, l, vi)?;
            let tagged = match &enc {
                TagEncoding::Direct => true,
                TagEncoding::Niche { untagged_variant, .. } => *untagged_variant != vi,
            };
            if tagged {
                fl.push(Field { idx: None, name: "tag".into(), ty: None, offset: toff });
                fl.sort_by_key(|f| f.offset);
            }
            let vname = fit_name(&format!("{} {}", name, var.name));
            // the tag's own field: its integer word
            let mut def = self.struct_def_tag(&vname, &fl, tword, bits / 8, l.size.bytes(), l.align.abi.bytes())?;
            if let Some(n) = def.kids.iter_mut().find(|k| k.is("tag:")) {
                n.kids = vec![leaf(tword)];
            }
            self.fields.insert((t, vi.as_usize()), fl);
            self.defs.push(def);
            let m = self.safe(&var.name.to_string());
            members.push(node(format!("{}:", m), vec![leaf(vname.clone())]));
            vnames.push(m);
        }
        let mut kids = vec![leaf("union")];
        if toff == 0 {
            kids.push(node("tag:", vec![leaf(tword)]));
        }
        kids.extend(members);
        self.defs.push(node(format!("{}:", name), kids));
        // the variant function (q2 b): reads which variant *e is
        let first_tagged = adt
            .variants()
            .indices()
            .find(|v| match &enc {
                TagEncoding::Direct => true,
                TagEncoding::Niche { untagged_variant, .. } => untagged_variant != v,
            })
            .unwrap();
        let tagread = if toff == 0 {
            node("e", vec![leaf("tag")])
        } else {
            node("e", vec![leaf(vnames[first_tagged.as_usize()].clone()), leaf("tag")])
        };
        let uword = int_word(bits, false);
        let mut body = vec![leaf("u64"), node("e:", vec![leaf(name), leaf("* pointer")])];
        match enc {
            TagEncoding::Direct => {
                // the tag holds the discriminant: back to the variant's index
                let ds: Vec<u128> = adt.discriminants(self.tcx).map(|(_, d)| d.val).collect();
                let same = ds.iter().enumerate().all(|(i, d)| *d == i as u128);
                if same {
                    body.push(node("return", vec![node("cast", vec![leaf("u64")]), tagread]));
                } else {
                    let mut sw = vec![node("cast", vec![leaf(uword)]), tagread];
                    let mut sw2 = vec![node(":", std::mem::take(&mut sw))];
                    for (i, d) in ds.iter().enumerate() {
                        let mask = if bits >= 128 { u128::MAX } else { (1u128 << bits) - 1 };
                        sw2.push(node("case", vec![leaf(lit_u(d & mask)), node("return", vec![leaf(i.to_string())])]));
                    }
                    body.push(node("switch", sw2));
                    body.push(node("return", vec![leaf("0")]));
                }
            }
            TagEncoding::Niche { untagged_variant, niche_variants, niche_start } => {
                let start = niche_variants.start.as_usize() as u128;
                let span = (niche_variants.last.as_usize() - niche_variants.start.as_usize()) as u128;
                body.push(node(
                    "r:",
                    vec![
                        leaf(uword),
                        node("cast", vec![leaf(uword)]),
                        node(":", vec![tagread, leaf("-"), leaf(lit_u(niche_start))]),
                    ],
                ));
                let mut ret = vec![leaf("r")];
                if start != 0 {
                    ret.extend([leaf("+"), leaf(start.to_string())]);
                }
                body.push(node("if", vec![leaf("r"), leaf("<="), leaf(lit_u(span)), node("return", ret)]));
                body.push(node("return", vec![leaf(untagged_variant.as_usize().to_string())]));
            }
        }
        self.fns.push(node(format!("{}:", variant_fn), body));
        self.enums.insert(t, EnumRepr::Union { name: name.to_string(), variant_fn, variants: vnames });
        Ok(())
    }

    fn struct_def_tag(&mut self, name: &str, fl: &[Field<'tcx>], _tw: &str, tsize: u64, size: u64, align: u64) -> Res<Node> {
        // the tag field is laid out as an integer of its size
        let mut fl2 = fl.to_vec();
        for f in fl2.iter_mut() {
            if f.idx.is_none() && f.name == "tag" {
                f.ty = Some(match tsize {
                    1 => self.tcx.types.u8,
                    2 => self.tcx.types.u16,
                    4 => self.tcx.types.u32,
                    8 => self.tcx.types.u64,
                    _ => self.tcx.types.u128,
                });
            }
        }
        self.struct_def(name, &fl2, size, align)
    }

    // the value a variant's tag field holds, if it has one
    pub fn tag_value(&self, t: Ty<'tcx>, v: usize) -> Res<Option<u128>> {
        let ty::Adt(adt, _) = t.kind() else { return Ok(None) };
        let (_, _, bits, enc) = self.tag(t)?;
        let mask = if bits >= 128 { u128::MAX } else { (1u128 << bits) - 1 };
        Ok(match enc {
            TagEncoding::Direct => Some(adt.discriminant_for_variant(self.tcx, VariantIdx::from_usize(v)).val & mask),
            TagEncoding::Niche { untagged_variant, niche_variants, niche_start } => {
                if untagged_variant.as_usize() == v {
                    None
                } else {
                    let rel = (v - niche_variants.start.as_usize()) as u128;
                    Some(rel.wrapping_add(niche_start) & mask)
                }
            }
        })
    }

    pub fn size_align(&self, t: Ty<'tcx>) -> Res<(u64, u64)> {
        let l = self.layout(t)?;
        Ok((l.size.bytes(), l.align.abi.bytes()))
    }
}

// an unsigned literal: decimal while it fits an int, else hex
pub fn lit_u(v: u128) -> String {
    if v <= i32::MAX as u128 { v.to_string() } else { format!("0x{:x}", v) }
}

#[allow(dead_code)]
fn _unused(_: FieldIdx, _: Size) {}

// past this many bytes a Rust-ABI call passes an aggregate by address
pub const INDIRECT: u64 = 16;

// is a call of this ABI ffrx's own (Rust's, rust-call's): its big
// aggregates by address; any other is the C ABI's
pub fn rust_abi(a: rustc_abi::ExternAbi) -> bool {
    matches!(a, rustc_abi::ExternAbi::Rust | rustc_abi::ExternAbi::RustCall | rustc_abi::ExternAbi::RustCold)
}

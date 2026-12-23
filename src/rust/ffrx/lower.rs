// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// lower.rs: the instances a program reaches, from their THIR, as functions
// of the ff C layer. rustc decides (types, layouts, which function a call
// reaches, what needs a drop); ffrx writes those decisions out (q0 a):
//
//   a call         its instance's path, the generic arguments in it (q1 a);
//                  a #[track_caller] callee takes a Location's address last
//   a match        a switch on the enum's `... variant` function (q2 b), or
//                  an if chain where a switch cannot hold it
//   a drop         a call of the type's drop_in_place::<T>, at the end of
//                  its scope, at a return or a break; a local that is moved
//                  somewhere has a live flag (q3 a), cleared at the move
//   &dyn T         a struct of the data and the vtable's address, a vtable
//                  global per (type, trait), a call through it (q4 a)
//   a closure      a struct of its captures and a `... body` function (q5 a)
//   a check        bounds and division by zero, written out; the panic's
//                  Location a global (q6 a)
//
// Each function is lowered twice: the first time finds the locals that are
// moved (they get a live flag), the second writes it.

use crate::tree::{fit_name, leaf, node, Node};
use crate::types::{int_word, lit_u, path_args_str, path_str, show, EnumRepr, Res, Types};
use rustc_abi::{FieldIdx, VariantIdx};
use rustc_ast::LitKind;
use rustc_hir::def::DefKind;
use rustc_hir::def_id::DefId;
use rustc_middle::middle::codegen_fn_attrs::CodegenFnAttrFlags;
use rustc_middle::mir::BinOp;
use rustc_middle::thir::visit::{walk_expr, Visitor};
use rustc_middle::thir::*;
use rustc_middle::ty::adjustment::PointerCoercion;
use rustc_middle::ty::{self, EarlyBinder, Instance, InstanceKind, Ty, TyCtxt};
use rustc_span::{RemapPathScopeComponents, Span};
use std::collections::{HashMap, HashSet, VecDeque};

pub fn program(tcx: TyCtxt<'_>, shared: Option<&str>, include: Option<&str>) -> Result<Vec<u8>, String> {
    let mut reserved: HashSet<String> = HashSet::new();
    if let Some(f) = shared {
        let text = std::fs::read_to_string(f).map_err(|e| format!("cannot read {}: {}", f, e))?;
        // its definitions down to the instructions (depth 3): not their
        // encodings' fields
        // a register's definition names it and its other names (x10 a0:)
        let mut regs: Option<usize> = None;
        for l in text.lines() {
            let t = l.trim_start();
            let depth = (l.len() - t.len()) / 2;
            if regs.is_some_and(|d| depth <= d) {
                regs = None;
            }
            if t == "registers:" {
                regs = Some(depth);
            }
            if let Some(n) = t.strip_suffix(':') {
                if regs.is_some_and(|d| depth == d + 1) {
                    for w in n.split(' ') {
                        reserved.insert(w.to_string());
                    }
                }
                if depth <= 3 {
                    reserved.insert(n.to_string());
                }
            }
        }
    }
    for w in [
        "if", "else", "while", "for", "switch", "case", "default", "goto", "return", "break", "continue", "comment",
        "syscall", "array", "vector", "struct", "enum", "function", "sizeof", "alignof", "union", "license", "frame",
        "program", "origin", "elf_header", "ascii", "align", "reserve", "bss", "bits", "rel", "with", "packed",
        "cleanup", "alloca", "avx", "avx512", "header", "va_start", "va_arg", "va_end", "va_copy", "asm", "emit",
        "fail", "number", "target", "line", "cast", "weak", "alias", "ifunc", "constructor", "destructor", "and", "or",
        "not", "char", "short", "int", "long", "float", "double", "void", "va_list", "u8", "u16", "u32", "u64",
        "i8", "i16", "i32", "i64", "u128", "i128", "include", "pc",
    ] {
        reserved.insert(w.to_string());
    }
    let mut p = Prog::new(tcx, reserved);
    // the names of the crate's foreign functions (glibc's): no local takes one
    for def in tcx.hir_crate_items(()).definitions() {
        let d = def.to_def_id();
        if tcx.is_foreign_item(d) {
            p.ty.reserved.insert(p.link_name(d));
        }
    }
    // the roots: #[no_mangle] functions and the entry
    for def in tcx.hir_crate_items(()).definitions() {
        let d = def.to_def_id();
        if !matches!(tcx.def_kind(d), DefKind::Fn | DefKind::AssocFn) || tcx.is_foreign_item(d) {
            continue;
        }
        if tcx.generics_of(d).requires_monomorphization(tcx) {
            continue;
        }
        let attrs = tcx.codegen_fn_attrs(d);
        let entry = tcx.entry_fn(()).map(|(e, _)| e == d).unwrap_or(false);
        if attrs.flags.contains(CodegenFnAttrFlags::NO_MANGLE) || attrs.symbol_name.is_some() || entry {
            let i = Instance::mono(tcx, d);
            p.want(i)?;
        }
    }
    while let Some(i) = p.queue.pop_front() {
        let f = p.function(i)?;
        p.funcs.push(f);
    }
    p.check_with_collector();
    let crate_name = tcx.crate_name(rustc_span::def_id::LOCAL_CRATE).to_string();
    let mut top = vec![node(
        "license",
        vec![leaf("GPL-3.0-or-later"), leaf(format!("ffrx's tree of the crate {}", crate_name))],
    )];
    if let Some(inc) = include {
        top.push(node("include", vec![leaf(inc)]));
    }
    top.extend(std::mem::take(&mut p.ty.defs));
    top.extend(std::mem::take(&mut p.globals));
    top.extend(std::mem::take(&mut p.ty.fns));
    top.extend(std::mem::take(&mut p.funcs));
    let mut out = Vec::new();
    crate::tree::write_txt(&top, &mut out);
    Ok(out)
}

// the Location a span stands for: the file, line and column a panic prints
pub fn span_loc(tcx: TyCtxt<'_>, span: Span) -> (String, u32, u32) {
    let topmost = span.ctxt().outer_expn().expansion_cause().unwrap_or(span);
    let c = tcx.sess.source_map().lookup_char_pos(topmost.lo());
    let file = c.file.name.display(RemapPathScopeComponents::MACRO).to_string_lossy().to_string();
    (file, c.line as u32, c.col_display as u32 + 1)
}

pub struct Prog<'tcx> {
    pub tcx: TyCtxt<'tcx>,
    pub ty: Types<'tcx>,
    queue: VecDeque<Instance<'tcx>>,
    wanted: HashSet<Instance<'tcx>>,
    funcs: Vec<Node>,
    globals: Vec<Node>,
    glue: HashMap<Ty<'tcx>, String>,
    vtables: HashMap<(Ty<'tcx>, Ty<'tcx>), String>,
    vtstructs: HashSet<String>,
    locs: HashMap<(String, u32, u32), String>,
    loc_n: HashMap<String, usize>,
    cur_locs: Option<std::rc::Rc<Vec<crate::store::Loc>>>, // the stored body's Locations
}

impl<'tcx> Prog<'tcx> {
    fn new(tcx: TyCtxt<'tcx>, reserved: HashSet<String>) -> Self {
        Prog {
            tcx,
            ty: Types::new(tcx, reserved),
            queue: VecDeque::new(),
            wanted: HashSet::new(),
            funcs: Vec::new(),
            globals: Vec::new(),
            glue: HashMap::new(),
            vtables: HashMap::new(),
            vtstructs: HashSet::new(),
            locs: HashMap::new(),
            loc_n: HashMap::new(),
            cur_locs: None,
        }
    }

    fn link_name(&self, d: DefId) -> String {
        let a = self.tcx.codegen_fn_attrs(d);
        if let Some(s) = a.symbol_name {
            return s.to_string();
        }
        self.tcx.item_name(d).to_string()
    }

    // the name of an instance's function in the tree
    pub fn inst_name(&mut self, i: Instance<'tcx>) -> Res<String> {
        let tcx = self.tcx;
        let d = i.def_id();
        if let InstanceKind::Shim(ty::ShimKind::DropGlue(_, Some(t))) = i.def {
            return self.glue(t);
        }
        if tcx.is_foreign_item(d) {
            return Ok(self.link_name(d));
        }
        let attrs = tcx.codegen_fn_attrs(d);
        if attrs.flags.contains(CodegenFnAttrFlags::NO_MANGLE) || attrs.symbol_name.is_some() {
            return Ok(self.link_name(d));
        }
        if tcx.is_closure_like(d) {
            let ct = Ty::new_closure(tcx, d, i.args);
            let n = self.ty.aggregate(ct)?;
            return Ok(fit_name(&format!("{} body", n)));
        }
        Ok(fit_name(&path_args_str(tcx, d, i.args)))
    }

    // an instance that the program calls or takes the address of
    pub fn want(&mut self, i: Instance<'tcx>) -> Res<String> {
        let n = self.inst_name(i)?;
        let d = i.def_id();
        if matches!(i.def, InstanceKind::Item(_)) && !self.tcx.is_foreign_item(d) && self.wanted.insert(i) {
            self.queue.push_back(i);
        }
        Ok(n)
    }

    // rustc's collector, the check: an instance of the crate that rustc
    // codegens and ffrx did not reach is printed (FFRX_MONO=1)
    fn check_with_collector(&self) {
        if std::env::var("FFRX_MONO").is_err() {
            return;
        }
        let parts = self.tcx.collect_and_partition_mono_items(());
        for cgu in parts.codegen_units {
            for (item, _) in cgu.items() {
                if let rustc_middle::mono::MonoItem::Fn(i) = item {
                    let have = self.wanted.contains(i);
                    eprintln!("MONO {} {}", if have { "ffrx" } else { "rustc-only" }, show(i));
                }
            }
        }
    }

    // drop_in_place::<T>: Drop::drop of T, then its fields' glue
    pub fn glue(&mut self, t: Ty<'tcx>) -> Res<String> {
        if let Some(n) = self.glue.get(&t) {
            return Ok(n.clone());
        }
        let tcx = self.tcx;
        // named as core's drop_in_place::<T>, beside the drop_glue lang item
        let dg = tcx.lang_items().drop_glue_fn().ok_or("no drop_glue lang item")?;
        let m = path_str(tcx, tcx.parent(dg));
        let name = fit_name(&format!("{}::drop_in_place::<{}>", m, show(t)));
        self.glue.insert(t, name.clone());
        let mut body = vec![leaf("void")];
        let mut pr = self.ty.run(t)?;
        pr.push(leaf("* pointer"));
        body.push(node("p:", pr));
        if let ty::Adt(adt, _) = t.kind() {
            if adt.has_dtor(tcx) {
                let drop_trait = tcx.lang_items().drop_trait().ok_or("no drop lang item")?;
                let m = tcx.associated_item_def_ids(drop_trait)[0];
                let args = tcx.mk_args(&[t.into()]);
                let i = Instance::try_resolve(tcx, self.ty.env, m, args)
                    .map_err(|_| "drop".to_string())?
                    .ok_or_else(|| format!("no Drop::drop of {}", show(t)))?;
                let n = self.want(i)?;
                body.push(node(n, vec![leaf("p")]));
            }
        }
        match t.kind() {
            ty::Adt(adt, _) if adt.is_enum() => {
                let repr = self.ty.enum_repr(t)?;
                let mut cases = Vec::new();
                for (vi, _) in adt.variants().iter_enumerated() {
                    let fl = self.ty.fields(t, vi.as_usize())?;
                    let mut st = Vec::new();
                    for f in fl.iter() {
                        let Some(ft) = f.ty else { continue };
                        if f.idx.is_none() || !self.ty.needs_drop(ft) {
                            continue;
                        }
                        let g = self.glue(ft)?;
                        let mut path = vec![];
                        if let Some(EnumRepr::Union { variants, .. }) = &repr {
                            path.push(leaf(variants[vi.as_usize()].clone()));
                        }
                        path.push(leaf(f.name.clone()));
                        st.push(node(g, vec![node("p", path), leaf("& address")]));
                    }
                    if !st.is_empty() {
                        let mut c = vec![leaf(vi.as_usize().to_string())];
                        c.extend(st);
                        c.push(leaf("break"));
                        cases.push(node("case", c));
                    }
                }
                if !cases.is_empty() {
                    let vf = match &repr {
                        Some(EnumRepr::Union { variant_fn, .. }) | Some(EnumRepr::NullPtr { variant_fn, .. }) => variant_fn.clone(),
                        None => return Err(format!("not yet: the drop of {}", show(t))),
                    };
                    let mut sw = vec![node(vf, vec![leaf("p")])];
                    sw.extend(cases);
                    body.push(node("switch", sw));
                }
            }
            ty::Adt(..) | ty::Tuple(..) | ty::Closure(..) => {
                let fl = self.ty.fields(t, 0)?;
                for f in fl.iter() {
                    let Some(ft) = f.ty else { continue };
                    if f.idx.is_none() || !self.ty.needs_drop(ft) {
                        continue;
                    }
                    let g = self.glue(ft)?;
                    body.push(node(g, vec![node("p", vec![leaf(f.name.clone())]), leaf("& address")]));
                }
            }
            ty::Array(e, _) if self.ty.needs_drop(*e) => {
                let n = self.ty.layout(t)?.fields.count();
                let g = self.glue(*e)?;
                body.push(node("i:", vec![leaf(int_word(self.ty.word * 8, false)), leaf("0")]));
                body.push(node(
                    "while",
                    vec![
                        leaf("i"),
                        leaf("<"),
                        leaf(n.to_string()),
                        node(g, vec![node("p", vec![leaf("* pointer"), leaf("i")]), leaf("& address")]),
                        leaf("i"),
                        leaf("++"),
                    ],
                ));
            }
            _ => {}
        }
        self.funcs.push(node(format!("{}:", name), body));
        Ok(name)
    }

    // a Location global for a span (q6 a)
    fn location(&mut self, owner: &str, span: Span) -> Res<String> {
        let tcx = self.tcx;
        // a stored body's span is its Location's number (store.rs)
        let key = match &self.cur_locs {
            None => span_loc(tcx, span),
            Some(l) => {
                let k = span.lo().0 as usize;
                if span.is_dummy() || k == 0 || k > l.len() { ("<unknown>".to_string(), 0, 0) } else { l[k - 1].clone() }
            }
        };
        let (file, line, col) = key.clone();
        if let Some(n) = self.locs.get(&key) {
            return Ok(n.clone());
        }
        let lt = tcx.caller_location_ty();
        let ty::Ref(_, lty, _) = lt.kind() else { return Err("Location".into()) };
        let tname = self.ty.run(*lty)?;
        let fl = self.ty.fields(*lty, 0)?;
        let mut items = tname;
        let ty::Adt(ladt, _) = lty.kind() else { return Err("Location".into()) };
        for f in fl.iter() {
            let ft = f.ty.ok_or("a Location with padding")?;
            let rname = ladt.non_enum_variant().fields[FieldIdx::from_usize(f.idx.ok_or("Location")?)].name.to_string();
            items.push(match rname.as_str() {
                "line" => leaf(line.to_string()),
                "col" => leaf(col.to_string()),
                _ => self.text_item(ft, &file)?,
            });
        }
        // numbered in each function, in the order of its code
        let k = self.loc_n.entry(owner.to_string()).or_insert(0);
        *k += 1;
        let n = fit_name(&format!("{} loc {}", owner, k));
        self.locs.insert(key, n.clone());
        self.globals.push(node(format!("{}:", n), items));
        Ok(n)
    }

    // a global's item for a &str (or a struct around one: core's
    // NonNull<str>): the text, with its NUL after it, and its length
    fn text_item(&mut self, t: Ty<'tcx>, text: &str) -> Res<Node> {
        if self.ty.is_fat_ptr(t) {
            return Ok(node(
                ":",
                vec![node("cast", vec![leaf("u8"), leaf("* pointer")]), leaf(text.to_string()), leaf(text.len().to_string())],
            ));
        }
        let fl = self.ty.fields(t, 0)?;
        match fl.as_slice() {
            [f] if f.ty.is_some() => Ok(node(":", vec![self.text_item(f.ty.unwrap(), text)?])),
            _ => Err(format!("not yet: a text as {}", show(t))),
        }
    }

    // the vtable struct of a trait object type, and the global of one type's
    fn vtable(&mut self, concrete: Ty<'tcx>, dyn_ty: Ty<'tcx>) -> Res<String> {
        if let Some(n) = self.vtables.get(&(concrete, dyn_ty)) {
            return Ok(n.clone());
        }
        let tcx = self.tcx;
        let ty::Dynamic(preds, _) = dyn_ty.kind() else { return Err("vtable".into()) };
        let princ = preds.principal().ok_or("not yet: a dyn without a trait")?;
        let tr = tcx.instantiate_bound_regions_with_erased(princ).with_self_ty(tcx, concrete);
        let entries = tcx.vtable_entries(tr);
        let sname = self.ty.vtable_struct_name(dyn_ty);
        let w = int_word(self.ty.word * 8, false);
        let mut fields = vec![leaf("struct")];
        let mut items = vec![leaf(sname.clone())];
        let mut nvac = 0;
        for e in entries.iter() {
            match e {
                ty::VtblEntry::MetadataDropInPlace => {
                    fields.push(node("drop:", vec![leaf("void"), leaf("* pointer")]));
                    if self.ty.needs_drop(concrete) {
                        let g = self.glue(concrete)?;
                        items.push(node(":", vec![leaf(g), leaf("& address")]));
                    } else {
                        items.push(leaf("0"));
                    }
                }
                ty::VtblEntry::MetadataSize => {
                    fields.push(node("size:", vec![leaf(w)]));
                    items.push(leaf(self.ty.size_align(concrete)?.0.to_string()));
                }
                ty::VtblEntry::MetadataAlign => {
                    fields.push(node("align':", vec![leaf(w)]));
                    items.push(leaf(self.ty.size_align(concrete)?.1.to_string()));
                }
                ty::VtblEntry::Vacant => {
                    fields.push(node(format!("vacant {}:", nvac), vec![leaf("void"), leaf("* pointer")]));
                    nvac += 1;
                    items.push(leaf("0"));
                }
                ty::VtblEntry::Method(i) => {
                    let mname = self.ty.safe(&tcx.item_name(i.def_id()).to_string());
                    let ft = self.method_fn_type(dyn_ty, *i)?;
                    fields.push(node(format!("{}:", mname), vec![leaf(ft), leaf("* pointer")]));
                    let n = self.want(*i)?;
                    items.push(node(":", vec![leaf(n), leaf("& address")]));
                }
                ty::VtblEntry::TraitVPtr(_) => return Err("not yet: a vtable of supertraits".into()),
            }
        }
        if self.vtstructs.insert(sname.clone()) {
            self.ty.defs.push(node(format!("{}:", sname), fields));
        }
        let gname = fit_name(&format!("<{} as {}> vtable", show(concrete), show(dyn_ty).trim_start_matches("dyn ")));
        self.globals.push(node(format!("{}:", gname), items));
        self.vtables.insert((concrete, dyn_ty), gname.clone());
        Ok(gname)
    }

    // <Trait>::method fn: / function / result / self: void * pointer / the rest
    fn method_fn_type(&mut self, dyn_ty: Ty<'tcx>, i: Instance<'tcx>) -> Res<String> {
        let tcx = self.tcx;
        let tn = show(dyn_ty).trim_start_matches("dyn ").to_string();
        let name = fit_name(&format!("<{}>::{} fn", tn, tcx.item_name(i.def_id())));
        if self.vtstructs.contains(&name) {
            return Ok(name);
        }
        let sig = tcx.fn_sig(i.def_id()).instantiate(tcx, i.args).skip_normalization();
        let sig = tcx.normalize_erasing_late_bound_regions(self.ty.env, sig);
        let mut kids = vec![leaf("function")];
        kids.extend(self.ty.ret_run(sig.output())?);
        kids.push(node("self:", vec![leaf("void"), leaf("* pointer")]));
        let mut n = 0;
        for a in sig.inputs().iter().skip(1) {
            if self.ty.is_zst(*a) {
                continue;
            }
            kids.push(node(format!("a{}:", n), self.ty.run(*a)?));
            n += 1;
        }
        if self.ty.needs_track_caller(i) {
            let mut lr = self.ty.run(tcx.caller_location_ty())?;
            lr.truncate(lr.len());
            kids.push(node("caller location:", lr));
        }
        self.vtstructs.insert(name.clone());
        self.ty.defs.push(node(format!("{}:", name), kids));
        Ok(name)
    }

    fn function(&mut self, inst: Instance<'tcx>) -> Res<Node> {
        let tcx = self.tcx;
        let d = inst.def_id();
        let (thir, root) = match d.as_local() {
            Some(local) => {
                self.cur_locs = None;
                crate::thir_of(tcx, local).ok_or_else(|| format!("no THIR of {}", show(inst)))?
            }
            None => {
                let (t, r, l) = self.ty.store.body(d).map_err(|e| format!("{}: {}", show(inst), e))?;
                self.cur_locs = Some(l);
                (t, r)
            }
        };
        let name = self.inst_name(inst)?;
        let mut moved = HashSet::new();
        let mut cx = FnCx::new(self, &thir, inst, name.clone(), HashSet::new());
        cx.body(root).map_err(|e| format!("{}: {}", name, e))?;
        moved.extend(cx.moved.drain());
        let mut cx = FnCx::new(self, &thir, inst, name.clone(), moved);
        let kids = cx.body(root).map_err(|e| format!("{}: {}", name, e))?;
        Ok(node(format!("{}:", name), kids))
    }
}

impl<'tcx> Types<'tcx> {
    pub fn needs_track_caller(&self, i: Instance<'tcx>) -> bool {
        i.def.requires_caller_location(self.tcx)
    }
}

// a place: a variable and a path from it (fields, elements, through
// addresses), or what an address holds
#[derive(Clone)]
enum Place {
    Path(String, Vec<Node>),
    Deref(Vec<Node>), // *v, v a value (an address)
}

struct Drop1<'tcx> {
    name: String,
    ty: Ty<'tcx>,
    flag: Option<String>,
    gone: bool, // moved on the way here: nothing to drop
}

struct Scope<'tcx> {
    drops: Vec<Drop1<'tcx>>,
    lp: Option<(rustc_middle::middle::region::Scope, Option<String>)>, // a loop or a labeled block: its label, its value's temp
    is_loop: bool,
    end: Option<String>,  // the label after it, when a break goes there by goto
    next: Option<String>, // a loop's label at its body's end, when a continue goes there by goto
}

struct FnCx<'a, 'p, 'tcx> {
    p: &'p mut Prog<'tcx>,
    thir: &'a Thir<'tcx>,
    inst: Instance<'tcx>,
    name: String,
    stmts: Vec<Vec<Node>>,
    scopes: Vec<Scope<'tcx>>,
    locals: HashMap<LocalVarId, String>,
    flags: HashMap<LocalVarId, String>,
    used: HashSet<String>,
    moved: HashSet<LocalVarId>,
    will_move: HashSet<LocalVarId>,
    depth: usize,                          // how deep in branches and loops the code is
    decl_depth: HashMap<LocalVarId, usize>, // a droppable local's depth at its declaration
    env: Option<String>,        // a closure's self
    caller: Option<String>,     // a #[track_caller] function's location parameter
    loop_label: Option<rustc_middle::middle::region::Scope>,
    rt: Option<Ty<'tcx>>,
}

// a pattern's kind by name: its Debug would show HirIds, and a stored
// body's are not this session's (store.rs)
fn pat_name(k: &PatKind) -> &'static str {
    match k {
        PatKind::Missing => "Missing",
        PatKind::Wild => "Wild",
        PatKind::Binding { .. } => "Binding",
        PatKind::Variant { .. } => "Variant",
        PatKind::Leaf { .. } => "Leaf",
        PatKind::Deref { .. } => "Deref",
        PatKind::DerefPattern { .. } => "DerefPattern",
        PatKind::Constant { .. } => "Constant",
        PatKind::Range(..) => "Range",
        PatKind::Slice { .. } => "Slice",
        PatKind::Array { .. } => "Array",
        PatKind::Or { .. } => "Or",
        PatKind::Guard { .. } => "Guard",
        PatKind::Never => "Never",
        PatKind::Error(..) => "Error",
    }
}

fn wrap(v: Vec<Node>) -> Node {
    if v.len() == 1 { v.into_iter().next().unwrap() } else { node(":", v) }
}

// a value as one item among others: one node, or a : around several
fn one(v: Vec<Node>) -> Vec<Node> {
    if v.len() == 1 || (v.len() == 2 && (v[1].is("& address") || v[1].is("* pointer"))) {
        v
    } else {
        vec![node(":", v)]
    }
}

struct HasBreak<'a, 'tcx> {
    thir: &'a Thir<'tcx>,
    found: bool,
}

impl<'a, 'tcx> Visitor<'a, 'tcx> for HasBreak<'a, 'tcx> {
    fn thir(&self) -> &'a Thir<'tcx> {
        self.thir
    }
    fn visit_expr(&mut self, e: &'a Expr<'tcx>) {
        match e.kind {
            ExprKind::Break { .. } | ExprKind::Continue { .. } => self.found = true,
            ExprKind::Loop { .. } => return,
            _ => walk_expr(self, e),
        }
    }
}

impl<'a, 'p, 'tcx> FnCx<'a, 'p, 'tcx> {
    fn new(p: &'p mut Prog<'tcx>, thir: &'a Thir<'tcx>, inst: Instance<'tcx>, name: String, will_move: HashSet<LocalVarId>) -> Self {
        let used = HashSet::new();
        FnCx {
            p,
            thir,
            inst,
            name,
            stmts: vec![],
            scopes: vec![],
            locals: HashMap::new(),
            flags: HashMap::new(),
            used,
            moved: HashSet::new(),
            will_move,
            depth: 0,
            decl_depth: HashMap::new(),
            env: None,
            caller: None,
            loop_label: None,
            rt: None,
        }
    }

    fn tcx(&self) -> TyCtxt<'tcx> {
        self.p.tcx
    }

    fn mono(&self, t: Ty<'tcx>) -> Ty<'tcx> {
        crate::types::unpat(self.inst.instantiate_mir_and_normalize_erasing_regions(self.p.tcx, self.p.ty.env, EarlyBinder::bind(self.p.tcx, t)))
    }

    fn ety(&self, e: ExprId) -> Ty<'tcx> {
        self.mono(self.thir[e].ty)
    }

    fn fresh(&mut self, base: &str) -> String {
        let b = self.p.ty.safe(base);
        if !self.used.contains(&b) && !b.chars().all(|c| c.is_ascii_digit()) {
            self.used.insert(b.clone());
            return b;
        }
        let mut i = 2;
        loop {
            let n = format!("{} {}", b, i);
            if !self.used.contains(&n) && !self.p.ty.reserved.contains(&n) {
                self.used.insert(n.clone());
                return n;
            }
            i += 1;
        }
    }

    fn temp(&mut self) -> String {
        let mut i = 1;
        loop {
            let n = format!("t {}", i);
            if !self.used.contains(&n) {
                self.used.insert(n.clone());
                return n;
            }
            i += 1;
        }
    }

    fn emit(&mut self, n: Node) {
        self.stmts.last_mut().unwrap().push(n);
    }

    fn emit_all(&mut self, v: Vec<Node>) {
        self.stmts.last_mut().unwrap().extend(v);
    }

    // the zero item of a declaration of type t
    fn zero(&mut self, t: Ty<'tcx>) -> Node {
        // an enum that is a thin pointer (Option<&T>): the pointer's 0
        if matches!(self.p.ty.enum_repr(t), Ok(Some(EnumRepr::NullPtr { .. }))) {
            return leaf("0");
        }
        match t.kind() {
            ty::Adt(..) | ty::Tuple(..) | ty::Closure(..) | ty::Array(..) => node(":", vec![]),
            _ if self.p.ty.is_fat_ptr(t) => node(":", vec![]),
            _ => leaf("0"),
        }
    }

    // declares a temporary of type t holding v (or zero)
    fn decl_temp(&mut self, t: Ty<'tcx>, v: Option<Vec<Node>>) -> Res<String> {
        let n = self.temp();
        let mut k = self.p.ty.run(t)?;
        match v {
            Some(v) => k.extend(v),
            None => k.push(self.zero(t)),
        }
        self.emit(node(format!("{}:", n), k));
        Ok(n)
    }

    fn body(&mut self, root: ExprId) -> Res<Vec<Node>> {
        let tcx = self.tcx();
        let mut kids = Vec::new();
        let rt = self.ety(root);
        self.rt = Some(rt);
        kids.extend(self.p.ty.ret_run(rt)?);
        self.stmts.push(vec![]);
        self.scopes.push(Scope { drops: vec![], lp: None, is_loop: false, end: None, next: None });
        let is_closure = tcx.is_closure_like(self.inst.def_id());
        // a rust-call function's last parameter, a tuple, comes as its
        // fields (as every call passes them): the tuple made of them
        let untuple = !is_closure
            && matches!(tcx.def_kind(self.inst.def_id()), DefKind::Fn | DefKind::AssocFn)
            && tcx.fn_sig(self.inst.def_id()).skip_binder().abi() == rustc_abi::ExternAbi::RustCall;
        let nparams = self.thir.params.len();
        let mut binds = Vec::new();
        let mut tuples = Vec::new();
        for (i, prm) in self.thir.params.iter().enumerate() {
            let t = self.mono(prm.ty);
            if untuple && i == nparams - 1 && !self.p.ty.is_zst(t) {
                let ty::Tuple(ts) = t.kind() else { return Err("a rust-call function without a tuple last".into()) };
                let base = match prm.pat.as_deref().map(|p| &p.kind) {
                    Some(PatKind::Binding { name, .. }) => name.to_string(),
                    _ => format!("arg {}", i),
                };
                let mut items = Vec::new();
                for (j, ft) in ts.iter().enumerate() {
                    if self.p.ty.is_zst(ft) {
                        continue;
                    }
                    let n = self.fresh(&format!("{} {}", base, j));
                    kids.push(node(format!("{}:", n), self.p.ty.run(ft)?));
                    items.push(leaf(n));
                }
                tuples.push((prm.pat.as_deref().ok_or("a rust-call tuple without a pattern")?, t, items));
                continue;
            }
            if is_closure && i == 0 && self.p.ty.is_zst(t) {
                // a closure of no captures taken by value: no self
                continue;
            }
            if is_closure && i == 0 {
                // the closure's self: its captures (by address, or by value)
                let n = self.fresh("self");
                let mut r = self.p.ty.run(t)?;
                if matches!(t.kind(), ty::Closure(..)) {
                    r = self.p.ty.run(t)?;
                }
                kids.push(node(format!("{}:", n), r));
                self.env = Some(n);
                continue;
            }
            if self.p.ty.is_zst(t) {
                continue;
            }
            match prm.pat.as_deref().map(|p| &p.kind) {
                Some(PatKind::Binding { name, mode, var, subpattern: None, .. }) if mode.0 == rustc_ast::ByRef::No => {
                    let n = self.fresh(&name.to_string());
                    kids.push(node(format!("{}:", n), self.p.ty.run(t)?));
                    self.locals.insert(*var, n.clone());
                    self.own(*var, n, t);
                }
                Some(_) => {
                    let n = self.fresh(&format!("arg {}", i));
                    kids.push(node(format!("{}:", n), self.p.ty.run(t)?));
                    binds.push((prm.pat.as_deref().unwrap(), n));
                }
                None => {
                    let n = self.fresh(&format!("arg {}", i));
                    kids.push(node(format!("{}:", n), self.p.ty.run(t)?));
                }
            }
        }
        if self.p.ty.needs_track_caller(self.inst) {
            let n = self.fresh("caller location");
            kids.push(node(format!("{}:", n), self.p.ty.run(tcx.caller_location_ty())?));
            self.caller = Some(n);
        }
        for (pat, t, items) in tuples {
            let n = self.decl_temp(t, Some(items))?;
            self.bind(pat, Place::Path(n, vec![]))?;
        }
        for (pat, n) in binds {
            self.bind(pat, Place::Path(n, vec![]))?;
        }
        let v = self.value(root)?;
        let diverges = rt.is_never();
        if !diverges {
            self.ret(v)?;
        } else if let Some(v) = v {
            self.emit_all(v);
        }
        self.scopes.pop();
        kids.extend(self.stmts.pop().unwrap());
        Ok(kids)
    }

    // a local that holds a value needing a drop: dropped at its scope's end
    fn own(&mut self, var: LocalVarId, name: String, t: Ty<'tcx>) {
        if !self.p.ty.needs_drop(t) {
            return;
        }
        let flag = if self.will_move.contains(&var) {
            let f = self.fresh(&format!("{} live", name));
            self.emit(node(format!("{}:", f), vec![leaf("u8"), leaf("1")]));
            self.flags.insert(var, f.clone());
            Some(f)
        } else {
            None
        };
        self.decl_depth.insert(var, self.depth);
        self.scopes.last_mut().unwrap().drops.push(Drop1 { name, ty: t, flag, gone: false });
    }

    fn drop_entry(&mut self, name: &str) -> Option<&mut Drop1<'tcx>> {
        self.scopes.iter_mut().rev().flat_map(|s| s.drops.iter_mut()).find(|d| d.name == name)
    }

    fn drop_stmts(&mut self, d: &[Drop1<'tcx>]) -> Res<Vec<Node>> {
        let mut out = Vec::new();
        for x in d.iter().rev() {
            if x.gone {
                continue;
            }
            let g = self.p.glue(x.ty)?;
            let call = node(g, vec![leaf(x.name.clone()), leaf("& address")]);
            match &x.flag {
                Some(f) => out.push(node("if", vec![leaf(f.clone()), call])),
                None => out.push(call),
            }
        }
        Ok(out)
    }

    // return v: v first into returned, then the drops of every scope
    fn ret(&mut self, v: Option<Vec<Node>>) -> Res<()> {
        let all: Vec<Drop1<'tcx>> = self
            .scopes
            .iter()
            .flat_map(|s| s.drops.iter().map(|d| Drop1 { name: d.name.clone(), ty: d.ty, flag: d.flag.clone(), gone: d.gone }))
            .collect();
        let drops = self.drop_stmts(&all)?;
        match v {
            Some(v) if !drops.is_empty() => {
                let rt = self.rt.ok_or("a return outside a body")?;
                let mut k = self.p.ty.run(rt)?;
                k.extend(v);
                let n = self.fresh("returned");
                self.emit(node(format!("{}:", n), k));
                self.emit_all(drops);
                self.emit(node("return", vec![leaf(n)]));
            }
            Some(v) => self.emit(node("return", v)),
            None => {
                self.emit_all(drops);
                self.emit(leaf("return"));
            }
        }
        Ok(())
    }

    // an expression as a statement: its value goes
    fn stmt_expr(&mut self, e: ExprId) -> Res<()> {
        if let Some(v) = self.value(e)? {
            // a lone name or number does nothing
            if v.len() == 1 && v[0].kids.is_empty() && !self.is_call_leaf(&v[0]) {
                return Ok(());
            }
            self.emit_all(v);
        }
        Ok(())
    }

    fn is_call_leaf(&self, _n: &Node) -> bool {
        false
    }

    // statements lowered into their own list (a branch, a loop's body)
    fn nested<F: FnOnce(&mut Self) -> Res<()>>(&mut self, f: F) -> Res<Vec<Node>> {
        self.stmts.push(vec![]);
        self.depth += 1;
        let r = f(self);
        self.depth -= 1;
        let v = self.stmts.pop().unwrap();
        r.map(|_| v)
    }

    fn block(&mut self, b: BlockId, dest: Option<&str>) -> Res<Option<Vec<Node>>> {
        let blk = &self.thir[b];
        self.scopes.push(Scope { drops: vec![], lp: None, is_loop: false, end: None, next: None });
        for s in blk.stmts.iter() {
            self.stmt(*s)?;
        }
        let mut v = None;
        if let Some(e) = blk.expr {
            v = self.value(e)?;
            let t = self.ety(e);
            let sc = self.scopes.last().unwrap();
            if !sc.drops.is_empty() && v.is_some() && !t.is_never() {
                // the value before the block's drops
                let n = self.decl_temp(t, v.take())?;
                v = Some(vec![leaf(n)]);
            }
        }
        if let Some(d) = dest {
            if let Some(val) = v.take() {
                self.emit_all(vec![leaf(d), leaf("=")]);
                self.emit_all(one(val));
            }
        }
        let sc = self.scopes.pop().unwrap();
        let ds = self.drop_stmts(&sc.drops)?;
        self.emit_all(ds);
        Ok(v)
    }

    fn stmt(&mut self, s: StmtId) -> Res<()> {
        match &self.thir[s].kind {
            StmtKind::Expr { expr, .. } => self.stmt_expr(*expr),
            StmtKind::Let { pattern, initializer, else_block, .. } => {
                let pattern: &Pat<'tcx> = pattern;
                if let Some(eb) = else_block {
                    // let PAT = v else { ... }: if the test fails, the else
                    // block (it diverges); then the bindings as a match arm's
                    let i = initializer.ok_or("let else without a value")?;
                    let pl = self.place(i)?;
                    let c = self.test(pattern, pl.clone())?;
                    let eb = *eb;
                    let stm = self.nested(|s| s.block(eb, None).map(|_| ()))?;
                    match c {
                        Some(c) => {
                            let mut k = vec![leaf("!"), wrap(c)];
                            k.extend(stm);
                            self.emit(node("if", k));
                        }
                        None => {}
                    }
                    return self.bind(pattern, pl);
                }
                if let PatKind::Binding { name, mode, var, subpattern: None, ty, .. } = &pattern.kind {
                    let t = self.mono(*ty);
                    if self.p.ty.is_zst(t) {
                        if let Some(i) = initializer {
                            self.stmt_expr(*i)?;
                        }
                        return Ok(());
                    }
                    let item = match initializer {
                        Some(i) if matches!(self.thir[strip_scope(self.thir, *i)].kind, ExprKind::Array { .. } | ExprKind::Repeat { .. }) => {
                            Some(self.array_items(strip_scope(self.thir, *i))?)
                        }
                        Some(i) if mode.0 == rustc_ast::ByRef::No && matches!(t.kind(), ty::Array(..)) => {
                            // a C array copies by memcpy, not by a declaration
                            let pl = self.place(*i)?;
                            let src = self.addr(pl);
                            let n = self.fresh(&name.to_string());
                            let mut k = self.p.ty.run(t)?;
                            k.push(node(":", vec![]));
                            self.emit(node(format!("{}:", n), k));
                            let size = self.p.ty.size_align(t)?.0;
                            self.emit(node("memcpy", vec![node(":", vec![leaf(n.clone()), leaf("& address")]), wrap(src), leaf(size.to_string())]));
                            self.locals.insert(*var, n.clone());
                            self.own(*var, n, t);
                            return Ok(());
                        }
                        Some(i) if mode.0 == rustc_ast::ByRef::No && matches!(self.thir[strip_scope(self.thir, *i)].kind, ExprKind::Adt(..) | ExprKind::Tuple { .. } | ExprKind::Closure(..)) => {
                            match self.struct_items(strip_scope(self.thir, *i))? {
                                Some(items) => Some(items),
                                None => self.value(*i)?,
                            }
                        }
                        Some(i) => {
                            if mode.0 != rustc_ast::ByRef::No {
                                let pl = self.place(*i)?;
                                Some(self.addr(pl))
                            } else {
                                self.value(*i)?
                            }
                        }
                        None => None,
                    };
                    let n = self.fresh(&name.to_string());
                    let mut k = self.p.ty.run(t)?;
                    match item {
                        Some(v) => k.extend(v),
                        None => k.push(self.zero(t)),
                    }
                    self.emit(node(format!("{}:", n), k));
                    self.locals.insert(*var, n.clone());
                    if initializer.is_some() {
                        self.own(*var, n, t);
                    } else if self.p.ty.needs_drop(t) {
                        return Err("not yet: a later initialized local that needs a drop".into());
                    }
                    return Ok(());
                }
                if matches!(pattern.kind, PatKind::Wild) {
                    if let Some(i) = initializer {
                        self.stmt_expr(*i)?;
                    }
                    return Ok(());
                }
                let i = initializer.ok_or("not yet: a pattern without a value")?;
                let pl = self.place(i)?;
                self.bind(pattern, pl)
            }
        }
    }

    // the bindings of an irrefutable pattern (or a matched one) on a place
    fn bind(&mut self, pat: &Pat<'tcx>, pl: Place) -> Res<()> {
        match &pat.kind {
            PatKind::Wild | PatKind::Constant { .. } | PatKind::Range(_) | PatKind::Missing | PatKind::Never => Ok(()),
            PatKind::Binding { name, mode, var, ty, subpattern, .. } => {
                let t = self.mono(*ty);
                if !self.p.ty.is_zst(t) {
                    let v = if mode.0 != rustc_ast::ByRef::No { self.addr(pl.clone()) } else { self.pval(pl.clone()) };
                    let n = self.fresh(&name.to_string());
                    let mut k = self.p.ty.run(t)?;
                    k.extend(v);
                    self.emit(node(format!("{}:", n), k));
                    self.locals.insert(*var, n.clone());
                    if mode.0 == rustc_ast::ByRef::No && self.p.ty.needs_drop(t) {
                        return Err("not yet: a binding that moves out of a place".into());
                    }
                }
                if let Some(sp) = subpattern {
                    self.bind(sp, pl)?;
                }
                Ok(())
            }
            PatKind::Deref { subpattern, .. } => {
                let v = self.pval(pl);
                self.bind(subpattern, Place::Deref(v))
            }
            PatKind::Variant { adt_def, variant_index, subpatterns, .. } => {
                let t = self.mono(pat.ty);
                let _ = adt_def;
                for fp in subpatterns {
                    let fpl = self.field_place(pl.clone(), t, *variant_index, fp.field)?;
                    if let Some(fpl) = fpl {
                        self.bind(&fp.pattern, fpl)?;
                    }
                }
                Ok(())
            }
            PatKind::Leaf { subpatterns } => {
                let t = self.mono(pat.ty);
                for fp in subpatterns {
                    let fpl = self.field_place(pl.clone(), t, VariantIdx::from_u32(0), fp.field)?;
                    if let Some(fpl) = fpl {
                        self.bind(&fp.pattern, fpl)?;
                    }
                }
                Ok(())
            }
            PatKind::Or { .. } => Ok(()),
            PatKind::Slice { prefix, slice, suffix } | PatKind::Array { prefix, slice, suffix } => {
                if slice.as_deref().is_some_and(|sp| !matches!(sp.kind, PatKind::Wild)) {
                    return Err("not yet: a binding of a slice pattern's rest".into());
                }
                let t = self.mono(pat.ty);
                let (_, pls) = self.slice_elems(pl, t, prefix.len(), suffix.len())?;
                for (p, epl) in prefix.iter().chain(suffix.iter()).zip(pls) {
                    self.bind(p, epl)?;
                }
                Ok(())
            }
            _ => Err(format!("not yet: the pattern {} in a binding", pat_name(&pat.kind))),
        }
    }

    // a pattern's test on a place: None when it always matches
    fn test(&mut self, pat: &Pat<'tcx>, pl: Place) -> Res<Option<Vec<Node>>> {
        let and = |a: Option<Vec<Node>>, b: Option<Vec<Node>>| -> Option<Vec<Node>> {
            match (a, b) {
                (None, x) | (x, None) => x,
                (Some(mut a), Some(b)) => {
                    a.push(leaf("&&"));
                    a.extend(one(b));
                    Some(a)
                }
            }
        };
        Ok(match &pat.kind {
            PatKind::Wild | PatKind::Missing => None,
            PatKind::Binding { subpattern: Some(sp), .. } => self.test(sp, pl)?,
            PatKind::Binding { .. } => None,
            PatKind::Deref { subpattern, .. } => {
                let v = self.pval(pl);
                self.test(subpattern, Place::Deref(v))?
            }
            PatKind::Constant { value } => {
                let t = self.mono(pat.ty);
                let bits = value
                    .try_to_bits(self.tcx(), self.p.ty.env)
                    .ok_or_else(|| format!("not yet: the constant pattern of {}", show(t)))?;
                let mut v = one(self.pval(pl));
                v.push(leaf("=="));
                v.push(leaf(self.int_lit(bits, t)));
                Some(v)
            }
            PatKind::Range(r) => {
                let t = self.mono(pat.ty);
                let mut c = None;
                if let Some(lo) = r.lo.as_finite() {
                    let b = lo.to_leaf().to_bits_unchecked();
                    let mut v = one(self.pval(pl.clone()));
                    v.push(leaf(">="));
                    v.push(leaf(self.int_lit(b, t)));
                    c = Some(v);
                }
                if let Some(hi) = r.hi.as_finite() {
                    let b = hi.to_leaf().to_bits_unchecked();
                    let mut v = one(self.pval(pl));
                    v.push(leaf(if r.end == rustc_hir::RangeEnd::Included { "<=" } else { "<" }));
                    v.push(leaf(self.int_lit(b, t)));
                    c = and(c, Some(v));
                }
                c
            }
            PatKind::Variant { variant_index, subpatterns, .. } => {
                let t = self.mono(pat.ty);
                let mut c = match self.p.ty.enum_repr(t)? {
                    Some(EnumRepr::Union { variant_fn, .. }) | Some(EnumRepr::NullPtr { variant_fn, .. }) => {
                        let a = self.addr(pl.clone());
                        Some(vec![node(variant_fn, a), leaf("=="), leaf(variant_index.as_usize().to_string())])
                    }
                    None => None,
                };
                for fp in subpatterns {
                    if let Some(fpl) = self.field_place(pl.clone(), t, *variant_index, fp.field)? {
                        let x = self.test(&fp.pattern, fpl)?;
                        c = and(c, x);
                    }
                }
                c
            }
            PatKind::Leaf { subpatterns } => {
                let t = self.mono(pat.ty);
                let mut c = None;
                for fp in subpatterns {
                    if let Some(fpl) = self.field_place(pl.clone(), t, VariantIdx::from_u32(0), fp.field)? {
                        let x = self.test(&fp.pattern, fpl)?;
                        c = and(c, x);
                    }
                }
                c
            }
            PatKind::Or { pats } => {
                let mut c: Option<Vec<Node>> = Some(vec![]);
                for p in pats.iter() {
                    match self.test(p, pl.clone())? {
                        None => return Ok(None),
                        Some(x) => {
                            let cv = c.as_mut().unwrap();
                            if !cv.is_empty() {
                                cv.push(leaf("||"));
                            }
                            cv.extend(one(x));
                        }
                    }
                }
                c
            }
            PatKind::Slice { prefix, slice, suffix } | PatKind::Array { prefix, slice, suffix } => {
                let t = self.mono(pat.ty);
                let (len, pls) = self.slice_elems(pl, t, prefix.len(), suffix.len())?;
                let mut c = None;
                if matches!(t.kind(), ty::Slice(_)) {
                    let mut v = len;
                    v.push(leaf(if slice.is_some() { ">=" } else { "==" }));
                    v.push(leaf((prefix.len() + suffix.len()).to_string()));
                    c = Some(v);
                }
                if let Some(sp) = slice.as_deref() && !matches!(sp.kind, PatKind::Wild | PatKind::Binding { subpattern: None, .. }) {
                    return Err("not yet: a test of a slice pattern's rest".into());
                }
                // the element tests after the length's (&& in order): but a
                // suffix's index temp is set before the length is tested,
                // harmless as it is only read after it
                for (p, epl) in prefix.iter().chain(suffix.iter()).zip(pls) {
                    let x = self.test(p, epl)?;
                    c = and(c, x);
                }
                c
            }
            k => return Err(format!("not yet: the pattern {}", pat_name(k))),
        })
    }

    fn const_value(&mut self, v: rustc_middle::mir::ConstValue, t: Ty<'tcx>) -> Res<Option<Vec<Node>>> {
        use rustc_middle::mir::interpret::Scalar;
        use rustc_middle::mir::ConstValue;
        if self.p.ty.is_zst(t) {
            return Ok(None);
        }
        match v {
            ConstValue::ZeroSized => Ok(None),
            ConstValue::Scalar(Scalar::Int(i)) => Ok(Some(vec![leaf(self.int_lit(i.to_bits_unchecked(), t))])),
            ConstValue::Slice { alloc_id, meta } if matches!(t.kind(), ty::Ref(_, s, _) if s.is_str()) => {
                let a = self.tcx().global_alloc(alloc_id).unwrap_memory();
                let a = a.inner();
                let bytes = a.inspect_with_uninit_and_ptr_outside_interpreter(0..meta as usize);
                let s = std::str::from_utf8(bytes).map_err(|_| "a const text not UTF-8".to_string())?.to_string();
                if s.len() > 255 {
                    return Err("not yet: a const text past 255 bytes".into());
                }
                let n = self.temp();
                let mut k = self.p.ty.run(t)?;
                k.push(node(":", vec![node("cast", vec![leaf("u8"), leaf("* pointer")]), leaf(s.clone())]));
                k.push(leaf(s.len().to_string()));
                self.emit(node(format!("{}:", n), k));
                Ok(Some(vec![leaf(n)]))
            }
            _ => Err(format!("not yet: a const {} held in memory", show(t))),
        }
    }

    fn int_lit(&self, bits: u128, t: Ty<'tcx>) -> String {
        let signed = matches!(t.kind(), ty::Int(_));
        if signed {
            let size = self.p.ty.layout(t).map(|l| l.size.bits()).unwrap_or(64);
            let v = if size < 128 { ((bits << (128 - size)) as i128) >> (128 - size) } else { bits as i128 };
            if v < 0 {
                if v >= i32::MIN as i128 { format!("-{}", -v) } else { format!("0x{:x}", bits & ((1u128 << size) - 1)) }
            } else {
                lit_u(v as u128)
            }
        } else {
            lit_u(bits)
        }
    }

    // the place of a field of a value of type t (variant v)
    fn field_place(&mut self, pl: Place, t: Ty<'tcx>, v: VariantIdx, f: FieldIdx) -> Res<Option<Place>> {
        let repr = self.p.ty.enum_repr(t)?;
        if let Some(EnumRepr::NullPtr { data_variant, .. }) = repr {
            if v.as_usize() == data_variant {
                return Ok(Some(pl));
            }
            return Ok(None);
        }
        let Some(fname) = self.p.ty.field_name(t, v.as_usize(), f.as_usize())? else { return Ok(None) };
        let mut path = vec![];
        if let Some(EnumRepr::Union { variants, .. }) = repr {
            path.push(leaf(variants[v.as_usize()].clone()));
        }
        path.push(leaf(fname));
        Ok(Some(self.extend(pl, path)))
    }

    fn extend(&mut self, pl: Place, more: Vec<Node>) -> Place {
        match pl {
            Place::Path(r, mut p) => {
                p.extend(more);
                Place::Path(r, p)
            }
            Place::Deref(v) => {
                // through an address: p x, p's value a name or a path
                if v.len() == 1 && self.is_path(&v[0]) {
                    let n = v.into_iter().next().unwrap();
                    let r = n.content_str();
                    let mut p = n.kids;
                    p.extend(more);
                    Place::Path(r, p)
                } else {
                    // an address that is no path: a : with a . path from it
                    let mut k = one(v);
                    k.push(leaf("."));
                    k.extend(more);
                    Place::Deref(vec![node(":", k), leaf("& address")])
                }
            }
        }
    }

    // an element of a place: a path's step, but an address's element is
    // that of what it holds (: / p / * pointer / . / i), not p's own
    // an array's or a slice's length and the place its elements index from
    fn elems(&mut self, pl: Place, t: Ty<'tcx>) -> Res<(Vec<Node>, Place)> {
        match t.kind() {
            ty::Array(..) => {
                let n = self.p.ty.layout(t)?.fields.count();
                Ok((vec![leaf(n.to_string())], pl))
            }
            ty::Slice(_) => {
                // the place is a fat &[T]'s pointee: its len, its ptr
                let Place::Deref(fv) = pl else { return Err("a slice not behind an address".into()) };
                let fat = match fv.as_slice() {
                    [x] if self.is_path(x) => x.clone(),
                    _ => return Err("a slice not behind a named address".into()),
                };
                let mut l = fat.clone();
                l.kids.push(leaf("len"));
                let mut p = fat;
                p.kids.push(leaf("ptr"));
                Ok((vec![l], Place::Path(p.content_str(), p.kids)))
            }
            _ => Err(format!("not yet: the elements of {}", show(t))),
        }
    }

    // a slice pattern's element places: the prefix's, then the suffix's
    // (counted from the end: a usize temp each, for a slice)
    fn slice_elems(&mut self, pl: Place, t: Ty<'tcx>, np: usize, ns: usize) -> Res<(Vec<Node>, Vec<Place>)> {
        let (len, base) = self.elems(pl, t)?;
        let mut out = Vec::new();
        for k in 0..np {
            out.push(self.extend_index(base.clone(), vec![leaf(k.to_string())]));
        }
        for j in 0..ns {
            let iv = if let [x] = len.as_slice() && x.kids.is_empty() && x.content_str().parse::<usize>().is_ok() {
                let n: usize = x.content_str().parse().unwrap();
                vec![leaf((n - ns + j).to_string())]
            } else {
                let mut e = len.clone();
                e.push(leaf("-"));
                e.push(leaf((ns - j).to_string()));
                vec![leaf(self.decl_temp(self.tcx().types.usize, Some(e))?)]
            };
            out.push(self.extend_index(base.clone(), iv));
        }
        Ok((len, out))
    }

    fn extend_index(&mut self, pl: Place, iv: Vec<Node>) -> Place {
        match pl {
            Place::Path(..) => self.extend(pl, iv),
            Place::Deref(v) => {
                let mut k = one(v);
                if k.len() == 2 && k[1].is("& address") {
                    k.pop();
                } else {
                    k.push(leaf("* pointer"));
                }
                k.push(leaf("."));
                k.extend(iv);
                Place::Deref(vec![node(":", k), leaf("& address")])
            }
        }
    }

    fn is_path(&self, n: &Node) -> bool {
        // a local's name, its path's steps names or numbers
        self.used.contains(&n.text()) && n.kids.iter().all(|k| k.kids.is_empty())
    }

    // a place's value, and its address
    fn pval(&mut self, pl: Place) -> Vec<Node> {
        match pl {
            Place::Path(r, p) => vec![node(r, p)],
            Place::Deref(v) => {
                let mut o = one(v);
                if o.len() == 2 && o[1].is("& address") {
                    return vec![o.remove(0)];
                }
                o.push(leaf("* pointer"));
                o
            }
        }
    }

    fn addr(&mut self, pl: Place) -> Vec<Node> {
        match pl {
            Place::Path(r, p) => vec![node(r, p), leaf("& address")],
            Place::Deref(v) => v,
        }
    }

    // a place expression
    fn place(&mut self, e: ExprId) -> Res<Place> {
        let ex = &self.thir[e];
        match &ex.kind {
            ExprKind::Scope { value, .. } => self.place(*value),
            ExprKind::VarRef { id } => {
                if let Some(n) = self.locals.get(id).cloned() {
                    return Ok(Place::Path(n, vec![]));
                }
                // a ZST is no local of the C layer: its place is a dangling address
                let t = self.ety(e);
                if self.p.ty.is_zst(t) {
                    return Ok(Place::Deref(self.dangling(t)?));
                }
                Err("a local before its declaration".into())
            }
            ExprKind::UpvarRef { var_hir_id, .. } => self.upvar(var_hir_id.0),
            ExprKind::Deref { arg } => {
                let at = self.ety(*arg);
                if !matches!(at.kind(), ty::Ref(..) | ty::RawPtr(..)) {
                    return Err(format!("not yet: a deref of {}", show(at)));
                }
                let v = self.value(*arg)?.ok_or("a deref of nothing")?;
                if self.p.ty.is_fat_ptr(at) {
                    // the pointee is unsized: the place stays the fat value
                    let n = match v.as_slice() {
                        [x] if self.is_path(x) => v,
                        _ => vec![leaf(self.decl_temp(at, Some(v))?)],
                    };
                    return Ok(Place::Deref(n));
                }
                Ok(Place::Deref(v))
            }
            ExprKind::Field { lhs, variant_index, name } => {
                let lt = self.ety(*lhs);
                let pl = self.place(*lhs)?;
                self.field_place(pl, lt, *variant_index, *name)?.ok_or_else(|| "a field without a size".to_string())
            }
            ExprKind::Index { lhs, index } => {
                let lt = self.ety(*lhs);
                let span = ex.span;
                let pl = self.place(*lhs)?;
                let iv = self.value(*index)?.ok_or("an index of nothing")?;
                let iv = match iv.as_slice() {
                    [x] if x.kids.is_empty() => iv,
                    _ => {
                        let it = self.ety(*index);
                        vec![leaf(self.decl_temp(it, Some(iv))?)]
                    }
                };
                let (len, base) = self.elems(pl, lt)?;
                // the bounds check (q6 a)
                let pbc = self.tcx().lang_items().panic_bounds_check_fn().ok_or("no panic_bounds_check lang item")?;
                let i = Instance::mono(self.tcx(), pbc);
                let f = self.p.want(i)?;
                let mut args = iv.clone();
                args.extend(len.clone());
                let loc = self.loc_arg(span)?;
                args.push(loc);
                let mut cond = iv.clone();
                cond.push(leaf(">="));
                cond.extend(len);
                cond.push(node(f, args));
                self.emit(node("if", cond));
                Ok(self.extend_index(base, iv))
            }
            _ => {
                let t = self.ety(e);
                let v = self.value(e)?;
                if self.p.ty.is_zst(t) {
                    return Ok(Place::Path(self.decl_temp(self.tcx().types.u8, None)?, vec![]));
                }
                let v = v.ok_or("a place of nothing")?;
                if let [x] = v.as_slice() {
                    if self.is_path(x) {
                        return Ok(Place::Path(x.content_str(), x.kids.clone()));
                    }
                }
                let n = self.decl_temp(t, Some(v))?;
                Ok(Place::Path(n, vec![]))
            }
        }
    }

    // a closure's captured variable: self's field, through it for one by address
    fn upvar(&mut self, var: rustc_hir::HirId) -> Res<Place> {
        let tcx = self.tcx();
        let caps = self.p.ty.captures(self.inst.def_id())?;
        let i = caps
            .iter()
            .position(|c| c.var == var && c.whole)
            .ok_or("not yet: a capture of a part of a variable")?;
        let ct = Ty::new_closure(tcx, self.inst.def_id(), self.inst.args);
        let Some(fname) = self.p.ty.field_name(ct, 0, i)? else {
            // a capture by value of a ZST (a closure without captures): no field
            if caps[i].by_ref {
                return Err("a capture by address without a size".into());
            }
            let ty::Closure(_, cargs) = ct.kind() else { unreachable!() };
            let ut = cargs.as_closure().upvar_tys()[i];
            let ut = self.mono(ut);
            return Ok(Place::Deref(self.dangling(ut)?));
        };
        let env = self.env.clone().ok_or("an upvar outside a closure")?;
        let pl = Place::Path(env, vec![leaf(fname)]);
        if caps[i].by_ref {
            let v = self.pval(pl);
            return Ok(Place::Deref(v));
        }
        Ok(pl)
    }

    // the Location argument of a #[track_caller] call at a span
    fn loc_arg(&mut self, span: Span) -> Res<Node> {
        if let Some(c) = &self.caller {
            return Ok(leaf(c.clone()));
        }
        let n = self.p.location(&self.name.clone(), span)?;
        Ok(node(":", vec![leaf(n), leaf("& address")]))
    }

    fn value(&mut self, e: ExprId) -> Res<Option<Vec<Node>>> {
        let t = self.ety(e);
        let v = self.value1(e)?;
        if self.p.ty.is_zst(t) {
            if let Some(v) = v {
                if !(v.len() == 1 && v[0].kids.is_empty()) {
                    self.emit_all(v);
                }
            }
            return Ok(None);
        }
        Ok(v)
    }

    // a ZST's address, as Rust's dangling pointer: its alignment
    fn dangling(&mut self, t: Ty<'tcx>) -> Res<Vec<Node>> {
        let a = self.p.ty.layout(t)?.align.abi.bytes();
        Ok(vec![node("cast", vec![leaf("void"), leaf("* pointer")]), leaf(a.to_string())])
    }

    fn value1(&mut self, e: ExprId) -> Res<Option<Vec<Node>>> {
        let tcx = self.tcx();
        let ex = &self.thir[e];
        let t = self.ety(e);
        let span = ex.span;
        // a ZST read from a place is nothing
        if matches!(ex.kind, ExprKind::VarRef { .. } | ExprKind::UpvarRef { .. } | ExprKind::Field { .. }) && self.p.ty.is_zst(t) && !self.p.ty.needs_drop(t) {
            return Ok(None);
        }
        Ok(match &ex.kind {
            ExprKind::Scope { value, region_scope, .. } => {
                if let ExprKind::Loop { body } = self.thir[*value].kind {
                    return self.lp(*region_scope, body, self.ety(*value));
                }
                // a loop that never ends but by a break of an outer one: its
                // never-to-any sits between its scope and it
                if let ExprKind::NeverToAny { source } = self.thir[*value].kind {
                    if let ExprKind::Loop { body } = self.thir[source].kind {
                        self.lp(*region_scope, body, self.ety(source))?;
                        return Ok(None);
                    }
                }
                if let ExprKind::Block { block } = self.thir[*value].kind {
                    if self.thir[block].targeted_by_break {
                        // its breaks name the block's own scope
                        return self.labeled_block(self.thir[block].region_scope, block, self.ety(*value));
                    }
                }
                return self.value(*value);
            }
            ExprKind::Use { source } | ExprKind::PlaceTypeAscription { source, .. } | ExprKind::ValueTypeAscription { source, .. } => {
                return self.value(*source)
            }
            ExprKind::NeverToAny { source } => {
                if let Some(v) = self.value(*source)? {
                    self.emit_all(v);
                }
                return Ok(None);
            }
            ExprKind::Literal { lit, neg } => match lit.node {
                LitKind::Int(v, _) => {
                    let v = v.get();
                    Some(vec![leaf(if *neg { if v <= 1 << 31 { format!("-{}", v) } else { format!("0x{:x}", v.wrapping_neg() & self.mask(t)) } } else { lit_u(v) })])
                }
                LitKind::Bool(b) => Some(vec![leaf(if b { "1" } else { "0" })]),
                LitKind::Char(c) => Some(vec![leaf((c as u32).to_string())]),
                LitKind::Byte(b) => Some(vec![leaf(b.to_string())]),
                LitKind::Str(s, _) => {
                    let s = s.as_str();
                    if s.len() > 255 {
                        return Err("not yet: a text past 255 bytes".into());
                    }
                    let n = self.temp();
                    let fat = self.p.ty.run(t)?;
                    let mut k = fat;
                    // the text in a : of its own: a text such as - is no minus
                    k.push(node(":", vec![node("cast", vec![leaf("u8"), leaf("* pointer")]), leaf(s)]));
                    k.push(leaf(s.len().to_string()));
                    self.emit(node(format!("{}:", n), k));
                    Some(vec![leaf(n)])
                }
                LitKind::ByteStr(ref b, _) if !self.p.ty.is_fat_ptr(t) => {
                    // b"..": the address of its bytes, a text (no NUL in it)
                    let b = b.as_byte_str();
                    let s = std::str::from_utf8(b).map_err(|_| "not yet: a byte text that is not UTF-8".to_string())?;
                    if s.len() > 255 || s.contains('\0') {
                        return Err("not yet: a byte text past 255 bytes or with a NUL".into());
                    }
                    let mut k = vec![node("cast", self.p.ty.run(t)?)];
                    k.push(node(":", vec![node("cast", vec![leaf("u8"), leaf("* pointer")]), leaf(s)]));
                    Some(k)
                }
                ref k => return Err(format!("not yet: the literal {:?}", k)),
            },
            ExprKind::NonHirLiteral { lit, .. } => Some(vec![leaf(self.int_lit(lit.to_bits_unchecked(), t))]),
            ExprKind::NamedConst { def_id, args, .. } => {
                // a const: rustc works it out; a number, nothing, or a text
                let args = self.inst.instantiate_mir_and_normalize_erasing_regions(tcx, self.p.ty.env, EarlyBinder::bind(tcx, *args));
                let uv = rustc_middle::mir::UnevaluatedConst::new(*def_id, args);
                let c = rustc_middle::mir::Const::Unevaluated(uv, t);
                let v = c.eval(tcx, self.p.ty.env, span).map_err(|_| format!("the const {} does not work out", show(t)))?;
                return self.const_value(v, t);
            }
            ExprKind::ZstLiteral { .. } => None,
            ExprKind::VarRef { .. } | ExprKind::UpvarRef { .. } | ExprKind::Field { .. } | ExprKind::Index { .. } | ExprKind::Deref { .. } => {
                // a move of a local that needs a drop clears its live flag
                if let ExprKind::VarRef { id } = &ex.kind {
                    if self.p.ty.needs_drop(t) && !tcx.type_is_copy_modulo_regions(self.p.ty.env, t) {
                        // a move in a branch or a loop deeper than the local's
                        // declaration needs a live flag (q3 a); one on the
                        // straight way leaves nothing to drop after it
                        let straight = self.decl_depth.get(id).map(|d| *d == self.depth).unwrap_or(false);
                        if !straight {
                            self.moved.insert(*id);
                        }
                        if let Some(f) = self.flags.get(id).cloned() {
                            let n = self.locals[id].clone();
                            let tn = self.decl_temp(t, Some(vec![leaf(n)]))?;
                            self.emit_all(vec![leaf(f), leaf("="), leaf("0")]);
                            return Ok(Some(vec![leaf(tn)]));
                        }
                        if straight {
                            let n = self.locals[id].clone();
                            if let Some(d) = self.drop_entry(&n) {
                                d.gone = true;
                            }
                        }
                    }
                }
                let pl = self.place(e)?;
                Some(self.pval(pl))
            }
            ExprKind::Borrow { arg, .. } | ExprKind::RawBorrow { arg, .. } => {
                let pl = self.place(*arg)?;
                Some(self.addr(pl))
            }
            ExprKind::Reborrow { source, .. } => return self.value(*source),
            ExprKind::Block { block } => return self.block(*block, None),
            ExprKind::Binary { op, lhs, rhs } => {
                let lt = self.ety(*lhs);
                let l = self.value(*lhs)?.ok_or("an operand of nothing")?;
                let r = self.value(*rhs)?.ok_or("an operand of nothing")?;
                return Ok(Some(self.binop(*op, l, r, lt, t, span)?));
            }
            ExprKind::LogicalOp { op, lhs, rhs } => {
                let l = self.value(*lhs)?.ok_or("a condition of nothing")?;
                let mut rv = None;
                let rs = self.nested(|s| {
                    rv = s.value(*rhs)?;
                    Ok(())
                })?;
                let r = rv.ok_or("a condition of nothing")?;
                let opn = if matches!(op, LogicalOp::And) { "&&" } else { "||" };
                if rs.is_empty() {
                    let mut v = one(l);
                    v.push(leaf(opn));
                    v.extend(one(r));
                    Some(v)
                } else {
                    let n = self.decl_temp(t, Some(l))?;
                    let mut c = vec![];
                    if matches!(op, LogicalOp::Or) {
                        c.push(leaf("!"));
                    }
                    c.push(leaf(n.clone()));
                    c.extend(rs);
                    c.push(leaf(n.clone()));
                    c.push(leaf("="));
                    c.extend(one(r));
                    self.emit(node("if", c));
                    Some(vec![leaf(n)])
                }
            }
            ExprKind::Unary { op, arg } => {
                let a = self.value(*arg)?.ok_or("an operand of nothing")?;
                let o = match op {
                    rustc_middle::mir::UnOp::Not => if t.is_bool() { "!" } else { "~" },
                    rustc_middle::mir::UnOp::Neg => "-",
                    _ => return Err("not yet: that unary operator".into()),
                };
                let mut v = vec![leaf(o)];
                v.extend(one(a));
                Some(self.narrow(v, t)?)
            }
            ExprKind::Cast { source } => {
                let st = self.ety(*source);
                let v = self.value(*source)?.ok_or("a cast of nothing")?;
                if self.p.ty.is_fat_ptr(st) && !self.p.ty.is_fat_ptr(t) {
                    // the data pointer of a fat one
                    let mut k = vec![node("cast", self.p.ty.run(t)?)];
                    k.extend(self.field_of_value(v, "ptr", st)?);
                    return Ok(Some(k));
                }
                if matches!(st.kind(), ty::Adt(..)) {
                    return Err(format!("not yet: a cast of the enum {}", show(st)));
                }
                let mut k = vec![node("cast", self.p.ty.run(t)?)];
                k.extend(one(v));
                Some(k)
            }
            ExprKind::PointerCoercion { cast, source, .. } => {
                let st = self.ety(*source);
                match cast {
                    PointerCoercion::MutToConstPointer | PointerCoercion::UnsafeFnPointer => return self.value(*source),
                    PointerCoercion::ReifyFnPointer(_) => {
                        let ty::FnDef(d, args) = st.kind() else { return Err("reify".into()) };
                        let i = Instance::resolve_for_fn_ptr(tcx, self.p.ty.env, *d, args.no_bound_vars().ok_or("bound")?).ok_or("reify")?;
                        let n = self.p.want(i)?;
                        Some(vec![leaf(n), leaf("& address")])
                    }
                    PointerCoercion::ArrayToPointer => {
                        let v = self.value(*source)?.ok_or("a pointer of nothing")?;
                        let mut k = vec![node("cast", self.p.ty.run(t)?)];
                        k.extend(one(v));
                        Some(k)
                    }
                    PointerCoercion::Unsize => {
                        let v = self.value(*source)?.ok_or("a pointer of nothing")?;
                        let (ty::Ref(_, sp, _) | ty::RawPtr(sp, _)) = st.kind() else { return Err("not yet: an unsizing of a box".into()) };
                        let (ty::Ref(_, tp, _) | ty::RawPtr(tp, _)) = t.kind() else { return Err("unsize".into()) };
                        let fat = self.p.ty.run(t)?;
                        let n = self.temp();
                        let mut k = fat;
                        match (sp.kind(), tp.kind()) {
                            (ty::Array(e, _), ty::Slice(_)) => {
                                let len = self.p.ty.layout(*sp)?.fields.count();
                                let mut c = vec![node("cast", { let mut r = self.p.ty.run(*e)?; r.push(leaf("* pointer")); r })];
                                c.extend(one(v));
                                k.push(node(":", c));
                                k.push(leaf(len.to_string()));
                            }
                            (_, ty::Dynamic(..)) => {
                                let vt = self.p.vtable(*sp, *tp)?;
                                let mut c = vec![node("cast", vec![leaf("void"), leaf("* pointer")])];
                                c.extend(one(v));
                                k.push(node(":", c));
                                k.push(node(":", vec![leaf(vt), leaf("& address")]));
                            }
                            _ => return Err(format!("not yet: unsizing {} to {}", show(st), show(t))),
                        }
                        self.emit(node(format!("{}:", n), k));
                        Some(vec![leaf(n)])
                    }
                    _ => return Err(format!("not yet: the coercion {:?}", cast)),
                }
            }
            ExprKind::Call { fun, args, fn_span, .. } => return self.call(*fun, args, *fn_span, t),
            ExprKind::Assign { lhs, rhs } => {
                let lt = self.ety(*lhs);
                let r = self.value(*rhs)?;
                let Some(r) = r else { return Ok(None) };
                if self.p.ty.needs_drop(lt) {
                    // the old value goes first: a local's when it is live
                    let id = match self.thir[*lhs].kind {
                        ExprKind::Scope { value, .. } => match self.thir[value].kind {
                            ExprKind::VarRef { id } => Some(id),
                            _ => None,
                        },
                        ExprKind::VarRef { id } => Some(id),
                        _ => None,
                    };
                    let tn = self.decl_temp(lt, Some(r))?;
                    let pl = self.place(*lhs)?;
                    let g = self.p.glue(lt)?;
                    let call = node(g, self.addr(pl.clone()));
                    let gone = id.and_then(|i| self.locals.get(&i).cloned()).and_then(|n| self.drop_entry(&n).map(|d| d.gone)).unwrap_or(false);
                    if gone {
                        let mut a = self.pval(pl);
                        a.extend([leaf("="), leaf(tn)]);
                        self.emit_all(a);
                        let n = self.locals[&id.unwrap()].clone();
                        self.drop_entry(&n).unwrap().gone = false;
                        return Ok(None);
                    }
                    match id.and_then(|i| self.flags.get(&i).cloned()) {
                        Some(f) => {
                            self.emit(node("if", vec![leaf(f.clone()), call]));
                            let mut a = self.pval(pl);
                            a.extend([leaf("="), leaf(tn)]);
                            self.emit_all(a);
                            self.emit_all(vec![leaf(f), leaf("="), leaf("1")]);
                        }
                        None => {
                            self.emit(call);
                            let mut a = self.pval(pl);
                            a.extend([leaf("="), leaf(tn)]);
                            self.emit_all(a);
                        }
                    }
                    return Ok(None);
                }
                let pl = self.place(*lhs)?;
                if matches!(lt.kind(), ty::Array(..)) {
                    // a C array copies by memcpy
                    let src = match r.as_slice() {
                        [x] if self.is_path(x) => vec![x.clone(), leaf("& address")],
                        _ => return Err("not yet: an array assigned from a value".into()),
                    };
                    let size = self.p.ty.size_align(lt)?.0;
                    let dst = self.addr(pl);
                    self.emit(node("memcpy", vec![wrap(dst), wrap(src), leaf(size.to_string())]));
                    return Ok(None);
                }
                let mut a = self.pval(pl);
                a.push(leaf("="));
                a.extend(one(r));
                self.emit_all(a);
                None
            }
            ExprKind::AssignOp { op, lhs, rhs } => {
                let lt = self.ety(*lhs);
                let r = self.value(*rhs)?.ok_or("an operand of nothing")?;
                let pl = self.place(*lhs)?;
                let op: BinOp = (*op).into();
                if matches!(op, BinOp::Div | BinOp::Rem) && lt.is_integral() {
                    self.div_check(&r, lt, span)?;
                }
                let o = binop_word(op).ok_or("not yet: that operator")?;
                let mut a = self.pval(pl);
                a.push(leaf(format!("{}=", o)));
                a.extend(one(r));
                self.emit_all(a);
                None
            }
            ExprKind::If { cond, then, else_opt, .. } => return self.iff(*cond, *then, *else_opt, t),
            ExprKind::Match { scrutinee, arms, .. } => return self.mtch(*scrutinee, arms, t),
            ExprKind::Loop { body } => {
                return Err(format!("a loop outside its scope {:?}", body));
            }
            ExprKind::Break { label, value } => {
                let (dest, depth, end) = self.loop_target(*label)?;
                if let Some(v) = value {
                    let val = self.value(*v)?;
                    if let (Some(d), Some(val)) = (dest, val) {
                        self.emit_all(vec![leaf(d), leaf("=")]);
                        self.emit_all(one(val));
                    }
                }
                let ds = self.drops_above(depth)?;
                self.emit_all(ds);
                match end {
                    Some(l) => self.emit(node("goto", vec![leaf(l)])),
                    None => self.emit(leaf("break")),
                }
                None
            }
            ExprKind::Continue { label } => {
                // the innermost loop: C's continue; an outer one: a goto to
                // a label at the end of its body
                let depth = (0..self.scopes.len())
                    .rev()
                    .find(|i| self.scopes[*i].is_loop && matches!(&self.scopes[*i].lp, Some((l, _)) if l == label))
                    .ok_or("a continue of no loop")?;
                let ds = self.drops_above(depth)?;
                self.emit_all(ds);
                if Some(*label) == self.loop_label {
                    self.emit(leaf("continue"));
                } else {
                    if self.scopes[depth].next.is_none() {
                        let n = self.fresh("next");
                        self.scopes[depth].next = Some(n);
                    }
                    let n = self.scopes[depth].next.clone().unwrap();
                    self.emit(node("goto", vec![leaf(n)]));
                }
                None
            }
            ExprKind::Return { value } => {
                let v = match value {
                    Some(v) => self.value(*v)?,
                    None => None,
                };
                self.ret(v)?;
                None
            }
            ExprKind::Tuple { fields } => {
                let fs: Vec<ExprId> = fields.iter().copied().collect();
                let idx: Vec<(FieldIdx, ExprId)> = fs.iter().enumerate().map(|(i, f)| (FieldIdx::from_usize(i), *f)).collect();
                return self.aggregate_value(t, VariantIdx::from_u32(0), &idx);
            }
            ExprKind::Adt(a) => {
                if !matches!(a.base, AdtExprBase::None) {
                    return Err("not yet: a struct update (..base)".into());
                }
                let idx: Vec<(FieldIdx, ExprId)> = a.fields.iter().map(|f| (f.name, f.expr)).collect();
                return self.aggregate_value(t, a.variant_index, &idx);
            }
            ExprKind::Closure(c) => {
                let idx: Vec<(FieldIdx, ExprId)> = c.upvars.iter().enumerate().map(|(i, f)| (FieldIdx::from_usize(i), *f)).collect();
                return self.aggregate_value(t, VariantIdx::from_u32(0), &idx);
            }
            ExprKind::Array { .. } | ExprKind::Repeat { .. } => {
                let mut k = self.p.ty.run(t)?;
                k.extend(self.array_items(e)?);
                let n = self.temp();
                self.emit(node(format!("{}:", n), k));
                Some(vec![leaf(n)])
            }
            k => return Err(format!("not yet: the expression {}", expr_kind_name(k))),
        })
    }

    // an array's items, as a declaration takes them
    fn array_items(&mut self, e: ExprId) -> Res<Vec<Node>> {
        let t = self.ety(e);
        let mut k = vec![];
        match &self.thir[e].kind {
            ExprKind::Array { fields } => {
                for f in fields.iter() {
                    let v = self.value(*f)?.ok_or("an element of nothing")?;
                    k.extend(one(v));
                }
            }
            ExprKind::Repeat { value, .. } => {
                let n = self.p.ty.layout(t)?.fields.count();
                let v = self.value(*value)?.ok_or("an element of nothing")?;
                if v.len() == 1 && v[0].is("0") {
                    k.push(node(":", vec![]));
                } else if n <= 64 {
                    for _ in 0..n {
                        k.extend(one(v.clone()));
                    }
                } else {
                    return Err("not yet: a repeat of more than 64".into());
                }
            }
            _ => return Err("array items".into()),
        }
        Ok(k)
    }

    fn mask(&self, t: Ty<'tcx>) -> u128 {
        let b = self.p.ty.layout(t).map(|l| l.size.bits()).unwrap_or(64);
        if b >= 128 { u128::MAX } else { (1u128 << b) - 1 }
    }

    // a value's field: a path when it is one, else a : with a . path
    fn field_of_value(&mut self, v: Vec<Node>, f: &str, _t: Ty<'tcx>) -> Res<Vec<Node>> {
        if let [x] = v.as_slice() {
            if self.is_path(x) {
                let mut x = x.clone();
                x.kids.push(leaf(f));
                return Ok(vec![x]);
            }
        }
        let mut k = one(v);
        k.push(leaf("."));
        k.push(leaf(f));
        Ok(vec![node(":", k)])
    }

    // a result narrower than an int, wrapped to its type as Rust's
    fn narrow(&mut self, v: Vec<Node>, t: Ty<'tcx>) -> Res<Vec<Node>> {
        if t.is_integral() && self.p.ty.layout(t)?.size.bytes() < 4 {
            let mut k = vec![node("cast", self.p.ty.run(t)?)];
            k.push(node(":", v));
            return Ok(k);
        }
        Ok(v)
    }

    fn div_check(&mut self, r: &[Node], t: Ty<'tcx>, span: Span) -> Res<()> {
        if r.len() == 1 && r[0].kids.is_empty() && r[0].text().parse::<i128>().map(|x| x != 0).unwrap_or(false) {
            return Ok(());
        }
        let li = self.tcx().lang_items();
        let f = li.get(rustc_hir::attrs::lang_items::LangItem::PanicDivZero).ok_or("no panic_const_div_by_zero lang item")?;
        let i = Instance::mono(self.tcx(), f);
        let n = self.p.want(i)?;
        let mut c = one(r.to_vec());
        c.push(leaf("=="));
        c.push(leaf("0"));
        let mut args = vec![];
        if self.p.ty.needs_track_caller(i) {
            args.push(self.loc_arg(span)?);
        }
        c.push(if args.is_empty() { leaf(n) } else { node(n, args) });
        self.emit(node("if", c));
        let _ = t;
        Ok(())
    }

    fn binop(&mut self, op: BinOp, l: Vec<Node>, r: Vec<Node>, lt: Ty<'tcx>, t: Ty<'tcx>, span: Span) -> Res<Vec<Node>> {
        if matches!(op, BinOp::Div | BinOp::Rem) && lt.is_integral() {
            let rr = match r.as_slice() {
                [x] if x.kids.is_empty() => r.clone(),
                _ => vec![leaf(self.decl_temp(lt, Some(r.clone()))?)],
            };
            self.div_check(&rr, lt, span)?;
            let mut v = one(l);
            v.push(leaf(binop_word(op).unwrap()));
            v.extend(rr);
            return self.narrow(v, t);
        }
        if op == BinOp::Offset {
            let mut v = one(l);
            v.push(leaf("+"));
            v.extend(one(r));
            return Ok(v);
        }
        let o = binop_word(op).ok_or_else(|| format!("not yet: the operator {:?}", op))?;
        let mut v = one(l);
        v.push(leaf(o));
        v.extend(one(r));
        if matches!(op, BinOp::Eq | BinOp::Ne | BinOp::Lt | BinOp::Le | BinOp::Gt | BinOp::Ge) {
            return Ok(v);
        }
        self.narrow(v, t)
    }

    // a struct, tuple, closure or variant made of its fields' values
    fn aggregate_value(&mut self, t: Ty<'tcx>, v: VariantIdx, fields: &[(FieldIdx, ExprId)]) -> Res<Option<Vec<Node>>> {
        self.aggregate_value2(t, v, fields, false)
    }

    fn aggregate_value2(&mut self, t: Ty<'tcx>, v: VariantIdx, fields: &[(FieldIdx, ExprId)], as_items: bool) -> Res<Option<Vec<Node>>> {
        let mut vals: HashMap<usize, Vec<Node>> = HashMap::new();
        for (f, e) in fields {
            if let Some(x) = self.value(*e)? {
                vals.insert(f.as_usize(), x);
            }
        }
        if self.p.ty.is_zst(t) {
            return Ok(None);
        }
        let repr = self.p.ty.enum_repr(t)?;
        if let Some(EnumRepr::NullPtr { data_variant, .. }) = repr {
            if v.as_usize() == data_variant {
                return Ok(Some(vals.into_values().next().ok_or("a pointer of nothing")?));
            }
            return Ok(Some(vec![leaf("0")]));
        }
        let fl = self.p.ty.fields(t, v.as_usize())?;
        if let Some(EnumRepr::Union { variants, .. }) = repr {
            // a variant: zero, then its fields and its tag
            let n = self.decl_temp(t, None)?;
            let m = variants[v.as_usize()].clone();
            for f in fl.iter() {
                let x = match f.idx {
                    Some(i) => match vals.remove(&i) {
                        Some(x) => x,
                        None => continue,
                    },
                    None if f.name == "tag" => {
                        let tv = self.p.ty.tag_value(t, v.as_usize())?.ok_or("a tag")?;
                        vec![leaf(lit_u(tv))]
                    }
                    None => continue,
                };
                let mut a = vec![node(n.clone(), vec![leaf(m.clone()), leaf(f.name.clone())]), leaf("=")];
                a.extend(one(x));
                self.emit_all(a);
            }
            return Ok(Some(vec![leaf(n)]));
        }
        if matches!(t.kind(), ty::Adt(adt, _) if adt.is_union()) {
            // a union: zero, then the one field it is given
            let n = self.decl_temp(t, None)?;
            for f in fl.iter() {
                if let Some(x) = f.idx.and_then(|i| vals.remove(&i)) {
                    let mut a = vec![node(n.clone(), vec![leaf(f.name.clone())]), leaf("=")];
                    a.extend(one(x));
                    self.emit_all(a);
                }
            }
            return Ok(Some(vec![leaf(n)]));
        }
        let mut items = vec![];
        for f in fl.iter() {
            match f.idx {
                Some(i) => items.extend(one(vals.remove(&i).unwrap_or_else(|| vec![leaf("0")]))),
                None => items.push(node(":", vec![])),
            }
        }
        if as_items {
            // a declaration's items, one a field
            return Ok(Some(items));
        }
        let mut k = self.p.ty.run(t)?;
        k.extend(items);
        let n = self.temp();
        self.emit(node(format!("{}:", n), k));
        Ok(Some(vec![leaf(n)]))
    }

    // a struct, tuple or closure value as a declaration's items (None: not one)
    fn struct_items(&mut self, e: ExprId) -> Res<Option<Vec<Node>>> {
        let t = self.ety(e);
        if self.p.ty.is_zst(t) || self.p.ty.enum_repr(t)?.is_some() {
            return Ok(None);
        }
        if let ty::Adt(adt, _) = t.kind() {
            if adt.is_enum() || adt.is_union() {
                return Ok(None);
            }
        }
        let idx: Vec<(FieldIdx, ExprId)> = match &self.thir[e].kind {
            ExprKind::Adt(a) if matches!(a.base, AdtExprBase::None) => a.fields.iter().map(|f| (f.name, f.expr)).collect(),
            ExprKind::Tuple { fields } => fields.iter().enumerate().map(|(i, f)| (FieldIdx::from_usize(i), *f)).collect(),
            ExprKind::Closure(c) => c.upvars.iter().enumerate().map(|(i, f)| (FieldIdx::from_usize(i), *f)).collect(),
            _ => return Ok(None),
        };
        self.aggregate_value2(t, VariantIdx::from_u32(0), &idx, true)
    }

    fn call(&mut self, fun: ExprId, args: &[ExprId], span: Span, t: Ty<'tcx>) -> Res<Option<Vec<Node>>> {
        let tcx = self.tcx();
        let ft = self.ety(fun);
        let mut avals = Vec::new();
        let (callee, inst) = match ft.kind() {
            ty::FnDef(d, gargs) => {
                let i = Instance::try_resolve(tcx, self.p.ty.env, *d, gargs.no_bound_vars().ok_or("bound")?)
                    .map_err(|_| "resolve".to_string())?
                    .ok_or_else(|| format!("no instance of {}", show(ft)))?;
                (None, Some(i))
            }
            ty::FnPtr(..) => {
                let v = self.value(fun)?.ok_or("a call of nothing")?;
                let n = match v.as_slice() {
                    [x] if x.kids.is_empty() && self.used.contains(&x.text()) => x.text(),
                    _ => self.decl_temp(ft, Some(v))?,
                };
                (Some(n), None)
            }
            _ => return Err(format!("not yet: a call of {}", show(ft))),
        };
        let mut inst = inst;
        if let Some(i) = inst {
            if let InstanceKind::Intrinsic(d) = i.def {
                if let Some(r) = self.intrinsic(d, i, args, span, t)? {
                    return Ok(r);
                }
                // not written by ffrx: its fallback body, if it has one
                match tcx.intrinsic(d) {
                    Some(x) if !x.must_be_overridden => inst = Some(Instance { def: InstanceKind::Item(d), args: i.args }),
                    _ => return Err(format!("not yet: the intrinsic {}", tcx.item_name(d))),
                }
            }
        }
        let rust_call = match ft.kind() {
            ty::FnDef(..) => ft.fn_sig(tcx).abi() == rustc_abi::ExternAbi::RustCall,
            _ => false,
        };
        for (k, a) in args.iter().enumerate() {
            let at = self.ety(*a);
            if rust_call && k == args.len() - 1 {
                // rust-call: the tuple's fields are the arguments
                if let ExprKind::Tuple { fields } = &self.thir[strip_scope(self.thir, *a)].kind {
                    for f in fields.iter() {
                        if let Some(v) = self.value(*f)? {
                            avals.push(wrap(v));
                        }
                    }
                } else {
                    let pl = self.place(*a)?;
                    let ty::Tuple(ts) = at.kind() else { return Err("rust-call".into()) };
                    for j in 0..ts.len() {
                        if let Some(fp) = self.field_place(pl.clone(), at, VariantIdx::from_u32(0), FieldIdx::from_usize(j))? {
                            avals.push(wrap(self.pval(fp)));
                        }
                    }
                }
                continue;
            }
            if let Some(v) = self.value(*a)? {
                avals.push(wrap(v));
            }
        }
        let call = match (callee, inst) {
            (Some(n), _) => {
                if avals.is_empty() {
                    vec![node(n, vec![leaf(".")])]
                } else {
                    vec![node(n, avals)]
                }
            }
            (None, Some(i)) => match i.def {
                InstanceKind::Virtual(d, _) => {
                    // through the vtable: s / vtable / method / s's data / ...
                    let recv = avals.remove(0);
                    let r = if recv.kids.is_empty() || self.is_path(&recv) {
                        recv
                    } else {
                        let at = self.ety(args[0]);
                        leaf(self.decl_temp(at, Some(vec![recv]))?)
                    };
                    let mname = self.p.ty.safe(&tcx.item_name(d).to_string());
                    let mut path = r.kids.clone();
                    path.push(leaf("vtable"));
                    path.push(leaf(mname));
                    let mut data = r.clone();
                    data.kids.push(leaf("data"));
                    path.push(data);
                    path.extend(avals);
                    if self.p.ty.needs_track_caller(i) {
                        path.push(self.loc_arg(span)?);
                    }
                    vec![node(r.content_str(), path)]
                }
                InstanceKind::Item(_) | InstanceKind::Shim(ty::ShimKind::DropGlue(..)) => {
                    let n = self.p.want(i)?;
                    if self.p.ty.needs_track_caller(i) {
                        avals.push(self.loc_arg(span)?);
                    }
                    if avals.is_empty() { vec![leaf(n)] } else { vec![node(n, avals)] }
                }
                InstanceKind::Shim(ty::ShimKind::FnPtr(_, fty)) => {
                    // a function item or pointer called through Fn*: the call itself
                    // the receiver: the function (a ZST, no argument), or
                    // its address for call and call_mut
                    let rt = self.ety(args[0]);
                    let by_ref = matches!(rt.kind(), ty::Ref(..));
                    match fty.kind() {
                        ty::FnDef(fd, fargs) => {
                            if !self.p.ty.is_zst(rt) {
                                avals.remove(0);
                            }
                            let fargs = fargs.no_bound_vars().ok_or("bound")?;
                            let fi = Instance::try_resolve(tcx, self.p.ty.env, *fd, fargs)
                                .map_err(|_| "resolve".to_string())?
                                .ok_or_else(|| format!("no instance of {}", show(fty)))?;
                            let n = self.p.want(fi)?;
                            if self.p.ty.needs_track_caller(fi) {
                                avals.push(self.loc_arg(span)?);
                            }
                            if avals.is_empty() { vec![leaf(n)] } else { vec![node(n, avals)] }
                        }
                        ty::FnPtr(..) => {
                            let mut f = avals.remove(0);
                            if by_ref {
                                f = node(":", vec![f, leaf("* pointer")]);
                            }
                            let fname = if f.kids.is_empty() { f.content_str() } else { self.decl_temp(fty, Some(vec![f]))? };
                            if avals.is_empty() { vec![node(fname, vec![leaf(".")])] } else { vec![node(fname, avals)] }
                        }
                        _ => return Err(format!("not yet: a call through Fn of {}", show(fty))),
                    }
                }
                InstanceKind::Shim(ty::ShimKind::ClosureOnce { .. }) => {
                    // FnOnce of an Fn or FnMut closure: its body with the closure's address
                    let ct = self.ety(args[0]);
                    let ty::Closure(cd, cargs) = ct.kind() else { return Err(format!("not yet: ClosureOnce of {}", show(ct))) };
                    let ci = Instance::new_raw(*cd, cargs);
                    let n = self.p.want(ci)?;
                    let recv = if self.p.ty.is_zst(ct) {
                        wrap(self.dangling(ct)?)
                    } else {
                        let r = avals.remove(0);
                        let tn = if r.kids.is_empty() { r.content_str() } else { self.decl_temp(ct, Some(vec![r]))? };
                        node(":", vec![leaf(tn), leaf("& address")])
                    };
                    avals.insert(0, recv);
                    if self.p.ty.needs_track_caller(ci) {
                        avals.push(self.loc_arg(span)?);
                    }
                    vec![node(n, avals)]
                }
                ref k => return Err(format!("not yet: a call of the instance kind {:?}", k)),
            },
            _ => unreachable!(),
        };
        if self.p.ty.is_zst(t) || t.is_never() {
            self.emit_all(call);
            return Ok(None);
        }
        Ok(Some(call))
    }

    // the values of a call's arguments (nothing for a ZST's)
    fn arg_vals(&mut self, args: &[ExprId]) -> Res<Vec<Vec<Node>>> {
        let mut v = Vec::new();
        for a in args {
            v.push(self.value(*a)?.unwrap_or_default());
        }
        Ok(v)
    }

    // an intrinsic ffrx writes as code; None: not one of those (a fallback
    // body, if it has one, is called instead)
    fn intrinsic(&mut self, d: DefId, i: Instance<'tcx>, args: &[ExprId], span: Span, t: Ty<'tcx>) -> Res<Option<Option<Vec<Node>>>> {
        let tcx = self.tcx();
        let name = tcx.item_name(d).to_string();
        let ta = |k: usize| crate::types::unpat(i.args.type_at(k));
        let arith = |op: &str| -> Option<&'static str> {
            Some(match op {
                "unchecked_add" | "wrapping_add" => "+",
                "unchecked_sub" | "wrapping_sub" => "-",
                "unchecked_mul" | "wrapping_mul" => "*",
                "unchecked_div" | "exact_div" => "/",
                "unchecked_rem" => "%",
                "unchecked_shl" => "<<",
                "unchecked_shr" => ">>",
                _ => return None,
            })
        };
        let r = match name.as_str() {
            "caller_location" => Some(vec![self.loc_arg(span)?]),
            "size_of" | "align_of" => {
                let l = self.p.ty.layout(ta(0))?;
                let n = if name == "size_of" { l.size.bytes() } else { l.align.abi.bytes() };
                Some(vec![leaf(n.to_string())])
            }
            "needs_drop" => Some(vec![leaf(if self.p.ty.needs_drop(ta(0)) { "1" } else { "0" })]),
            "forget" => {
                self.arg_vals(args)?;
                None
            }
            "black_box" => self.value(args[0])?,
            "transmute" | "transmute_unchecked" => {
                let (src, dst) = (ta(0), ta(1));
                let v = self.value(args[0])?;
                if self.p.ty.is_zst(dst) {
                    return Ok(Some(None));
                }
                let size = self.p.ty.layout(dst)?.size.bytes();
                let from = match (v, src.kind()) {
                    (_, ty::Array(..)) => {
                        let pl = self.place(args[0])?;
                        wrap(self.addr(pl))
                    }
                    (Some(v), _) => {
                        let n = self.decl_temp(src, Some(v))?;
                        node(":", vec![leaf(n), leaf("& address")])
                    }
                    (None, _) => return Err("a transmute of nothing".into()),
                };
                let dn = self.decl_temp(dst, None)?;
                self.emit(node("memcpy", vec![node(":", vec![leaf(dn.clone()), leaf("& address")]), from, leaf(size.to_string())]));
                Some(vec![leaf(dn)])
            }
            "copy_nonoverlapping" | "copy" | "write_bytes" => {
                let size = self.p.ty.layout(ta(0))?.size.bytes();
                let v = self.arg_vals(args)?;
                let n = node(":", vec![wrap(v[2].clone()), leaf("*"), leaf(size.to_string())]);
                let (f, a, b) = match name.as_str() {
                    "copy_nonoverlapping" => ("memcpy", v[1].clone(), v[0].clone()),
                    "copy" => ("memmove", v[1].clone(), v[0].clone()),
                    _ => ("memset", v[0].clone(), v[1].clone()),
                };
                self.emit(node(f, vec![wrap(a), wrap(b), n]));
                None
            }
            "offset" | "arith_offset" => {
                let v = self.arg_vals(args)?;
                let mut e = one(v[0].clone());
                e.push(leaf("+"));
                e.extend(one(v[1].clone()));
                Some(e)
            }
            "ptr_offset_from" | "ptr_offset_from_unsigned" => {
                let v = self.arg_vals(args)?;
                let mut e = one(v[0].clone());
                e.push(leaf("-"));
                e.extend(one(v[1].clone()));
                let mut k = vec![node("cast", self.p.ty.run(t)?)];
                k.push(node(":", e));
                Some(k)
            }
            n if arith(n).is_some() => {
                let v = self.arg_vals(args)?;
                let mut e = one(v[0].clone());
                e.push(leaf(arith(n).unwrap()));
                e.extend(one(v[1].clone()));
                Some(self.narrow(e, t)?)
            }
            "read_via_copy" => {
                let v = self.value(args[0])?.ok_or("a read of nothing")?;
                Some(self.pval(Place::Deref(v)))
            }
            "write_via_move" => {
                let v = self.arg_vals(args)?;
                if !v[1].is_empty() {
                    let mut a = self.pval(Place::Deref(v[0].clone()));
                    a.push(leaf("="));
                    a.push(wrap(v[1].clone()));
                    self.emit_all(a);
                }
                None
            }
            "add_with_overflow" | "sub_with_overflow" | "mul_with_overflow" => {
                // (the wrapped result, whether it overflowed): a tuple temp
                let it = ta(0);
                let v = self.arg_vals(args)?;
                let a = self.decl_temp(it, Some(v[0].clone()))?;
                let b = self.decl_temp(it, Some(v[1].clone()))?;
                let op = &name[..3];
                let w = match op { "add" => "+", "sub" => "-", _ => "*" };
                let r = {
                    let e = self.narrow(vec![leaf(a.clone()), leaf(w), leaf(b.clone())], it)?;
                    self.decl_temp(it, Some(e))?
                };
                let g = |x: Vec<Node>| node(":", x);
                let l = |s: &str| leaf(s.to_string());
                let signed = it.is_signed();
                let c: Vec<Node> = match (op, signed) {
                    ("add", false) => vec![l(&r), l("<"), l(&a)],
                    ("sub", false) => vec![l(&a), l("<"), l(&b)],
                    ("mul", false) => vec![g(vec![l(&b), l("!="), l("0")]), l("&&"), g(vec![g(vec![l(&r), l("/"), l(&b)]), l("!="), l(&a)])],
                    ("add", true) => vec![
                        g(vec![g(vec![l(&a), l("^"), l(&r)]), l("&"), g(vec![l(&b), l("^"), l(&r)])]),
                        l("<"),
                        l("0"),
                    ],
                    ("sub", true) => vec![
                        g(vec![g(vec![l(&a), l("^"), l(&b)]), l("&"), g(vec![l(&a), l("^"), l(&r)])]),
                        l("<"),
                        l("0"),
                    ],
                    _ => {
                        let bits = self.p.ty.layout(it)?.size.bits();
                        let min = self.int_lit(1u128 << (bits - 1), it);
                        vec![
                            g(vec![l(&a), l("!="), l("0")]),
                            l("&&"),
                            g(vec![
                                g(vec![g(vec![l(&a), l("=="), l("-1")]), l("&&"), g(vec![l(&b), l("=="), leaf(min)])]),
                                l("||"),
                                g(vec![g(vec![l(&r), l("/"), l(&a)]), l("!="), l(&b)]),
                            ]),
                        ]
                    }
                };
                let items = vec![leaf(r), g(c)];
                Some(vec![leaf(self.decl_temp(t, Some(items))?)])
            }
            "saturating_add" | "saturating_sub" => {
                let it = ta(0);
                let v = self.arg_vals(args)?;
                let a = self.decl_temp(it, Some(v[0].clone()))?;
                let b = self.decl_temp(it, Some(v[1].clone()))?;
                let add = name == "saturating_add";
                let w = if add { "+" } else { "-" };
                let e = self.narrow(vec![leaf(a.clone()), leaf(w), leaf(b.clone())], it)?;
                let r = self.decl_temp(it, Some(e))?;
                let bits = self.p.ty.layout(it)?.size.bits();
                let g = |x: Vec<Node>| node(":", x);
                let l = |s: &str| leaf(s.to_string());
                if !it.is_signed() {
                    let (c, sat) = if add { (vec![l(&r), l("<"), l(&a)], self.int_lit(u128::MAX >> (128 - bits), it)) } else { (vec![l(&a), l("<"), l(&b)], "0".to_string()) };
                    self.emit(node("if", vec![g(c), l(&r), l("="), leaf(sat)]));
                } else {
                    let c = if add {
                        vec![g(vec![g(vec![l(&a), l("^"), l(&r)]), l("&"), g(vec![l(&b), l("^"), l(&r)])]), l("<"), l("0")]
                    } else {
                        vec![g(vec![g(vec![l(&a), l("^"), l(&b)]), l("&"), g(vec![l(&a), l("^"), l(&r)])]), l("<"), l("0")]
                    };
                    let o = self.decl_temp(tcx.types.u8, Some(c))?;
                    let max = self.int_lit((1u128 << (bits - 1)) - 1, it);
                    let min = self.int_lit(1u128 << (bits - 1), it);
                    self.emit(node("if", vec![l(&o), l(&r), l("="), leaf(max)]));
                    self.emit(node("if", vec![g(vec![l(&o), l("&&"), g(vec![l(&a), l("<"), l("0")])]), l(&r), l("="), leaf(min)]));
                }
                Some(vec![leaf(r)])
            }
            "three_way_compare" => {
                // Ordering (repr i8, its tag alone): (a > b) - (a < b)
                let it = ta(0);
                let v = self.arg_vals(args)?;
                let a = self.decl_temp(it, Some(v[0].clone()))?;
                let b = self.decl_temp(it, Some(v[1].clone()))?;
                let n = self.decl_temp(t, None)?;
                let e = vec![
                    node(":", vec![leaf(a.clone()), leaf(">"), leaf(b.clone())]),
                    leaf("-"),
                    node(":", vec![leaf(a), leaf("<"), leaf(b)]),
                ];
                let mut k = vec![node(n.clone(), vec![leaf("tag")]), leaf("=")];
                k.push(node(":", e));
                self.emit_all(k);
                Some(vec![leaf(n)])
            }
            "discriminant_value" => {
                let et = ta(0);
                let v = self.value(args[0])?.ok_or("the discriminant of nothing")?;
                match (self.p.ty.enum_repr(et)?, et.kind()) {
                    (Some(EnumRepr::Union { variant_fn, .. }) | Some(EnumRepr::NullPtr { variant_fn, .. }), ty::Adt(adt, _)) => {
                        let vi = node(variant_fn, one(v));
                        let ds: Vec<u128> = adt.discriminants(tcx).map(|(_, d)| d.val).collect();
                        if ds.iter().enumerate().all(|(i, d)| *d == i as u128) {
                            let mut k = vec![node("cast", self.p.ty.run(t)?)];
                            k.push(vi);
                            Some(k)
                        } else {
                            let vn = self.decl_temp(tcx.types.u64, Some(vec![vi]))?;
                            let d = self.decl_temp(t, Some(vec![leaf(self.int_lit(ds[0], t))]))?;
                            for (i, dv) in ds.iter().enumerate().skip(1) {
                                let lit = self.int_lit(*dv, t);
                                self.emit(node("if", vec![node(":", vec![leaf(vn.clone()), leaf("=="), leaf(i.to_string())]), leaf(d.clone()), leaf("="), leaf(lit)]));
                            }
                            Some(vec![leaf(d)])
                        }
                    }
                    _ => {
                        // not an enum (or one of one variant): 0
                        let _ = v;
                        Some(vec![leaf("0")])
                    }
                }
            }
            "slice_get_unchecked" => {
                // the element's address: the slice's ptr plus the index
                let v = self.arg_vals(args)?;
                let mut k = vec![node("cast", self.p.ty.run(t)?)];
                let mut e = one(self.field_of_value(v[0].clone(), "ptr", t)?);
                e.push(leaf("+"));
                e.extend(one(v[1].clone()));
                k.push(node(":", e));
                Some(k)
            }
            "abort" | "unreachable" => {
                // unreachable is UB if reached: abort, as the safe choice
                self.emit(leaf("abort"));
                None
            }
            "assume" | "cold_path" => {
                self.arg_vals(args)?;
                None
            }
            "likely" | "unlikely" => self.value(args[0])?,
            // run time: no UB checks (as -Copt-level=2 without debug
            // assertions), nothing known while compiling
            "ub_checks" | "contract_checks" | "overflow_checks" | "is_val_statically_known" => Some(vec![leaf("0")]),
            "size_of_val" | "align_of_val" if !matches!(ta(0).kind(), ty::Slice(_) | ty::Str | ty::Dynamic(..)) => {
                self.arg_vals(args)?;
                let l = self.p.ty.layout(ta(0))?;
                let n = if name == "size_of_val" { l.size.bytes() } else { l.align.abi.bytes() };
                Some(vec![leaf(n.to_string())])
            }
            "size_of_val" | "align_of_val" if matches!(ta(0).kind(), ty::Slice(_) | ty::Str) => {
                let et = match ta(0).kind() { ty::Slice(e) => *e, _ => tcx.types.u8 };
                let l = self.p.ty.layout(et)?;
                if name == "align_of_val" {
                    self.arg_vals(args)?;
                    Some(vec![leaf(l.align.abi.bytes().to_string())])
                } else {
                    let v = self.value(args[0])?.ok_or("a size of nothing")?;
                    let mut e = one(self.field_of_value(v, "len", t)?);
                    e.push(leaf("*"));
                    e.push(leaf(l.size.bytes().to_string()));
                    Some(e)
                }
            }
            "ptr_metadata" => {
                let pt = ta(0);
                let v = self.value(args[0])?.ok_or("the metadata of nothing")?;
                let p = Ty::new_imm_ptr(tcx, pt);
                if !self.p.ty.is_fat_ptr(p) {
                    None
                } else if matches!(pt.kind(), ty::Slice(_) | ty::Str) {
                    Some(self.field_of_value(v, "len", t)?)
                } else {
                    return Err(format!("not yet: the metadata of a pointer to {}", show(pt)));
                }
            }
            "aggregate_raw_ptr" => {
                let v = self.arg_vals(args)?;
                let mut k = vec![node("cast", self.p.ty.run(t)?)];
                if !self.p.ty.is_fat_ptr(t) {
                    k.push(wrap(v[0].clone()));
                    Some(k)
                } else {
                    let pointee = t.builtin_deref(true).ok_or("a fat pointer's pointee")?;
                    let pty = match pointee.kind() {
                        ty::Slice(e) if !self.p.ty.is_zst(*e) => Ty::new_imm_ptr(tcx, *e),
                        ty::Str => Ty::new_imm_ptr(tcx, tcx.types.u8),
                        ty::Slice(_) => Ty::new_imm_ptr(tcx, tcx.types.unit),
                        _ => return Err(format!("not yet: a raw pointer to {} from its parts", show(pointee))),
                    };
                    let mut items = vec![node(":", {
                        let mut c = vec![node("cast", if self.p.ty.is_zst(pty.builtin_deref(true).unwrap()) { vec![leaf("void"), leaf("* pointer")] } else { self.p.ty.run(pty)? })];
                        c.push(wrap(v[0].clone()));
                        c
                    })];
                    items.push(wrap(v[1].clone()));
                    Some(vec![leaf(self.decl_temp(t, Some(items))?)])
                }
            }
            "const_eval_select" => {
                // at run time: the third argument's function, the first's fields
                let g = ta(2);
                let ty::FnDef(gd, gargs) = g.kind() else { return Err("const_eval_select of no function".into()) };
                let gi = Instance::try_resolve(tcx, self.p.ty.env, *gd, gargs.no_bound_vars().ok_or("bound")?)
                    .map_err(|_| "resolve".to_string())?
                    .ok_or("no instance for const_eval_select")?;
                let n = self.p.want(gi)?;
                let a0 = strip_scope(self.thir, args[0]);
                let mut av = vec![];
                if let ExprKind::Tuple { fields } = &self.thir[a0].kind {
                    let fs: Vec<ExprId> = fields.iter().copied().collect();
                    for f in fs {
                        if let Some(v) = self.value(f)? {
                            av.push(wrap(v));
                        }
                    }
                } else {
                    let at = self.ety(a0);
                    let pl = self.place(a0)?;
                    let ty::Tuple(ts) = at.kind() else { return Err("const_eval_select's arguments".into()) };
                    for j in 0..ts.len() {
                        if let Some(fp) = self.field_place(pl.clone(), at, VariantIdx::from_u32(0), FieldIdx::from_usize(j))? {
                            av.push(wrap(self.pval(fp)));
                        }
                    }
                }
                if self.p.ty.needs_track_caller(gi) {
                    av.push(self.loc_arg(span)?);
                }
                let c = if av.is_empty() { leaf(n) } else { node(n, av) };
                if self.p.ty.is_zst(t) || t.is_never() {
                    self.emit(c);
                    None
                } else {
                    Some(vec![c])
                }
            }
            _ => return Ok(None),
        };
        Ok(Some(r))
    }

    // a let chain's conditions (`if let A = a && b && let C = c`), in order
    fn chain_conds(&self, e: ExprId, out: &mut Vec<ExprId>) {
        let e = strip_scope(self.thir, e);
        if let ExprKind::LogicalOp { op: LogicalOp::And, lhs, rhs } = self.thir[e].kind {
            self.chain_conds(lhs, out);
            self.chain_conds(rhs, out);
        } else {
            out.push(e);
        }
    }

    // a let chain: an if per condition, each inside the one before (a let's
    // bindings in what follows it), the then-branch in the innermost; flag
    // set there when there is an else-branch, which runs when it is not
    fn chain_if(&mut self, conds: &[ExprId], then: ExprId, dest: Option<&str>, flag: Option<&str>) -> Res<()> {
        let Some((&c, rest)) = conds.split_first() else {
            if let Some(f) = flag {
                self.emit_all(vec![leaf(f), leaf("="), leaf("1")]);
            }
            return self.branch(then, dest);
        };
        let (cv, binds) = if let ExprKind::Let { expr, pat } = &self.thir[c].kind {
            let pl = self.place(*expr)?;
            let tv = self.test(pat, pl.clone())?.unwrap_or_else(|| vec![leaf("1")]);
            (tv, Some((pat.clone(), pl)))
        } else {
            (self.value(c)?.ok_or("a condition of nothing")?, None)
        };
        let tb = self.nested(|s| {
            if let Some((pat, pl)) = &binds {
                s.bind(pat, pl.clone())?;
            }
            s.chain_if(rest, then, dest, flag)
        })?;
        let mut k = one(cv);
        k.extend(tb);
        self.emit(node("if", k));
        Ok(())
    }

    fn iff(&mut self, cond: ExprId, then: ExprId, els: Option<ExprId>, t: Ty<'tcx>) -> Res<Option<Vec<Node>>> {
        let dest = if self.p.ty.is_zst(t) || t.is_never() { None } else { Some(self.decl_temp(t, None)?) };
        let mut conds = Vec::new();
        self.chain_conds(cond, &mut conds);
        if conds.len() > 1 && conds.iter().any(|c| matches!(self.thir[*c].kind, ExprKind::Let { .. })) {
            let flag = if els.is_some() { Some(self.decl_temp(self.tcx().types.u8, Some(vec![leaf("0")]))?) } else { None };
            self.chain_if(&conds, then, dest.as_deref(), flag.as_deref())?;
            if let (Some(e), Some(f)) = (els, flag) {
                let d3 = dest.clone();
                let eb = self.nested(|s| s.branch(e, d3.as_deref()))?;
                if !eb.is_empty() {
                    let mut k = vec![node(":", vec![leaf(f), leaf("=="), leaf("0")])];
                    k.extend(eb);
                    self.emit(node("if", k));
                }
            }
            return Ok(dest.map(|d| vec![leaf(d)]));
        }
        // if let: the pattern's test, its bindings in the branch
        let c = strip_scope(self.thir, cond);
        let (cv, binds) = if let ExprKind::Let { expr, pat } = &self.thir[c].kind {
            let pl = self.place(*expr)?;
            let tv = self.test(pat, pl.clone())?.unwrap_or_else(|| vec![leaf("1")]);
            (tv, Some((pat.clone(), pl)))
        } else {
            (self.value(cond)?.ok_or("a condition of nothing")?, None)
        };
        let d2 = dest.clone();
        let tb = self.nested(|s| {
            if let Some((pat, pl)) = &binds {
                s.bind(pat, pl.clone())?;
            }
            s.branch(then, d2.as_deref())
        })?;
        let mut k = one(cv);
        k.extend(tb);
        self.emit(node("if", k));
        if let Some(e) = els {
            let d3 = dest.clone();
            let eb = self.nested(|s| s.branch(e, d3.as_deref()))?;
            if !eb.is_empty() {
                self.emit(node("else", eb));
            }
        }
        Ok(dest.map(|d| vec![leaf(d)]))
    }

    // a branch's statements, its value into dest
    fn branch(&mut self, e: ExprId, dest: Option<&str>) -> Res<()> {
        let inner = strip_scope(self.thir, e);
        if let ExprKind::Block { block } = self.thir[inner].kind {
            self.block(block, dest)?;
            return Ok(());
        }
        let v = self.value(e)?;
        if let (Some(d), Some(v)) = (dest, v) {
            self.emit_all(vec![leaf(d), leaf("=")]);
            self.emit_all(one(v));
        }
        Ok(())
    }

    fn mtch(&mut self, scrut: ExprId, arms: &[ArmId], t: Ty<'tcx>) -> Res<Option<Vec<Node>>> {
        let dest = if self.p.ty.is_zst(t) || t.is_never() { None } else { Some(self.decl_temp(t, None)?) };
        let mut pl = self.place(scrut)?;
        let st = self.ety(scrut);
        // a switch: every arm a variant of the enum (behind as many derefs)
        // with fields that always match, no guard, no break or continue in it
        let pats: Vec<&Pat<'tcx>> = arms.iter().map(|a| &*self.thir[*a].pattern).collect();
        let mut peeled: Vec<&Pat<'tcx>> = pats.clone();
        let mut et = st;
        while peeled.iter().all(|p| matches!(p.kind, PatKind::Deref { .. } | PatKind::Wild)) && peeled.iter().any(|p| matches!(p.kind, PatKind::Deref { .. })) {
            peeled = peeled.iter().map(|p| if let PatKind::Deref { subpattern, .. } = &p.kind { &**subpattern } else { *p }).collect();
            let v = self.pval(pl);
            pl = Place::Deref(v);
            et = et.builtin_deref(true).ok_or("deref")?;
        }
        let repr = self.p.ty.enum_repr(et)?;
        let simple = |p: &Pat<'tcx>| -> bool {
            fn irref(p: &Pat<'_>) -> bool {
                match &p.kind {
                    PatKind::Wild => true,
                    PatKind::Binding { subpattern: None, .. } => true,
                    PatKind::Binding { subpattern: Some(s), .. } => irref(s),
                    PatKind::Leaf { subpatterns } => subpatterns.iter().all(|f| irref(&f.pattern)),
                    _ => false,
                }
            }
            match &p.kind {
                PatKind::Wild => true,
                PatKind::Variant { subpatterns, .. } => subpatterns.iter().all(|f| irref(&f.pattern)),
                _ => false,
            }
        };
        let mut hb = HasBreak { thir: self.thir, found: false };
        for a in arms {
            hb.visit_expr(&self.thir[self.thir[*a].body]);
        }
        let use_switch = repr.is_some()
            && !hb.found
            && arms.iter().all(|a| self.thir[*a].guard.is_none())
            && peeled.iter().all(|p| simple(p));
        if use_switch {
            let vf = match repr.unwrap() {
                EnumRepr::Union { variant_fn, .. } | EnumRepr::NullPtr { variant_fn, .. } => variant_fn,
            };
            let a = self.addr(pl.clone());
            let mut sw = vec![node(vf, a)];
            let mut seen_default = false;
            for (k, a) in arms.iter().enumerate() {
                let arm = &self.thir[*a];
                let p = peeled[k];
                let body = arm.body;
                let d = dest.clone();
                let pl2 = pl.clone();
                let stm = self.nested(|s| {
                    s.bind(p, pl2)?;
                    s.branch(body, d.as_deref())
                })?;
                let mut c = match &p.kind {
                    PatKind::Variant { variant_index, .. } => vec![leaf(variant_index.as_usize().to_string())],
                    _ => {
                        seen_default = true;
                        vec![]
                    }
                };
                c.extend(stm);
                c.push(leaf("break"));
                sw.push(node(if c.len() > 0 && matches!(p.kind, PatKind::Wild) { "default" } else { "case" }, c));
                if seen_default {
                    break;
                }
            }
            self.emit(node("switch", sw));
            return Ok(dest.map(|d| vec![leaf(d)]));
        }
        // an if chain; with a guard a matched flag
        let guards = arms.iter().any(|a| self.thir[*a].guard.is_some());
        let flag = if guards { Some(self.decl_temp(self.tcx().types.u8, None)?) } else { None };
        let mut chain: Vec<(Option<Vec<Node>>, Vec<Node>)> = vec![];
        for a in arms.iter() {
            let arm = &self.thir[*a];
            let (pat, guard, body) = (arm.pattern.clone(), arm.guard, arm.body);
            let c = self.test(&pat, pl.clone())?;
            let d = dest.clone();
            let pl2 = pl.clone();
            let f2 = flag.clone();
            let stm = self.nested(|s| {
                s.bind(&pat, pl2)?;
                match guard {
                    Some(g) => {
                        let gv = s.value(g)?.ok_or("a guard of nothing")?;
                        let inner = s.nested(|s2| {
                            s2.emit_all(vec![leaf(f2.clone().unwrap()), leaf("="), leaf("1")]);
                            s2.branch(body, d.as_deref())
                        })?;
                        let mut k = one(gv);
                        k.extend(inner);
                        s.emit(node("if", k));
                        Ok(())
                    }
                    None => {
                        if let Some(f) = &f2 {
                            s.emit_all(vec![leaf(f.clone()), leaf("="), leaf("1")]);
                        }
                        s.branch(body, d.as_deref())
                    }
                }
            })?;
            chain.push((c, stm));
        }
        if let Some(f) = flag {
            for (c, stm) in chain {
                let mut k = vec![leaf("!"), leaf(f.clone())];
                if let Some(c) = c {
                    k.push(leaf("&&"));
                    k.extend(one(c));
                }
                k.extend(stm);
                self.emit(node("if", k));
            }
        } else {
            let mut first = true;
            for (c, stm) in chain {
                match c {
                    Some(c) => {
                        let mut k = one(c);
                        k.extend(stm);
                        self.emit(node(if first { "if" } else { "else if" }, k));
                    }
                    None => {
                        if first {
                            self.emit_all(stm);
                        } else {
                            self.emit(node("else", stm));
                        }
                        break;
                    }
                }
                first = false;
            }
        }
        Ok(dest.map(|d| vec![leaf(d)]))
    }

    fn lp(&mut self, label: rustc_middle::middle::region::Scope, body: ExprId, t: Ty<'tcx>) -> Res<Option<Vec<Node>>> {
        let dest = if self.p.ty.is_zst(t) || t.is_never() { None } else { Some(self.decl_temp(t, None)?) };
        self.scopes.push(Scope { drops: vec![], lp: Some((label, dest.clone())), is_loop: true, end: None, next: None });
        let outer = self.loop_label.replace(label);
        let b = self.nested(|s| s.stmt_expr(body));
        self.loop_label = outer;
        let sc = self.scopes.pop().unwrap();
        let mut k = vec![leaf("1")];
        k.extend(b?);
        if let Some(n) = &sc.next {
            k.push(node(format!("{}:", n), vec![]));
        }
        self.emit(node("while", k));
        if let Some(l) = sc.end {
            self.emit(node(format!("{}:", l), vec![]));
        }
        Ok(dest.map(|d| vec![leaf(d)]))
    }

    // 'a: { ... break 'a v; ... }: the block's breaks go to a label after it
    fn labeled_block(&mut self, label: rustc_middle::middle::region::Scope, b: BlockId, t: Ty<'tcx>) -> Res<Option<Vec<Node>>> {
        let dest = if self.p.ty.is_zst(t) || t.is_never() { None } else { Some(self.decl_temp(t, None)?) };
        self.scopes.push(Scope { drops: vec![], lp: Some((label, dest.clone())), is_loop: false, end: None, next: None });
        // the code after a break in it runs only sometimes: moves there are conditional
        self.depth += 1;
        let r = self.block(b, dest.as_deref());
        self.depth -= 1;
        let sc = self.scopes.pop().unwrap();
        r?;
        if let Some(l) = sc.end {
            self.emit(node(format!("{}:", l), vec![]));
        }
        Ok(dest.map(|d| vec![leaf(d)]))
    }

    // where a break or continue goes: its scope's depth, its value's temp, and
    // the label to goto when C's break does not reach it (an outer loop, a block)
    fn loop_target(&mut self, label: rustc_middle::middle::region::Scope) -> Res<(Option<String>, usize, Option<String>)> {
        for i in (0..self.scopes.len()).rev() {
            let (l, d) = match &self.scopes[i].lp {
                Some((l, d)) => (*l, d.clone()),
                None => continue,
            };
            if l != label {
                continue;
            }
            if self.scopes[i].is_loop && Some(label) == self.loop_label {
                return Ok((d, i, None));
            }
            if self.scopes[i].end.is_none() {
                let e = self.fresh("end");
                self.scopes[i].end = Some(e);
            }
            return Ok((d, i, self.scopes[i].end.clone()));
        }
        Err("a break to no loop or block".into())
    }

    fn drops_above(&mut self, depth: usize) -> Res<Vec<Node>> {
        let ds: Vec<Drop1<'tcx>> = self.scopes[depth..]
            .iter()
            .flat_map(|s| s.drops.iter().map(|d| Drop1 { name: d.name.clone(), ty: d.ty, flag: d.flag.clone(), gone: d.gone }))
            .collect();
        self.drop_stmts(&ds)
    }
}

fn strip_scope(thir: &Thir<'_>, mut e: ExprId) -> ExprId {
    while let ExprKind::Scope { value, .. } = thir[e].kind {
        e = value;
    }
    e
}

fn binop_word(op: BinOp) -> Option<&'static str> {
    Some(match op {
        BinOp::Add | BinOp::AddUnchecked => "+",
        BinOp::Sub | BinOp::SubUnchecked => "-",
        BinOp::Mul | BinOp::MulUnchecked => "*",
        BinOp::Div => "/",
        BinOp::Rem => "%",
        BinOp::BitXor => "^",
        BinOp::BitAnd => "&",
        BinOp::BitOr => "|",
        BinOp::Shl | BinOp::ShlUnchecked => "<<",
        BinOp::Shr | BinOp::ShrUnchecked => ">>",
        BinOp::Eq => "==",
        BinOp::Ne => "!=",
        BinOp::Lt => "<",
        BinOp::Le => "<=",
        BinOp::Gt => ">",
        BinOp::Ge => ">=",
        _ => return None,
    })
}

// an expression's kind by name: only the Debug's first word is written (a
// writer that stops at the first other char), as its fields would show
// HirIds, and a stored body's are not this session's (store.rs)
fn expr_kind_name(k: &ExprKind<'_>) -> String {
    struct W(String);
    impl std::fmt::Write for W {
        fn write_str(&mut self, s: &str) -> std::fmt::Result {
            for c in s.chars() {
                if !c.is_alphanumeric() {
                    return Err(std::fmt::Error);
                }
                self.0.push(c);
            }
            Ok(())
        }
    }
    let mut w = W(String::new());
    let _ = std::fmt::write(&mut w, format_args!("{:?}", k));
    w.0
}

impl Node {
    pub fn content_str(&self) -> String {
        self.text()
    }
}


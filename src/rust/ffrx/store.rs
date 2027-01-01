// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// store.rs: a crate's THIR, kept for the crates after it (design 1.4 step
// 2). THIR never leaves rustc's session of its crate (only MIR goes into
// .rmeta), so ffrx, compiling a library as rustc does, also writes the THIR
// of each of its function and closure bodies, generic ones too, to
// <crate>-<stable crate id>.thir in FFRX_STORE_DIR; the program's session
// reads them back from the folders of FFRX_STORES (':' between them) and
// lowers them as its own bodies.
//
// The format is ffrx's own, read only by the same ffrx: rustc's encodings of
// its types (Ty, generic arguments, constants, allocations: rustc_middle's
// TyEncoder) with every definition as its DefPathHash, a key both sessions
// agree on; the THIR's own structs and enums written field by field here. A
// span becomes the Location it stands for (file, line, column, as a panic
// prints it), numbered in a table; the reader's span holds the number. A
// HirId's owner (a LocalDefId of the stored crate, meaningless in another
// session) becomes a stand-in LocalDefId from the top of the index range:
// THIR uses it as a key only. User type annotations, fake reads and THIR's
// attributes are left out (lowering does not read them); a body with inline
// asm is listed with the reason instead of its tree.
//
//   "FFRXTHR2", the bodies (each: its THIR, root, temporaries' scopes, and
//   the borrows rustc promotes, promoteds()), the allocations, then the tables: locations,
//   allocation offsets, the index (DefPathHash, body offset or reason),
//   closures' captures; last the tables' offset (8 bytes, little endian),
//   and rustc's end bytes (FileEncoder's).

use rustc_data_structures::fx::{FxHashMap, FxIndexSet};
use rustc_hir as hir;
use rustc_hir::def::DefKind;
use rustc_hir::def_id::{CrateNum, DefId, DefIndex, DefPathHash, LocalDefId, StableCrateId};
use rustc_hir::{HirId, ItemLocalId, OwnerId};
use rustc_index::{Idx, IndexVec};
use rustc_middle::middle::region;
use rustc_middle::mir::interpret::{self, AllocDecodingState, AllocId};
use rustc_middle::mir::{AssignOp, BinOp, BorrowKind, UnOp};
use rustc_middle::thir::*;
use rustc_middle::ty::adjustment::PointerCoercion;
use rustc_middle::ty::codec::{TyDecoder, TyEncoder};
use rustc_middle::ty::{self, CanonicalUserType, Ty, TyCtxt, UpvarArgs};
use rustc_serialize::opaque::{FileEncoder, MemDecoder};
use rustc_serialize::{Decodable, Decoder, Encodable, Encoder};
use rustc_span::{AttrId, BlobDecoder, BytePos, ByteSymbol, ErrorGuaranteed, ExpnId, Span, SpanDecoder, SpanEncoder, Symbol, SyntaxContext, DUMMY_SP};
use std::cell::RefCell;
use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::rc::Rc;
use std::sync::Arc;

const MAGIC: &[u8; 8] = b"FFRXTHR3";

pub type Loc = (String, u32, u32);

// a closure's captured variable, as lowering wants it
#[derive(Clone)]
pub struct Cap {
    pub var: HirId,    // the root variable
    pub whole: bool,   // the whole variable, not a part of it
    pub by_ref: bool,  // captured by reference
    pub name: String,  // its field's name
    pub proj: Vec<Proj>, // the place from the variable: derefs and fields
}

// a step of a captured place (a capture has no other kind)
#[derive(Clone, PartialEq)]
pub enum Proj {
    Deref,
    Field(u32, u32), // the field, the variant
}

// a captured place's steps
pub fn projs(p: &rustc_middle::hir::place::Place<'_>) -> Vec<Proj> {
    use rustc_middle::hir::place::ProjectionKind as K;
    p.projections
        .iter()
        .map(|x| match x.kind {
            K::Deref => Proj::Deref,
            K::Field(f, v) => Proj::Field(f.as_u32(), v.as_u32()),
            _ => Proj::Field(u32::MAX, u32::MAX),
        })
        .collect()
}

// ---- the writer

pub struct Enc<'tcx> {
    tcx: TyCtxt<'tcx>,
    out: FileEncoder<'static>,
    tys: FxHashMap<Ty<'tcx>, usize>,
    preds: FxHashMap<ty::PredicateKind<'tcx>, usize>,
    allocs: FxIndexSet<AllocId>,
    locs: FxIndexSet<Loc>,
    unsupported: Option<&'static str>,
}

macro_rules! emit_fwd {
    ($($m:ident($t:ty);)*) => { $(fn $m(&mut self, v: $t) { self.out.$m(v) })* };
}

impl<'tcx> Encoder for Enc<'tcx> {
    emit_fwd! {
        emit_usize(usize); emit_u128(u128); emit_u64(u64); emit_u32(u32); emit_u16(u16); emit_u8(u8);
        emit_isize(isize); emit_i128(i128); emit_i64(i64); emit_i32(i32); emit_i16(i16);
        emit_raw_bytes(&[u8]);
    }
}

impl<'tcx> SpanEncoder for Enc<'tcx> {
    fn encode_span(&mut self, span: Span) {
        if span.is_dummy() {
            return self.emit_u32(0);
        }
        let l = crate::lower::span_loc(self.tcx, span);
        let (i, _) = self.locs.insert_full(l);
        self.emit_u32(i as u32 + 1);
    }
    fn encode_symbol(&mut self, s: Symbol) {
        self.emit_str(s.as_str())
    }
    fn encode_byte_symbol(&mut self, s: ByteSymbol) {
        self.emit_byte_str(s.as_byte_str())
    }
    fn encode_expn_id(&mut self, _: ExpnId) {
        panic!("ffrx store: an ExpnId to write")
    }
    fn encode_syntax_context(&mut self, _: SyntaxContext) {
        panic!("ffrx store: a SyntaxContext to write")
    }
    fn encode_crate_num(&mut self, c: CrateNum) {
        self.tcx.stable_crate_id(c).encode(self)
    }
    fn encode_def_index(&mut self, _: DefIndex) {
        panic!("ffrx store: a DefIndex to write")
    }
    fn encode_def_id(&mut self, d: DefId) {
        self.tcx.def_path_hash(d).encode(self)
    }
}

impl<'tcx> TyEncoder<'tcx> for Enc<'tcx> {
    const CLEAR_CROSS_CRATE: bool = true;
    fn position(&self) -> usize {
        self.out.position()
    }
    fn type_shorthands(&mut self) -> &mut FxHashMap<Ty<'tcx>, usize> {
        &mut self.tys
    }
    fn predicate_shorthands(&mut self) -> &mut FxHashMap<ty::PredicateKind<'tcx>, usize> {
        &mut self.preds
    }
    fn encode_alloc_id(&mut self, a: &AllocId) {
        let (i, _) = self.allocs.insert_full(*a);
        i.encode(self);
    }
}

// a local body's temporary scopes, by ExprId (rustc's temporary_scope of
// each expression's temp_scope_id)
// a body's borrows that rustc's MIR promotes to a static (promote_consts:
// &3, &["a"], &None, &CONST, &mut []), which THIR keeps as a borrow of a
// temporary: each borrow's expression and its constant. A promoted body's
// span is its borrow's (promote_candidate), so a Borrow of that span and
// type is it (two of one span and type, from a macro: paired in order).
// Worked out here when the function has no generics; else the promoted
// itself, which the instance works out (a generic function's MIR, its
// promoteds too, is in its crate's metadata)
// (None: rustc promotes it, but which promoted it is ffrx can't tell, and
// lowering stops there)
pub type Promos<'tcx> = HashMap<ExprId, Option<rustc_middle::mir::Const<'tcx>>>;

pub fn promoteds<'tcx>(tcx: TyCtxt<'tcx>, def: LocalDefId, thir: &Thir<'tcx>) -> Vec<(ExprId, Option<rustc_middle::mir::Const<'tcx>>)> {
    use rustc_middle::mir;
    let d = def.to_def_id();
    if !matches!(tcx.def_kind(d), DefKind::Fn | DefKind::AssocFn | DefKind::Closure) {
        return vec![];
    }
    let proms = tcx.promoted_mir(def);
    if proms.is_empty() {
        return vec![];
    }
    let env = ty::TypingEnv::fully_monomorphized();
    // the key: the borrow's span and type, and the span of what it borrows:
    // in the promoted, the statement that makes the borrowed temporary (the
    // operand's own span: format_args! gives its borrows one span, the
    // macro's, but each argument keeps its own)
    type Key<'tcx> = (Span, Ty<'tcx>, Option<Span>);
    let mut cands: HashMap<Key<'tcx>, Vec<(mir::Promoted, Ty<'tcx>)>> = HashMap::new();
    for (p, b) in proms.iter_enumerated() {
        let t = b.local_decls[mir::RETURN_PLACE].ty;
        let made = (|| {
            let last = b.basic_blocks.iter().flat_map(|bb| bb.statements.iter()).rev().find_map(|st| match &st.kind {
                mir::StatementKind::Assign(a) if a.0.local == mir::RETURN_PLACE => Some(a.1.clone()),
                _ => None,
            })?;
            let mir::Rvalue::Ref(_, _, pl) = last else { return None };
            // (a statement, or a call's terminator: &size_of::<T>())
            b.basic_blocks.iter().find_map(|bb| {
                bb.statements.iter().find_map(|st| match &st.kind {
                    mir::StatementKind::Assign(a) if a.0.local == pl.local && a.0.projection.is_empty() => Some(st.source_info.span),
                    _ => None,
                }).or_else(|| match &bb.terminator().kind {
                    mir::TerminatorKind::Call { destination, .. } if destination.local == pl.local && destination.projection.is_empty() => Some(bb.terminator().source_info.span),
                    _ => None,
                })
            })
        })();
        cands.entry((b.span, tcx.erase_and_anonymize_regions(t), made)).or_default().push((p, t));
    }
    // (the operand's span: through scopes, as MIR building's as_temp sees it)
    let inner = |mut a: ExprId| loop {
        match thir[a].kind {
            ExprKind::Scope { value, .. } => a = value,
            _ => return thir[a].span,
        }
    };
    // (a borrow of a variable's place, &self.a, &x[i], makes no temporary,
    // and rustc promotes only a temporary's)
    let of_var = |mut a: ExprId| loop {
        match thir[a].kind {
            ExprKind::Scope { value, .. } => a = value,
            ExprKind::Field { lhs, .. } | ExprKind::Deref { arg: lhs } | ExprKind::Index { lhs, .. } => a = lhs,
            ExprKind::VarRef { .. } | ExprKind::UpvarRef { .. } => return true,
            _ => return false,
        }
    };
    let mut borrows: HashMap<Key<'tcx>, Vec<ExprId>> = HashMap::new();
    let mut loose: HashMap<(Span, Ty<'tcx>), Vec<ExprId>> = HashMap::new();
    let wide: std::collections::HashSet<(Span, Ty<'tcx>)> = cands.keys().map(|k| (k.0, k.1)).collect();
    for (x, e) in thir.exprs.iter_enumerated() {
        if let ExprKind::Borrow { arg, .. } = e.kind {
            let w = (e.span, tcx.erase_and_anonymize_regions(e.ty));
            if !wide.contains(&w) || of_var(arg) {
                continue;
            }
            let k = (w.0, w.1, Some(inner(arg)));
            if cands.contains_key(&k) {
                borrows.entry(k).or_default().push(x);
            } else {
                loose.entry(w).or_default().push(x);
            }
        }
    }
    // (a closure's own: its parent's and its kind, signature and captures)
    let args = match tcx.type_of(d).instantiate_identity().skip_normalization().kind() {
        ty::Closure(_, a) | ty::CoroutineClosure(_, a) | ty::Coroutine(_, a) if tcx.is_closure_like(d) => *a,
        _ => ty::GenericArgs::identity_for_item(tcx, d),
    };
    let args = tcx.erase_and_anonymize_regions(args);
    // (generic: a parameter in them, its own or its parent's)
    let generic = {
        use rustc_middle::ty::TypeVisitableExt;
        args.has_param()
    };
    let mut out = Vec::new();
    let skip = |mut a: ExprId| loop {
        match thir[a].kind {
            ExprKind::Scope { value, .. } => a = value,
            _ => return a,
        }
    };
    // a borrow its key does not tell (no promoted's operand has its span, or
    // a key with more than one): a stop, unless no promoted could be it
    let open: std::collections::HashSet<(Span, Ty<'tcx>)> = cands.iter().filter(|(k, _)| !borrows.contains_key(*k)).map(|(k, _)| (k.0, k.1)).collect();
    for (w, xs) in &loose {
        if open.contains(w) {
            if std::env::var("FFRX_PROMO_DEBUG").is_ok() {
                let ks: Vec<_> = cands.keys().filter(|k| (k.0, k.1) == *w && !borrows.contains_key(*k)).map(|k| k.2).collect();
                eprintln!("ffrx: loose borrows in {:?} at {:?}: {:?}; open promoteds' operands {:?}", d, w.0, xs.iter().map(|x| match thir[*x].kind {
                    ExprKind::Borrow { arg, .. } => (inner(arg), format!("{:?}", thir[skip(arg)].kind).chars().take(60).collect::<String>()),
                    _ => (w.0, String::new()),
                }).collect::<Vec<_>>(), ks);
            }
            for x in xs {
                out.push((*x, None));
            }
        }
    }
    // (a reborrow &*&[..] has its borrow's span and type, a coercion's: it
    // is left out, the inner borrow is the promoted, and &*'s address is the
    // promoted's either way)
    for (k, xs) in borrows {
        let xs: Vec<ExprId> = xs.iter().copied().filter(|x| {
            let ExprKind::Borrow { arg, .. } = thir[*x].kind else { return true };
            let ExprKind::Deref { arg: y } = thir[skip(arg)].kind else { return true };
            !xs.contains(&skip(y))
        }).collect();
        let ps = &cands[&k];
        if xs.len() != 1 || ps.len() != 1 {
            if std::env::var("FFRX_PROMO_DEBUG").is_ok() {
                eprintln!("ffrx: {} borrows and {} promoteds of one key in {:?}: {:?}", xs.len(), ps.len(), d, xs.iter().map(|x| match thir[*x].kind {
                    ExprKind::Borrow { arg, .. } => format!("{:?}", thir[arg].kind).chars().take(80).collect::<String>(),
                    _ => String::new(),
                }).collect::<Vec<_>>());
            }
            for x in xs {
                out.push((x, None));
            }
            continue;
        }
        for (x, (p, t)) in xs.iter().zip(ps.iter()) {
            let uv = mir::UnevaluatedConst { def: d, args, promoted: Some(*p) };
            let c = mir::Const::Unevaluated(uv, *t);
            // (a generic one too: most promoteds use no parameter, &NotFound
            // in ignore_notfound::<T>; one that does is worked out by the
            // instance, from the MIR in the crate's metadata)
            let env = if generic { ty::TypingEnv::post_analysis(tcx, d) } else { env };
            let c = {
                match c.eval(tcx, env, thir[*x].span) {
                    Ok(v) => mir::Const::Val(v, *t),
                    Err(_) => {
                        // (lowering says so, by the promoted's MIR it lacks)
                        if std::env::var("FFRX_PROMO_DEBUG").is_ok() {
                            eprintln!("ffrx: the promoted {:?} of {:?} does not work out", p, d);
                        }
                        c
                    }
                }
            };
            out.push((*x, Some(c)));
        }
    }
    out.sort_by_key(|(x, _)| x.as_u32());
    out
}

pub fn temp_scopes<'tcx>(tcx: TyCtxt<'tcx>, def: LocalDefId, thir: &Thir<'tcx>) -> Vec<Option<region::Scope>> {
    let tree = tcx.region_scope_tree(def);
    thir.exprs.iter().map(|x| tree.temporary_scope(x.temp_scope_id).temp_lifetime).collect()
}

pub fn store_name(tcx: TyCtxt<'_>, c: CrateNum) -> String {
    format!("{}-{:016x}.thir", tcx.crate_name(c), tcx.stable_crate_id(c).as_u64())
}

// the crate's bodies into FFRX_STORE_DIR; returns the file's path
pub fn write_crate(tcx: TyCtxt<'_>, dir: &Path) -> Result<PathBuf, String> {
    let path = dir.join(store_name(tcx, rustc_span::def_id::LOCAL_CRATE));
    let out = FileEncoder::new(&path).map_err(|e| format!("cannot write {}: {}", path.display(), e))?;
    let mut e = Enc {
        tcx,
        out,
        tys: FxHashMap::default(),
        preds: FxHashMap::default(),
        allocs: FxIndexSet::default(),
        locs: FxIndexSet::default(),
        unsupported: None,
    };
    e.emit_raw_bytes(MAGIC);
    let mut index: Vec<(DefPathHash, Result<u64, String>)> = Vec::new();
    let mut caps: Vec<(DefPathHash, Vec<Cap>)> = Vec::new();
    for def in tcx.hir_body_owners() {
        let d = def.to_def_id();
        if !matches!(tcx.def_kind(d), DefKind::Fn | DefKind::AssocFn | DefKind::Closure) {
            continue;
        }
        let h = tcx.def_path_hash(d);
        if tcx.is_closure_like(d) {
            let c = tcx
                .closure_captures(def)
                .iter()
                .map(|c| Cap {
                    var: c.get_root_variable(),
                    whole: c.place.projections.is_empty(),
                    by_ref: c.is_by_ref(),
                    name: c.to_string(tcx),
                    proj: projs(&c.place),
                })
                .collect();
            caps.push((h, c));
        }
        let Some((thir, root)) = crate::thir_of(tcx, def) else {
            index.push((h, Err("no THIR".into())));
            continue;
        };
        let pos = e.out.position() as u64;
        e.unsupported = None;
        thir.e(&mut e);
        root.e(&mut e);
        // each expression's temporary scope (rustc's region tree is the
        // local crate's only): where a temporary made for it is dropped
        for t in temp_scopes(tcx, def, &thir) {
            t.e(&mut e);
        }
        let ps = promoteds(tcx, def, &thir);
        e.emit_usize(ps.len());
        for (x, c) in &ps {
            x.e(&mut e);
            e.emit_bool(c.is_some());
            if let Some(c) = c {
                c.encode(&mut e);
            }
        }
        index.push((h, match e.unsupported {
            None => Ok(pos),
            Some(r) => Err(r.to_string()),
        }));
    }
    // the allocations, and those they point to
    let mut offs: Vec<u64> = Vec::new();
    let mut i = 0;
    while i < e.allocs.len() {
        let a = e.allocs[i];
        offs.push(e.out.position() as u64);
        interpret::specialized_encode_alloc_id(&mut e, tcx, a);
        i += 1;
    }
    let tables = e.out.position() as u64;
    let locs: Vec<Loc> = std::mem::take(&mut e.locs).into_iter().collect();
    e.emit_usize(locs.len());
    for (f, l, c) in &locs {
        e.emit_str(f);
        e.emit_u32(*l);
        e.emit_u32(*c);
    }
    e.emit_usize(offs.len());
    for o in &offs {
        e.emit_u64(*o);
    }
    e.emit_usize(index.len());
    for (h, r) in &index {
        h.encode(&mut e);
        match r {
            Ok(p) => {
                e.emit_u8(0);
                e.emit_u64(*p);
            }
            Err(why) => {
                e.emit_u8(1);
                e.emit_str(why);
            }
        }
    }
    e.emit_usize(caps.len());
    for (h, l) in &caps {
        h.encode(&mut e);
        e.emit_usize(l.len());
        for c in l {
            c.var.e(&mut e);
            e.emit_bool(c.whole);
            e.emit_bool(c.by_ref);
            e.emit_str(&c.name);
            e.emit_usize(c.proj.len());
            for p in &c.proj {
                match p {
                    Proj::Deref => e.emit_u8(0),
                    Proj::Field(f, v) => {
                        e.emit_u8(1);
                        e.emit_u32(*f);
                        e.emit_u32(*v);
                    }
                }
            }
        }
    }
    e.emit_raw_bytes(&tables.to_le_bytes());
    e.out.finish().map_err(|(p, err)| format!("cannot write {}: {}", p.display(), err))?;
    Ok(path)
}

// ---- the reader

pub struct Dec<'a, 'tcx> {
    tcx: TyCtxt<'tcx>,
    opaque: MemDecoder<'a>,
    st: &'a Store<'tcx>,
}

rustc_middle::implement_ty_decoder!(Dec<'a, 'tcx>);

impl<'a, 'tcx> rustc_type_ir::InternerDecoder for Dec<'a, 'tcx> {
    type Interner = TyCtxt<'tcx>;
    fn interner(&self) -> TyCtxt<'tcx> {
        self.tcx
    }
}

impl<'a, 'tcx> BlobDecoder for Dec<'a, 'tcx> {
    fn decode_symbol(&mut self) -> Symbol {
        Symbol::intern(self.read_str())
    }
    fn decode_byte_symbol(&mut self) -> ByteSymbol {
        ByteSymbol::intern(self.read_byte_str())
    }
    fn decode_def_index(&mut self) -> DefIndex {
        panic!("ffrx store: a DefIndex to read")
    }
}

impl<'a, 'tcx> SpanDecoder for Dec<'a, 'tcx> {
    fn decode_span(&mut self) -> Span {
        let k = self.read_u32();
        if k == 0 { DUMMY_SP } else { Span::new(BytePos(k), BytePos(k), SyntaxContext::root(), None) }
    }
    fn decode_expn_id(&mut self) -> ExpnId {
        panic!("ffrx store: an ExpnId to read")
    }
    fn decode_syntax_context(&mut self) -> SyntaxContext {
        panic!("ffrx store: a SyntaxContext to read")
    }
    fn decode_crate_num(&mut self) -> CrateNum {
        let s = StableCrateId::decode(self);
        self.tcx.stable_crate_id_to_crate_num(s)
    }
    fn decode_def_id(&mut self) -> DefId {
        let h = DefPathHash::decode(self);
        self.tcx.def_path_hash_to_def_id(h).unwrap_or_else(|| panic!("ffrx store: no definition of {:?} here", h))
    }
    fn decode_attr_id(&mut self) -> AttrId {
        panic!("ffrx store: an AttrId to read")
    }
}

impl<'a, 'tcx> TyDecoder<'tcx> for Dec<'a, 'tcx> {
    const CLEAR_CROSS_CRATE: bool = true;
    fn cached_ty_for_shorthand<F>(&mut self, pos: usize, f: F) -> Ty<'tcx>
    where
        F: FnOnce(&mut Self) -> Ty<'tcx>,
    {
        let hit = self.st.tys.borrow().get(&pos).copied();
        if let Some(t) = hit {
            return t;
        }
        let t = f(self);
        self.st.tys.borrow_mut().insert(pos, t);
        t
    }
    fn with_position<F, R>(&mut self, pos: usize, f: F) -> R
    where
        F: FnOnce(&mut Self) -> R,
    {
        let new = self.opaque.split_at(pos);
        let old = std::mem::replace(&mut self.opaque, new);
        let r = f(self);
        self.opaque = old;
        r
    }
    fn decode_alloc_id(&mut self) -> AllocId {
        let st = self.st;
        st.allocs.new_decoding_session().decode_alloc_id(self)
    }
}

pub struct Store<'tcx> {
    data: Vec<u8>,
    locs: Rc<Vec<Loc>>,
    allocs: AllocDecodingState,
    index: HashMap<DefPathHash, Result<usize, String>>,
    caps: HashMap<DefPathHash, usize>,
    tys: RefCell<FxHashMap<usize, Ty<'tcx>>>,
}

impl<'tcx> Store<'tcx> {
    fn load(path: &Path) -> Result<Self, String> {
        let data = std::fs::read(path).map_err(|e| format!("cannot read {}: {}", path.display(), e))?;
        // FileEncoder's finish ends the file with rustc's end bytes
        let n = MemDecoder::new(&data, 0).map(|d| d.len()).unwrap_or(0);
        if n < 16 || &data[..8] != MAGIC {
            return Err(format!("{}: not an ffrx THIR store", path.display()));
        }
        let t = u64::from_le_bytes(data[n - 8..n].try_into().unwrap()) as usize;
        let mut d = MemDecoder::new(&data, t).map_err(|_| format!("{}: a broken store", path.display()))?;
        let mut locs = Vec::new();
        for _ in 0..d.read_usize() {
            let f = d.read_str().to_string();
            locs.push((f, d.read_u32(), d.read_u32()));
        }
        let mut offs = Vec::new();
        for _ in 0..d.read_usize() {
            offs.push(d.read_u64());
        }
        let mut index = HashMap::new();
        for _ in 0..d.read_usize() {
            let h = DefPathHash::decode(&mut d);
            let r = match d.read_u8() {
                0 => Ok(d.read_u64() as usize),
                _ => Err(d.read_str().to_string()),
            };
            index.insert(h, r);
        }
        let mut caps = HashMap::new();
        for _ in 0..d.read_usize() {
            let h = DefPathHash::decode(&mut d);
            caps.insert(h, d.position());
            // skip them: read when asked
            for _ in 0..d.read_usize() {
                let _ = DefPathHash::decode(&mut d);
                d.read_u32();
                d.read_u8();
                d.read_u8();
                d.read_str();
                for _ in 0..d.read_usize() {
                    if d.read_u8() != 0 {
                        d.read_u32();
                        d.read_u32();
                    }
                }
            }
        }
        Ok(Store {
            data,
            locs: Rc::new(locs),
            allocs: AllocDecodingState::new(offs),
            index,
            caps,
            tys: RefCell::new(FxHashMap::default()),
        })
    }

    fn dec<'a>(&'a self, tcx: TyCtxt<'tcx>, pos: usize) -> Dec<'a, 'tcx> {
        Dec { tcx, opaque: MemDecoder::new(&self.data, pos).unwrap(), st: self }
    }
}

// the stores of the crates a program uses, each read when first needed
pub struct Stores<'tcx> {
    tcx: TyCtxt<'tcx>,
    dirs: Vec<PathBuf>,
    crates: HashMap<CrateNum, Rc<Store<'tcx>>>,
}

impl<'tcx> Stores<'tcx> {
    pub fn new(tcx: TyCtxt<'tcx>) -> Self {
        let dirs = std::env::var("FFRX_STORES")
            .map(|s| s.split(':').filter(|p| !p.is_empty()).map(PathBuf::from).collect())
            .unwrap_or_default();
        Stores { tcx, dirs, crates: HashMap::new() }
    }

    fn store(&mut self, c: CrateNum) -> Result<Rc<Store<'tcx>>, String> {
        if let Some(s) = self.crates.get(&c) {
            return Ok(s.clone());
        }
        let name = store_name(self.tcx, c);
        let path = self
            .dirs
            .iter()
            .map(|d| d.join(&name))
            .find(|p| p.exists())
            .ok_or_else(|| format!("no THIR store {} of the crate {} (FFRX_STORES)", name, self.tcx.crate_name(c)))?;
        let s = Rc::new(Store::load(&path)?);
        self.crates.insert(c, s.clone());
        Ok(s)
    }

    // a body of another crate: its THIR, its root expression, its spans'
    // Locations (a span's lo is its number in them, from 1)
    pub fn body(&mut self, d: DefId) -> Result<(Thir<'tcx>, ExprId, Rc<Vec<Loc>>, Vec<Option<region::Scope>>, Promos<'tcx>), String> {
        let st = self.store(d.krate)?;
        let h = self.tcx.def_path_hash(d);
        let pos = match st.index.get(&h) {
            Some(Ok(p)) => *p,
            Some(Err(why)) => return Err(format!("not yet: a stored body with {}", why)),
            None => return Err("no stored body".into()),
        };
        let mut dec = st.dec(self.tcx, pos);
        let thir = Thir::d(&mut dec);
        let root = ExprId::d(&mut dec);
        let temps = (0..thir.exprs.len()).map(|_| S::d(&mut dec)).collect();
        let mut ps = HashMap::new();
        for _ in 0..dec.read_usize() {
            let x = ExprId::d(&mut dec);
            let c = if bool::decode(&mut dec) { Some(rustc_middle::mir::Const::decode(&mut dec)) } else { None };
            ps.insert(x, c);
        }
        Ok((thir, root, st.locs.clone(), temps, ps))
    }

    pub fn captures(&mut self, d: DefId) -> Result<Vec<Cap>, String> {
        let st = self.store(d.krate)?;
        let h = self.tcx.def_path_hash(d);
        let pos = *st.caps.get(&h).ok_or("no stored captures")?;
        let mut dec = st.dec(self.tcx, pos);
        let mut v = Vec::new();
        for _ in 0..dec.read_usize() {
            let var = HirId::d(&mut dec);
            let whole = dec.read_bool();
            let by_ref = dec.read_bool();
            let name = dec.read_str().to_string();
            let mut proj = Vec::new();
            for _ in 0..dec.read_usize() {
                proj.push(match dec.read_u8() {
                    0 => Proj::Deref,
                    _ => {
                        let f = dec.read_u32();
                        Proj::Field(f, dec.read_u32())
                    }
                });
            }
            v.push(Cap { var, whole, by_ref, name, proj });
        }
        Ok(v)
    }
}

// a stand-in LocalDefId for an owner in another crate
thread_local! {
    static FAKES: RefCell<HashMap<DefPathHash, LocalDefId>> = RefCell::new(HashMap::new());
}

fn fake(h: DefPathHash) -> LocalDefId {
    FAKES.with(|m| {
        let mut m = m.borrow_mut();
        let n = m.len() as u32;
        *m.entry(h).or_insert_with(|| LocalDefId { local_def_index: DefIndex::from_u32(0xFFFF_FE00 - n) })
    })
}

// ---- THIR, field by field

pub trait S<'tcx>: Sized {
    fn e(&self, s: &mut Enc<'tcx>);
    fn d(d: &mut Dec<'_, 'tcx>) -> Self;
}

// rustc's own encodings
macro_rules! leaf {
    ($l:lifetime; $($t:ty),* $(,)?) => { $(
        impl<$l> S<$l> for $t {
            fn e(&self, s: &mut Enc<$l>) { Encodable::encode(self, s) }
            fn d(d: &mut Dec<'_, $l>) -> Self { Decodable::decode(d) }
        }
    )* };
}

leaf!('tcx;
    Ty<'tcx>, ty::GenericArgsRef<'tcx>, ty::AdtDef<'tcx>, ty::Const<'tcx>, ty::Value<'tcx>, ty::ValTree<'tcx>,
    ty::ScalarInt, ty::ParamConst, ty::FnSig<'tcx>, bool, Span, Symbol, DefId, AllocId, region::Scope,
    BinOp, UnOp, BorrowKind, PointerCoercion, hir::Lit, hir::Mutability, hir::BindingMode,
    hir::RangeEnd, hir::ImplicitSelfKind, hir::Movability, hir::Pinnedness,
);

macro_rules! idx {
    ($l:lifetime; $($t:ty),* $(,)?) => { $(
        impl<$l> S<$l> for $t {
            fn e(&self, s: &mut Enc<$l>) { s.emit_u32(self.as_u32()) }
            fn d(d: &mut Dec<'_, $l>) -> Self { <$t>::from_u32(d.read_u32()) }
        }
    )* };
}

idx!('tcx; ExprId, ArmId, BlockId, StmtId, ParamId, rustc_abi::FieldIdx, rustc_abi::VariantIdx, ItemLocalId);

macro_rules! opt {
    ($l:lifetime; $($t:ty),* $(,)?) => { $(
        impl<$l> S<$l> for Option<$t> {
            fn e(&self, s: &mut Enc<$l>) {
                match self { None => s.emit_u8(0), Some(x) => { s.emit_u8(1); x.e(s) } }
            }
            fn d(d: &mut Dec<'_, $l>) -> Self {
                match d.read_u8() { 0 => None, _ => Some(S::d(d)) }
            }
        }
    )* };
}

opt!('tcx; region::Scope, ExprId, BlockId, Box<Pat<'tcx>>, Span, HirId, hir::ImplicitSelfKind, hir::Movability);

macro_rules! boxed {
    ($l:lifetime; $($t:ty),* $(,)?) => { $(
        impl<$l> S<$l> for Box<$t> {
            fn e(&self, s: &mut Enc<$l>) { (**self).e(s) }
            fn d(d: &mut Dec<'_, $l>) -> Self { Box::new(S::d(d)) }
        }
    )* };
}

boxed!('tcx; Pat<'tcx>, AdtExpr<'tcx>, ClosureExpr<'tcx>, LoopMatchMatchData);

impl<'tcx, T: S<'tcx>> S<'tcx> for Box<[T]> {
    fn e(&self, s: &mut Enc<'tcx>) {
        s.emit_usize(self.len());
        for x in self.iter() {
            x.e(s);
        }
    }
    fn d(d: &mut Dec<'_, 'tcx>) -> Self {
        let n = d.read_usize();
        (0..n).map(|_| T::d(d)).collect()
    }
}

impl<'tcx, T: S<'tcx>> S<'tcx> for Vec<T> {
    fn e(&self, s: &mut Enc<'tcx>) {
        s.emit_usize(self.len());
        for x in self.iter() {
            x.e(s);
        }
    }
    fn d(d: &mut Dec<'_, 'tcx>) -> Self {
        let n = d.read_usize();
        (0..n).map(|_| T::d(d)).collect()
    }
}

impl<'tcx, T: S<'tcx>> S<'tcx> for Arc<T> {
    fn e(&self, s: &mut Enc<'tcx>) {
        (**self).e(s)
    }
    fn d(d: &mut Dec<'_, 'tcx>) -> Self {
        Arc::new(T::d(d))
    }
}

impl<'tcx, I: Idx, T: S<'tcx>> S<'tcx> for IndexVec<I, T> {
    fn e(&self, s: &mut Enc<'tcx>) {
        s.emit_usize(self.len());
        for x in self.iter() {
            x.e(s);
        }
    }
    fn d(d: &mut Dec<'_, 'tcx>) -> Self {
        let n = d.read_usize();
        IndexVec::from_raw((0..n).map(|_| T::d(d)).collect())
    }
}

impl<'tcx> S<'tcx> for LocalDefId {
    fn e(&self, s: &mut Enc<'tcx>) {
        s.tcx.def_path_hash(self.to_def_id()).encode(s)
    }
    fn d(d: &mut Dec<'_, 'tcx>) -> Self {
        fake(DefPathHash::decode(d))
    }
}

impl<'tcx> S<'tcx> for HirId {
    fn e(&self, s: &mut Enc<'tcx>) {
        self.owner.def_id.e(s);
        self.local_id.e(s);
    }
    fn d(d: &mut Dec<'_, 'tcx>) -> Self {
        let owner = OwnerId { def_id: LocalDefId::d(d) };
        HirId { owner, local_id: ItemLocalId::d(d) }
    }
}

impl<'tcx> S<'tcx> for LocalVarId {
    fn e(&self, s: &mut Enc<'tcx>) {
        self.0.e(s)
    }
    fn d(d: &mut Dec<'_, 'tcx>) -> Self {
        LocalVarId(HirId::d(d))
    }
}

// left out: user type annotations, a pattern's extra (its ascriptions)
impl<'tcx> S<'tcx> for Option<Box<CanonicalUserType<'tcx>>> {
    fn e(&self, _: &mut Enc<'tcx>) {}
    fn d(_: &mut Dec<'_, 'tcx>) -> Self {
        None
    }
}

impl<'tcx> S<'tcx> for Option<Box<PatExtra<'tcx>>> {
    fn e(&self, _: &mut Enc<'tcx>) {}
    fn d(_: &mut Dec<'_, 'tcx>) -> Self {
        None
    }
}

// inline asm: asm! with register operands only (zmij's compiler barriers,
// asm!("/*{0}*/", inout(reg) p)); lower.rs takes those whose template is
// only comments. Others (consts, syms, labels, global or naked asm): not
// stored
impl<'tcx> S<'tcx> for Box<InlineAsmExpr<'tcx>> {
    fn e(&self, s: &mut Enc<'tcx>) {
        let regs = self.operands.iter().all(|o| matches!(o, InlineAsmOperand::In { .. } | InlineAsmOperand::Out { .. } | InlineAsmOperand::InOut { .. } | InlineAsmOperand::SplitInOut { .. }));
        if !matches!(self.asm_macro, rustc_ast::AsmMacro::Asm) || !regs {
            s.unsupported = Some("inline asm");
            return;
        }
        self.template.to_vec().encode(s);
        self.options.encode(s);
        s.emit_usize(self.operands.len());
        for o in self.operands.iter() {
            match o {
                InlineAsmOperand::In { reg, expr } => {
                    s.emit_u8(0);
                    reg.encode(s);
                    expr.e(s);
                }
                InlineAsmOperand::Out { reg, late, expr } => {
                    s.emit_u8(1);
                    reg.encode(s);
                    late.e(s);
                    expr.e(s);
                }
                InlineAsmOperand::InOut { reg, late, expr } => {
                    s.emit_u8(2);
                    reg.encode(s);
                    late.e(s);
                    expr.e(s);
                }
                InlineAsmOperand::SplitInOut { reg, late, in_expr, out_expr } => {
                    s.emit_u8(3);
                    reg.encode(s);
                    late.e(s);
                    in_expr.e(s);
                    out_expr.e(s);
                }
                _ => unreachable!(),
            }
        }
    }
    fn d(d: &mut Dec<'_, 'tcx>) -> Self {
        let template: Vec<rustc_ast::InlineAsmTemplatePiece> = Decodable::decode(d);
        let options: rustc_ast::InlineAsmOptions = Decodable::decode(d);
        let n = d.read_usize();
        let mut operands = Vec::with_capacity(n);
        for _ in 0..n {
            let o = match d.read_u8() {
                0 => InlineAsmOperand::In { reg: Decodable::decode(d), expr: S::d(d) },
                1 => InlineAsmOperand::Out { reg: Decodable::decode(d), late: S::d(d), expr: S::d(d) },
                2 => InlineAsmOperand::InOut { reg: Decodable::decode(d), late: S::d(d), expr: S::d(d) },
                _ => InlineAsmOperand::SplitInOut { reg: Decodable::decode(d), late: S::d(d), in_expr: S::d(d), out_expr: S::d(d) },
            };
            operands.push(o);
        }
        let tcx = d.tcx;
        Box::new(InlineAsmExpr { asm_macro: rustc_ast::AsmMacro::Asm, template: tcx.arena.alloc_from_iter(template), operands: operands.into_boxed_slice(), options, line_spans: &[] })
    }
}

impl<'tcx> S<'tcx> for ErrorGuaranteed {
    fn e(&self, _: &mut Enc<'tcx>) {
        panic!("ffrx store: an error in a body")
    }
    fn d(_: &mut Dec<'_, 'tcx>) -> Self {
        unreachable!("ffrx store: an error in a body")
    }
}

impl<'tcx> S<'tcx> for ClosureExpr<'tcx> {
    fn e(&self, s: &mut Enc<'tcx>) {
        self.closure_id.e(s);
        self.args.e(s);
        self.upvars.e(s);
        self.movability.e(s);
    }
    fn d(d: &mut Dec<'_, 'tcx>) -> Self {
        ClosureExpr {
            closure_id: S::d(d),
            args: S::d(d),
            upvars: S::d(d),
            movability: S::d(d),
            fake_reads: Vec::new(),
        }
    }
}

impl<'tcx> S<'tcx> for Thir<'tcx> {
    fn e(&self, s: &mut Enc<'tcx>) {
        self.body_type.e(s);
        self.arms.e(s);
        self.blocks.e(s);
        self.exprs.e(s);
        self.stmts.e(s);
        self.params.e(s);
    }
    fn d(d: &mut Dec<'_, 'tcx>) -> Self {
        let mut t = Thir::new(BodyTy::d(d));
        t.arms = S::d(d);
        t.blocks = S::d(d);
        t.exprs = S::d(d);
        t.stmts = S::d(d);
        t.params = S::d(d);
        t
    }
}

macro_rules! prod {
    ($l:lifetime; $t:ty; $p:path { $($f:ident),* $(,)? }) => {
        impl<$l> S<$l> for $t {
            fn e(&self, s: &mut Enc<$l>) { $(self.$f.e(s);)* }
            fn d(d: &mut Dec<'_, $l>) -> Self { $p { $($f: S::d(d)),* } }
        }
    };
}

prod!('tcx; Param<'tcx>; Param { pat, ty, ty_span, self_kind, hir_id });
prod!('tcx; Block; Block { targeted_by_break, region_scope, span, stmts, expr, safety_mode });
prod!('tcx; AdtExpr<'tcx>; AdtExpr { adt_def, variant_index, args, user_ty, fields, base });
prod!('tcx; Stmt<'tcx>; Stmt { kind });
prod!('tcx; Expr<'tcx>; Expr { kind, ty, temp_scope_id, span });
prod!('tcx; FieldExpr; FieldExpr { name, expr });
prod!('tcx; FruInfo<'tcx>; FruInfo { base, field_types });
prod!('tcx; Arm<'tcx>; Arm { pattern, guard, body, hir_id, scope, span });
prod!('tcx; LoopMatchMatchData; LoopMatchMatchData { scrutinee, arms, span });
prod!('tcx; FieldPat<'tcx>; FieldPat { field, pattern });
prod!('tcx; Pat<'tcx>; Pat { ty, span, extra, kind });
prod!('tcx; PatRange<'tcx>; PatRange { lo, hi, end, ty });

macro_rules! dd {
    ($d:ident, $x:tt) => {
        S::d($d)
    };
}

macro_rules! sum {
    ($l:lifetime; $t:ty; $($tag:literal $v:ident $({ $($f:ident),* })? $(( $($g:ident),* ))?;)*) => {
        impl<$l> S<$l> for $t {
            #[allow(unused_variables)]
            fn e(&self, s: &mut Enc<$l>) {
                match self {
                    $(Self::$v $({ $($f),* })? $(( $($g),* ))? => {
                        s.emit_u8($tag);
                        $($($f.e(s);)*)?
                        $($($g.e(s);)*)?
                    })*
                }
            }
            fn d(d: &mut Dec<'_, $l>) -> Self {
                match d.read_u8() {
                    $($tag => Self::$v $({ $($f: S::d(d)),* })? $(( $(dd!(d, $g)),* ))?,)*
                    t => panic!("ffrx store: {} with the tag {}", stringify!($t), t),
                }
            }
        }
    };
}

sum!('tcx; BodyTy<'tcx>; 0 Const(t); 1 Fn(f); 2 GlobalAsm(t););
sum!('tcx; StmtKind<'tcx>;
    0 Expr { scope, expr };
    1 Let { remainder_scope, init_scope, pattern, initializer, else_block, hir_id, span };
);
sum!('tcx; BlockSafety; 0 Safe; 1 BuiltinUnsafe; 2 ExplicitUnsafe(h););
sum!('tcx; AdtExprBase<'tcx>; 0 None; 1 Base(f); 2 DefaultFields(t););
sum!('tcx; UpvarArgs<'tcx>; 0 Closure(a); 1 Coroutine(a); 2 CoroutineClosure(a););
sum!('tcx; DerefPatBorrowMode; 0 Borrow(m); 1 Box;);
sum!('tcx; PatRangeBoundary<'tcx>; 0 Finite(v); 1 NegInfinity; 2 PosInfinity;);
sum!('tcx; LogicalOp; 0 And; 1 Or;);
// its TryDesugar's HirId as every HirId here
sum!('tcx; hir::MatchSource; 0 Normal; 1 Postfix; 2 ForLoopDesugar; 3 TryDesugar(h); 4 AwaitDesugar; 5 FormatArgs;);
sum!('tcx; AssignOp;
    0 AddAssign; 1 SubAssign; 2 MulAssign; 3 DivAssign; 4 RemAssign; 5 BitXorAssign; 6 BitAndAssign;
    7 BitOrAssign; 8 ShlAssign; 9 ShrAssign;
);
sum!('tcx; PatKind<'tcx>;
    0 Missing;
    1 Wild;
    2 Binding { name, mode, var, ty, subpattern, is_primary, is_shorthand };
    3 Variant { adt_def, args, variant_index, subpatterns };
    4 Leaf { subpatterns };
    5 Deref { pin, subpattern };
    6 DerefPattern { subpattern, borrow };
    7 Constant { value };
    8 Range(r);
    9 Slice { prefix, slice, suffix };
    10 Array { prefix, slice, suffix };
    11 Or { pats };
    12 Guard { subpattern, condition };
    13 Never;
    14 Error(e);
);
sum!('tcx; ExprKind<'tcx>;
    0 Scope { region_scope, hir_id, value };
    1 If { if_then_scope, cond, then, else_opt };
    2 Call { ty, fun, args, from_hir_call, fn_span };
    3 ByUse { expr, span };
    4 Deref { arg };
    5 Binary { op, lhs, rhs };
    6 LogicalOp { op, lhs, rhs };
    7 Unary { op, arg };
    8 Cast { source };
    9 Use { source };
    10 NeverToAny { source };
    11 PointerCoercion { cast, source, is_from_as_cast };
    12 Loop { body };
    13 LoopMatch { state, region_scope, match_data };
    14 Let { expr, pat };
    15 Match { scrutinee, arms, match_source };
    16 Block { block };
    17 Assign { lhs, rhs };
    18 AssignOp { op, lhs, rhs };
    19 Field { lhs, variant_index, name };
    20 Index { lhs, index };
    21 VarRef { id };
    22 UpvarRef { closure_def_id, var_hir_id };
    23 Borrow { borrow_kind, arg };
    24 RawBorrow { mutability, arg };
    25 Break { label, value };
    26 Continue { label };
    27 ConstContinue { label, value };
    28 Return { value };
    29 Become { value };
    30 ConstBlock { did, args };
    31 Repeat { value, count };
    32 Array { fields };
    33 Tuple { fields };
    34 Adt(a);
    35 PlaceTypeAscription { source, user_ty, user_ty_span };
    36 ValueTypeAscription { source, user_ty, user_ty_span };
    37 PlaceUnwrapUnsafeBinder { source };
    38 ValueUnwrapUnsafeBinder { source };
    39 WrapUnsafeBinder { source };
    40 Closure(c);
    41 Literal { lit, neg };
    42 NonHirLiteral { lit, user_ty };
    43 ZstLiteral { user_ty };
    44 NamedConst { def_id, args, user_ty };
    45 ConstParam { param, def_id };
    46 StaticRef { alloc_id, ty, def_id };
    47 InlineAsm(a);
    48 ThreadLocalRef(d);
    49 Yield { value };
    50 Reborrow { source, mutability, target };
);

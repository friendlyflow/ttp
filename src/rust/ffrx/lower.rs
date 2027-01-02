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

use crate::tree::{fit_name, leaf, node, text_leaf, Node};
use crate::types::{int_word, lit_u, path_args_str, path_str, rust_abi, show, EnumRepr, Res, Types};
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
use std::rc::Rc;

#[path = "consts.rs"]
mod consts;

pub fn program(tcx: TyCtxt<'_>, shared: Option<&str>, include: Option<&str>) -> Result<Vec<u8>, String> {
    let mut reserved: HashSet<String> = HashSet::new();
    if let Some(f) = shared {
        let text = std::fs::read_to_string(f).map_err(|e| format!("cannot read {}: {}", f, e))?;
        // its definitions down to the instructions (depth 3): not their
        // encodings' fields
        // a register's definition names it and its other names (x10 a0:)
        let mut regs: Option<usize> = None;
        // the top groups the page has (shared:'s targets, x86_64 gnu:), and
        // those with their registers: a page cut short (written while ffrx
        // read it: make -j3's race) stops ffrx, not half its names
        let mut groups: HashSet<String> = HashSet::new();
        let mut group = String::new();
        let mut with_regs: HashSet<String> = HashSet::new();
        // a slice's definition (value[7:0]:, imm[31:12]:): its name is
        // reserved, the data under it (range:, F-39) is not a definition
        let mut slice: Option<usize> = None;
        for l in text.lines() {
            let t = l.trim_start();
            let depth = (l.len() - t.len()) / 2;
            if depth <= 1 && let Some(n) = t.strip_suffix(':') {
                group = n.to_string();
                groups.insert(group.clone());
            }
            if regs.is_some_and(|d| depth <= d) {
                regs = None;
            }
            if slice.is_some_and(|d| depth <= d) {
                slice = None;
            }
            if t == "registers:" {
                regs = Some(depth);
                with_regs.insert(group.clone());
            }
            if let Some(n) = t.strip_suffix(':') {
                if regs.is_some_and(|d| depth == d + 1) {
                    for w in n.split(' ') {
                        reserved.insert(w.to_string());
                    }
                }
                if depth <= 3 && slice.is_none() {
                    reserved.insert(n.to_string());
                }
                if n.ends_with(']') && n.contains('[') {
                    slice = Some(depth);
                }
            }
        }
        // (a page written in blocks, read half way, mostly ends inside a line)
        if !text.ends_with('\n') {
            return Err(format!("the shared page {} is cut short: its last line has no end (was it still being written?)", f));
        }
        let x86 = tcx.sess.target.llvm_target.starts_with("x86_64");
        for g in ["shared", "riscv64", "x86_64", "aarch64", "arm"].into_iter().chain(x86.then_some("x86_64 gnu")) {
            if !groups.contains(g) || (g != "shared" && g != "x86_64 gnu" && !with_regs.contains(g)) {
                return Err(format!("the shared page {} is cut short: no {}{} (was it still being written?)", f, g, if groups.contains(g) { "'s registers" } else { "" }));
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
    // the included library's index (its text): a name it has only primed
    // (pause', which a word of the shared page took) is called so
    if let Ok(f) = std::env::var("FFRX_INDEX") {
        let text = std::fs::read_to_string(&f).map_err(|e| format!("cannot read {}: {}", f, e))?;
        let names: HashSet<&str> = text
            .lines()
            .filter(|l| l.starts_with("    ") && !l.starts_with("     ") && l.ends_with(':'))
            .map(|l| &l[4..l.len() - 1])
            .collect();
        for n in &names {
            if let Some(b) = n.strip_suffix('\'') {
                if !names.contains(b) {
                    p.primed.insert(b.to_string());
                }
            }
        }
        p.index = Some(names.iter().map(|n| n.trim_end_matches('\'').to_string()).collect());
    }
    // the names of the crate's foreign functions (glibc's): no local takes one
    for def in tcx.hir_crate_items(()).definitions() {
        let d = def.to_def_id();
        if tcx.is_foreign_item(d) {
            p.ty.reserved.insert(p.link_name(d));
        }
    }
    // and the other crates' (std's gettid, a local of its syscall! too)
    for c in code_crates(tcx) {
        for m in tcx.foreign_modules(c).values() {
            for &d in &m.foreign_items {
                if matches!(tcx.def_kind(d), DefKind::Fn | DefKind::Static { .. }) {
                    p.ty.reserved.insert(p.link_name(d));
                }
            }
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
        if attrs.flags.intersects(CodegenFnAttrFlags::NO_MANGLE | CodegenFnAttrFlags::RUSTC_STD_INTERNAL_SYMBOL) || attrs.symbol_name.is_some() || entry {
            let i = Instance::mono(tcx, d);
            p.want(i)?;
        }
    }
    p.init_array_fns()?;
    // compiler_builtins' __rust_enable_lse, which aarch64's std calls from
    // its .init_array (RUST_LSE_INIT) to turn on its LSE atomics: our
    // compiler_builtins has none (the C layer's atomics), so it does nothing
    let declared = |n: &str| code_crates(tcx).into_iter().any(|c| tcx.foreign_modules(c).values().any(|m| m.foreign_items.iter().any(|&d| tcx.item_name(d).as_str() == n)));
    if declared("__rust_enable_lse") && crate_sym(tcx, "__rust_enable_lse").is_none() {
        p.funcs.push(node("__rust_enable_lse:", vec![leaf("void"), leaf("return")]));
    }
    // the #[panic_handler] of another crate (std's begin_panic_handler,
    // rust_begin_unwind): core's panic_impl calls it
    if let Some(d) = tcx.lang_items().get(rustc_hir::attrs::lang_items::LangItem::PanicImpl) && !d.is_local() && !tcx.is_foreign_item(d) {
        p.want(Instance::mono(tcx, d))?;
    }
    // the allocator shim (rustc's codegen makes it): the two functions alloc
    // calls that no item defines
    if tcx.allocator_kind(()).is_some() {
        // alloc calls it (fn __rust_no_alloc_shim_is_unstable_v2()): it returns
        let n = rustc_ast::expand::allocator::NO_ALLOC_SHIM_IS_UNSTABLE;
        p.funcs.push(node(format!("{}:", n), vec![leaf("void"), leaf("return")]));
        // __rust_alloc_error_handler(size, align) -> !: alloc's default
        // __rdl_alloc_error_handler (no #[alloc_error_handler] in the program)
        // (std has its own: #[alloc_error_handler] rust_oom's)
        let own = crate_sym(tcx, "__rust_alloc_error_handler");
        let rdl = if own.is_some() { None } else { crate_sym(tcx, "__rdl_alloc_error_handler") };
        if let Some(d) = own {
            p.want(Instance::mono(tcx, d))?;
        }
        if let Some(d) = rdl {
            let f = p.want(Instance::mono(tcx, d))?;
            let u = p.ty.run(tcx.types.usize)?;
            p.funcs.push(node(
                "__rust_alloc_error_handler:",
                vec![
                    leaf("void"),
                    node("size:", u.clone()),
                    node("align:", u),
                    node(f, vec![leaf("size"), leaf("align")]),
                    leaf("return"),
                ],
            ));
        }
    }
    // std's allocator (no #[global_allocator]): the four functions alloc
    // calls, each std's __rdl_ one (size and align as usize: an Alignment's
    // bytes read as a usize)
    if tcx.allocator_kind(()) == Some(rustc_ast::expand::allocator::AllocatorKind::Default) {
        let u = p.ty.run(tcx.types.usize)?;
        // align's type: alloc's declaration of __rust_alloc, its second param
        let ra = code_crates(tcx).into_iter().flat_map(|c| tcx.foreign_modules(c).values().flat_map(|m| m.foreign_items.iter().copied()).collect::<Vec<_>>()).find(|&d| tcx.item_name(d).as_str() == "__rust_alloc").ok_or("alloc declares no __rust_alloc")?;
        let at = tcx.normalize_erasing_late_bound_regions(p.ty.env, tcx.fn_sig(ra).instantiate_identity().skip_normalization()).inputs()[1];
        let al = p.ty.run(at)?;
        let ptr = vec![leaf("u8"), leaf("* pointer")];
        let as_u = |n: &str| node(":", vec![node(":", vec![node("cast", vec![u[0].clone(), leaf("* pointer")]), node(":", vec![leaf(n), leaf("& address")])]), leaf("* pointer")]);
        for (name, params, ret) in [
            ("__rust_alloc", vec!["size", "align"], true),
            ("__rust_dealloc", vec!["ptr", "size", "align"], false),
            ("__rust_realloc", vec!["ptr", "old_size", "align", "new_size"], true),
            ("__rust_alloc_zeroed", vec!["size", "align"], true),
        ] {
            let rn = name.replace("__rust_", "__rdl_");
            let d = crate_sym(tcx, &rn).ok_or_else(|| format!("std has no {}", rn))?;
            let f = p.want(Instance::mono(tcx, d))?;
            let mut k = if ret { ptr.clone() } else { vec![leaf("void")] };
            for q in &params {
                k.push(node(format!("{}:", q), match *q { "ptr" => ptr.clone(), "align" => al.clone(), _ => u.clone() }));
            }
            let call = node(f, params.iter().map(|q| if *q == "align" { as_u(q) } else { leaf(*q) }).collect());
            if ret {
                k.push(node("return", vec![call]));
            } else {
                k.push(call);
                k.push(leaf("return"));
            }
            p.funcs.push(node(format!("{}:", name), k));
        }
    }
    // a program with std's main (fn main, no #![no_main]): rustc's C main,
    // which calls std's lang_start with the main, argc, argv and sigpipe
    if let Some((d, rustc_session::config::EntryFnType::Main { sigpipe })) = tcx.entry_fn(()) {
        let start = tcx.require_lang_item(rustc_hir::attrs::lang_items::LangItem::Start, rustc_span::DUMMY_SP);
        let ret = tcx.normalize_erasing_late_bound_regions(p.ty.env, tcx.fn_sig(d).instantiate_identity().skip_normalization().output());
        let si = Instance::try_resolve(tcx, p.ty.env, start, tcx.mk_args(&[ret.into()])).map_err(|_| "resolve".to_string())?.ok_or("no lang_start")?;
        let sn = p.want(si)?;
        let mi = Instance::resolve_for_fn_ptr(tcx, p.ty.env, d, ty::GenericArgs::empty()).ok_or("main")?;
        let mn = p.want(mi)?;
        let isz = p.ty.run(tcx.types.isize)?;
        p.funcs.push(node(
            "main:",
            vec![
                leaf("i32"),
                node("argc:", vec![leaf("i32")]),
                node("argv:", vec![leaf("u8"), leaf("* pointer"), leaf("* pointer")]),
                node(
                    "return",
                    vec![node(
                        ":",
                        vec![
                            node("cast", vec![leaf("i32")]),
                            node(
                                sn,
                                vec![
                                    node(":", vec![leaf(mn), leaf("& address")]),
                                    node(":", vec![node("cast", isz), leaf("argc")]),
                                    leaf("argv"),
                                    leaf(sigpipe.to_string()),
                                ],
                            ),
                        ],
                    )],
                ),
            ],
        ));
    }
    // FFRX_STUBS=1 (a development tool, never a check's): a function ffrx
    // cannot lower yet becomes a stub, which says so on stderr and aborts;
    // the stubs and their causes go to FFRX_OUT's .stubs
    let stubs_on = std::env::var("FFRX_STUBS").is_ok_and(|v| v == "1");
    let out = std::env::var("FFRX_OUT").unwrap_or_else(|_| "out.ff.txt".into());
    // a program with stubs says so in its name (rg.stubs.ff.txt)
    if stubs_on && !std::path::Path::new(&out).file_name().is_some_and(|f| f.to_string_lossy().contains(".stubs.")) {
        return Err(format!("FFRX_STUBS=1 and FFRX_OUT {}: a tree with stubs is named NAME.stubs.ff.txt", out));
    }
    let mut stubs: Vec<(String, String)> = Vec::new();
    // FFRX_STUBS_KEEP=a;b (with FFRX_STUBS=1, to cut a smallest tree): every
    // function whose name holds none of them is a stub too, main kept
    let keep: Option<Vec<String>> = std::env::var("FFRX_STUBS_KEEP").ok().filter(|_| stubs_on).map(|v| v.split(';').map(String::from).collect());
    while let Some(i) = p.queue.pop_front() {
        if let Some(k) = &keep {
            let name = p.inst_name(i)?;
            // (one with no body of its own, a constructor or a shim: as it is)
            if name != "main" && !k.iter().any(|x| name.contains(x.as_str())) && let Ok(f) = p.stub_function(i, &name) {
                p.funcs.push(nest_body(f));
                continue;
            }
        }
        match p.function(i) {
            Ok(f) => p.funcs.push(nest_body(f)),
            Err(e) if stubs_on => {
                let name = p.inst_name(i)?;
                let why = e.strip_prefix(&format!("{}: ", name)).unwrap_or(&e).to_string();
                let f = p.stub_function(i, &name).map_err(|e2| format!("{} (and its stub: {})", e, e2))?;
                p.funcs.push(nest_body(f));
                stubs.push((name, why));
            }
            Err(e) => return Err(e),
        }
    }
    if stubs_on {
        // the foreign functions the program calls that glibc in ff has not
        // (libgcc's unwinder, which std's backtrace calls): stubs too
        let defined: HashSet<String> = p.funcs.iter().map(|f| f.content_str().trim_end_matches(':').to_string()).collect();
        for d in std::mem::take(&mut p.foreign_used) {
            let n = p.link_name(d);
            // (a primed name, syscall', as the index has it primed)
            if defined.contains(&n) || p.index.as_ref().is_none_or(|x| x.contains(n.trim_end_matches('\''))) {
                continue;
            }
            // a C variadic one: no stub (ttpc names it)
            let Some(f) = p.foreign_stub(d, &n)? else { continue };
            p.funcs.push(f);
            stubs.push((n, "foreign: a function glibc in ff has not".to_string()));
        }
        let list = format!("{}.stubs", out);
        let text = stub_list(&stubs);
        std::fs::write(&list, text).map_err(|e| format!("cannot write {}: {}", list, e))?;
        eprintln!("ffrx: {} stubs (FFRX_STUBS=1), listed in {}", stubs.len(), list);
    }
    // the vtable structs that types name and no vtable defined
    loop {
        let named = std::mem::take(&mut *p.ty.vt_named.borrow_mut());
        if named.is_empty() {
            break;
        }
        for d in named {
            let n = p.ty.vtable_struct_name(d);
            if !p.vtstructs.contains(&n) {
                p.vtable_struct(d)?;
            }
        }
        // (vtable_struct_name of what is defined: names it again)
        p.ty.vt_named.borrow_mut().retain(|&d| !p.vtstructs.contains(&p.ty.vtable_struct_name_quiet(d)));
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
    if p.ty.pair_used.get() {
        // arm's u128 pair, before the types that hold one
        top.push(crate::pair::struct_def());
    }
    top.extend(std::mem::take(&mut p.ty.defs));
    top.extend(std::mem::take(&mut p.globals));
    top.extend(std::mem::take(&mut p.ty.fns));
    for n in &p.asm_used {
        top.extend(crate::pair::parse(x86_asm(n)?));
    }
    top.extend(std::mem::take(&mut p.funcs));
    top.extend(crate::pair::helpers(&p.ty.pair_helpers.borrow())?);
    for n in top.iter_mut() {
        crate::tree::wrap_values(n);
    }
    // the forms checked before the tree is written (check.rs)
    crate::check::check_tree(&mut top)?;
    let mut out = Vec::new();
    crate::tree::write_txt(&top, &mut out);
    Ok(out)
}

// a stub's cause, to count them by: the words of a "not yet" up to the
// first that names a type, a path or a number (uppercase, a digit, or one
// of <>:&*[](){}"; a lifetime's ' comes with a &), the intrinsics' and
// operators' names kept
fn stub_cause(why: &str) -> String {
    let w = match why.find("not yet: ") {
        Some(k) => &why[k..],
        None => why,
    };
    let mut out: Vec<&str> = Vec::new();
    for (k, word) in w.split(' ').enumerate() {
        let names = word.chars().next().is_some_and(|c| c.is_ascii_uppercase() || c.is_ascii_digit())
            || word.chars().any(|c| "<>:&*[](){}\"".contains(c));
        // "not yet:" itself
        if k > 1 && names {
            break;
        }
        out.push(word);
        if out.len() >= 12 {
            break;
        }
    }
    out.join(" ")
}

// the .stubs list: the count of each cause, most first, then each stub
fn stub_list(stubs: &[(String, String)]) -> String {
    let mut by: HashMap<String, usize> = HashMap::new();
    for (_, why) in stubs {
        *by.entry(stub_cause(why)).or_insert(0) += 1;
    }
    let mut causes: Vec<(String, usize)> = by.into_iter().collect();
    causes.sort_by(|a, b| b.1.cmp(&a.1).then(a.0.cmp(&b.0)));
    let mut t = format!("# ffrx stubs: {} functions, {} causes\n# count, cause\n", stubs.len(), causes.len());
    for (c, n) in &causes {
        t.push_str(&format!("{:6} {}\n", n, c));
    }
    t.push_str("# function, then its cause\n");
    for (name, why) in stubs {
        t.push_str(&format!("{}\n\t{}\n", name, why));
    }
    t
}

// the session's crates whose code a program can reach: not one loaded for
// its macros only (encoding_rs's rustversion, a proc macro: its metadata has
// no def_kind of its items, rustc's bug on asking)
pub fn code_crates(tcx: TyCtxt<'_>) -> Vec<rustc_hir::def_id::CrateNum> {
    tcx.crates(()).iter().copied().filter(|&c| !matches!(tcx.crate_dep_kind(c), rustc_crate_store::CrateDepKind::MacrosOnly)).collect()
}

// a function another crate exports under its own name (std's __rdl_alloc,
// a #[rustc_std_internal_symbol])
fn crate_sym(tcx: TyCtxt<'_>, name: &str) -> Option<DefId> {
    code_crates(tcx).into_iter().flat_map(|c| tcx.exported_non_generic_symbols(c).iter()).find_map(|(s, _)| match s {
        rustc_middle::middle::exported_symbols::ExportedSymbol::NonGeneric(d) if tcx.item_name(*d).as_str() == name => Some(*d),
        _ => None,
    })
}

// the Location a span stands for: the file, line and column a panic prints
pub fn span_loc(tcx: TyCtxt<'_>, span: Span) -> (String, u32, u32) {
    let topmost = span.ctxt().outer_expn().expansion_cause().unwrap_or(span);
    let c = tcx.sess.source_map().lookup_char_pos(topmost.lo());
    let file = c.file.name.display(RemapPathScopeComponents::MACRO).to_string_lossy().to_string();
    (file, c.line as u32, c.col_display as u32 + 1)
}

// a function of more than 255 children: its statements past the first 200
// in blocks (: of statements), each the last statement of the one before,
// so each sees the locals before it. Not layers: ttpc runs no statement of
// a function's layer past the first (ttpc fault F-29)
fn nest_body(f: Node) -> Node {
    if f.kids.len() <= 255 {
        return f;
    }
    // a cut between statements, at or before k: not next to an operator of
    // the C layer's infix forms (a = b, i ++, x += y: siblings)
    fn cut(v: &[Node], k: usize) -> usize {
        const OPS: &[&str] = &[
            "=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>=", "++", "--", "==", "!=", "<", ">", "<=", ">=",
            "&&", "||", "+", "-", "*", "/", "%", "&", "|", "^", "<<", ">>", "!", "* pointer", "& address",
        ];
        let op = |n: &Node| n.kids.is_empty() && OPS.contains(&n.content_str().as_str());
        let mut k = k;
        while k > 1 && (op(&v[k]) || op(&v[k - 1])) {
            k -= 1;
        }
        k
    }
    fn nested(v: &[Node]) -> Vec<Node> {
        if v.len() <= 254 {
            return v.to_vec();
        }
        let c = cut(v, 253);
        let mut k = v[..c].to_vec();
        let rest = nested(&v[c..]);
        k.push(node(":", rest));
        k
    }
    let c = cut(&f.kids, 200);
    let mut kids = f.kids[..c].to_vec();
    kids.push(node(":", nested(&f.kids[c..])));
    node(f.content_str(), kids)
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
    allocs: HashMap<rustc_middle::mir::interpret::AllocId, consts::AllocG<'tcx>>, // q7: the allocations' globals
    alloc_n: HashMap<String, usize>,
    lits: HashMap<(String, Vec<u8>), String>, // lit_global's, by function and bytes
    statics: HashMap<DefId, consts::AllocG<'tcx>>,
    aliases: HashSet<String>,
    // the functions other crates export under their own names (std's
    // __rdl_alloc, panic_abort's __rust_start_panic), by that name
    upstream: Option<HashMap<String, DefId>>,
    // the library's names that its translation primed (glibc's pause', as
    // x86_64's and riscv64's instruction pause): from its index (FFRX_INDEX)
    primed: HashSet<String>,
    index: Option<HashSet<String>>, // the library's names (FFRX_INDEX)
    foreign_used: Vec<DefId>,       // the foreign functions called (FFRX_STUBS)
    foreign_seen: HashSet<DefId>,
    weak_decl: HashSet<String>, // the weak declarations of names the library has not
    asm_used: std::collections::BTreeSet<&'static str>, // x86_asm's functions called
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
            allocs: HashMap::new(),
            alloc_n: HashMap::new(),
            lits: HashMap::new(),
            statics: HashMap::new(),
            aliases: HashSet::new(),
            upstream: None,
            primed: HashSet::new(),
            index: None,
            foreign_used: Vec::new(),
            foreign_seen: HashSet::new(),
            weak_decl: HashSet::new(),
            asm_used: std::collections::BTreeSet::new(),
        }
    }

    fn link_name(&self, d: DefId) -> String {
        let a = self.tcx.codegen_fn_attrs(d);
        let n = match a.symbol_name {
            Some(s) => s.to_string(),
            None => self.tcx.item_name(d).to_string(),
        };
        if self.primed.contains(&n) { format!("{}'", n) } else { n }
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
        if attrs.flags.intersects(CodegenFnAttrFlags::NO_MANGLE | CodegenFnAttrFlags::RUSTC_STD_INTERNAL_SYMBOL) || attrs.symbol_name.is_some() {
            return Ok(self.link_name(d));
        }
        if tcx.is_closure_like(d) {
            let ct = Ty::new_closure(tcx, d, i.args);
            let n = self.ty.aggregate(ct)?;
            return Ok(fit_name(&format!("{} body", n)));
        }
        // a tuple struct's constructor as a function (.map(StateID)): not
        // the struct's own name
        if matches!(tcx.def_kind(d), DefKind::Ctor(..)) {
            return Ok(fit_name(&format!("{} constructor", path_args_str(tcx, d, i.args))));
        }
        Ok(fit_name(&path_args_str(tcx, d, i.args)))
    }

    // an instance that the program calls or takes the address of
    pub fn want(&mut self, i: Instance<'tcx>) -> Res<String> {
        let d = i.def_id();
        // core's ptr::drop_in_place::<T> only calls the drop_glue lang item:
        // for a T with glue, the glue itself, which has its name (two
        // functions of one name: ttpc took the later, which called itself)
        if matches!(i.def, InstanceKind::Item(_)) && self.tcx.is_diagnostic_item(rustc_span::Symbol::intern("ptr_drop_in_place"), d) {
            let t = i.args.type_at(0);
            if self.ty.needs_drop(t) {
                return self.glue(t);
            }
        }
        // a foreign function another crate defines (std's extern "Rust"
        // __rust_start_panic, panic_abort's): that crate's
        if self.tcx.is_foreign_item(d) && matches!(self.tcx.def_kind(d), DefKind::Fn) {
            if self.upstream.is_none() {
                let tcx = self.tcx;
                let mut m = HashMap::new();
                for c in code_crates(tcx) {
                    for (s, _) in tcx.exported_non_generic_symbols(c) {
                        if let rustc_middle::middle::exported_symbols::ExportedSymbol::NonGeneric(u) = s
                            && matches!(tcx.def_kind(*u), DefKind::Fn | DefKind::AssocFn)
                            && !tcx.is_foreign_item(*u)
                            && (tcx.codegen_fn_attrs(*u).flags.intersects(CodegenFnAttrFlags::NO_MANGLE | CodegenFnAttrFlags::RUSTC_STD_INTERNAL_SYMBOL)
                                || tcx.codegen_fn_attrs(*u).symbol_name.is_some())
                        {
                            m.insert(self.link_name(*u), *u);
                        }
                    }
                }
                self.upstream = Some(m);
            }
            if let Some(&u) = self.upstream.as_ref().unwrap().get(&self.link_name(d)) {
                return self.want(Instance::mono(self.tcx, u));
            }
            if self.foreign_seen.insert(d) {
                self.foreign_used.push(d);
            }
        }
        let n = self.inst_name(i)?;
        if matches!(i.def, InstanceKind::Item(_)) && !self.tcx.is_foreign_item(d) && self.wanted.insert(i) {
            self.queue.push_back(i);
        }
        if matches!(i.def, InstanceKind::Shim(ty::ShimKind::ClosureOnce { .. })) && self.wanted.insert(i) {
            self.closure_once_fn(i, &n)?;
        }
        Ok(n)
    }

    // FnOnce::call_once of an Fn or FnMut closure of no captures, as a
    // function (a closure made a fn pointer, LocalKey's const): its args
    // as the fn pointer's, the closure's body with a dangling self
    fn closure_once_fn(&mut self, i: Instance<'tcx>, name: &str) -> Res<()> {
        let tcx = self.tcx;
        let ct = i.args.type_at(0);
        let ty::Closure(cd, cargs) = ct.kind() else { return Err(format!("not yet: ClosureOnce of {}", show(ct))) };
        if !self.ty.is_zst(ct) {
            return Err(format!("not yet: a fn pointer of the closure {}, which captures", show(ct)));
        }
        let sig = tcx.normalize_erasing_late_bound_regions(self.ty.env, cargs.as_closure().sig());
        let ins: Vec<Ty<'tcx>> = match sig.inputs().first().map(|t| t.kind()) {
            Some(ty::Tuple(ts)) => ts.iter().collect(),
            _ => sig.inputs().to_vec(),
        };
        let body = self.want(Instance::new_raw(*cd, cargs))?;
        let mut kids = self.ty.ret_run_abi(sig.output(), true)?;
        let mut call = vec![node(":", vec![node("cast", vec![leaf("void"), leaf("* pointer")]), leaf("1")])];
        for (n, a) in ins.iter().enumerate() {
            if self.ty.is_zst(*a) {
                continue;
            }
            kids.push(node(format!("arg {}:", n), self.ty.arg_run(*a, true)?));
            call.push(leaf(format!("arg {}", n)));
        }
        let sret = self.ty.sret(sig.output(), true)?;
        if sret {
            kids.push(node("result at:", self.ty.ptr_run(sig.output())?));
            call.push(leaf("result at"));
        }
        if sret || self.ty.is_zst(sig.output()) {
            kids.push(node(body, call));
            kids.push(leaf("return"));
        } else {
            kids.push(node("return", vec![node(body, call)]));
        }
        self.funcs.push(node(format!("{}:", name), kids));
        Ok(())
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
    // <T as Drop>::drop of a type that has its own Drop (a Box's: the
    // deallocation, without its contents' drop)
    pub fn drop_impl(&mut self, t: Ty<'tcx>) -> Res<String> {
        let tcx = self.tcx;
        let dt = tcx.lang_items().drop_trait().ok_or("no Drop lang item")?;
        let m = tcx.associated_item_def_ids(dt)[0];
        let args = tcx.mk_args(&[t.into()]);
        let i = Instance::try_resolve(tcx, self.ty.env, m, args).map_err(|_| "resolve".to_string())?.ok_or_else(|| format!("no Drop::drop of {}", show(t)))?;
        self.want(i)
    }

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
        // p: its address (a slice's: the fat pointer)
        let pr = if self.ty.is_zst(t) {
            // a ZST (its Drop's &mut self): void * pointer, as every pointer to one
            vec![leaf("void"), leaf("* pointer")]
        } else if t.is_sized(tcx, self.ty.env) {
            let mut pr = self.ty.run(t)?;
            pr.push(leaf("* pointer"));
            pr
        } else {
            self.ty.run(Ty::new_mut_ptr(tcx, t))?
        };
        body.push(node("p:", pr));
        // a Box: what it holds first (then Box's Drop frees it)
        if let Some(bt) = t.boxed_ty() && self.ty.needs_drop(bt) {
            let mut path = vec![];
            let mut cur = t;
            while let ty::Adt(adt, args) = cur.kind() {
                path.push(leaf(self.ty.field_name(cur, 0, 0)?.ok_or("a box without a pointer")?));
                let ft = adt.non_enum_variant().fields[FieldIdx::from_u32(0)].ty(tcx, args);
                cur = crate::types::unpat(tcx.normalize_erasing_regions(self.ty.env, ft));
            }
            if let ty::Dynamic(..) = bt.kind() {
                // a dyn: its vtable's drop (0 when it has none), of its data
                let ft = "dyn drop fn".to_string();
                if self.vtstructs.insert(ft.clone()) {
                    self.ty.defs.push(node(format!("{}:", ft), vec![leaf("function"), leaf("void"), node("self:", vec![leaf("void"), leaf("* pointer")])]));
                }
                let mut vp = path.clone();
                vp.extend([leaf("vtable"), leaf("drop")]);
                body.push(node("d:", vec![leaf(ft.clone()), leaf("* pointer"), node(":", vec![node("cast", vec![leaf(ft), leaf("* pointer")]), node("p", vp)])]));
                let mut dp = path.clone();
                dp.push(leaf("data"));
                body.push(node("if", vec![node(":", vec![leaf("d"), leaf("!="), leaf("0")]), node("d", vec![node("p", dp)])]));
            } else if !bt.is_sized(tcx, self.ty.env) && !matches!(bt.kind(), ty::Slice(_)) {
                return Err(format!("not yet: the drop of {}", show(t)));
            } else {
                let g = self.glue(bt)?;
                body.push(node(g, vec![node("p", path)]));
            }
        }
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
                    let mut st: Vec<(usize, Node)> = Vec::new();
                    for f in fl.iter() {
                        let Some(ft) = f.ty else { continue };
                        let Some(i) = f.idx else { continue };
                        if !self.ty.needs_drop(ft) {
                            continue;
                        }
                        let g = self.glue(ft)?;
                        let mut path = vec![];
                        if let Some(EnumRepr::Union { variants, .. }) = &repr {
                            path.push(leaf(variants[vi.as_usize()].clone()));
                        }
                        path.push(leaf(f.name.clone()));
                        st.push((i, node(g, vec![node("p", path), leaf("& address")])));
                    }
                    for (i, ft) in self.ty.zst_drop_fields(t, vi.as_usize())? {
                        let g = self.glue(ft)?;
                        st.push((i, node(g, vec![self.ty.dangling_ptr(ft)?])));
                    }
                    st.sort_by_key(|d| d.0);
                    let st: Vec<Node> = st.into_iter().map(|d| d.1).collect();
                    if !st.is_empty() {
                        let mut c = vec![leaf(vi.as_usize().to_string())];
                        c.extend(st);
                        c.push(leaf("break"));
                        cases.push(node("case", c));
                    }
                }
                if !cases.is_empty() && repr.is_none() {
                    // one variant inhabited (Result<Infallible, E>): a struct
                    // of its fields, their drops without a switch
                    if let rustc_abi::Variants::Single { .. } = self.ty.layout(t)?.variants {
                        for c in cases.iter() {
                            body.extend(c.kids[1..c.kids.len() - 1].iter().cloned());
                        }
                        cases.clear();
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
                let mut ds: Vec<(usize, Node)> = Vec::new();
                for f in fl.iter() {
                    let Some(ft) = f.ty else { continue };
                    let Some(i) = f.idx else { continue };
                    if !self.ty.needs_drop(ft) {
                        continue;
                    }
                    let g = self.glue(ft)?;
                    ds.push((i, node(g, vec![node("p", vec![leaf(f.name.clone())]), leaf("& address")])));
                }
                for (i, ft) in self.ty.zst_drop_fields(t, 0)? {
                    let g = self.glue(ft)?;
                    ds.push((i, node(g, vec![self.ty.dangling_ptr(ft)?])));
                }
                ds.sort_by_key(|d| d.0);
                body.extend(ds.into_iter().map(|d| d.1));
            }
            ty::Array(e, _) if self.ty.needs_drop(*e) && self.ty.is_zst(*e) => {
                let n = self.ty.layout(t)?.fields.count();
                let g = self.glue(*e)?;
                body.push(node("i:", vec![leaf(int_word(self.ty.word * 8, false)), leaf("0")]));
                body.push(node("while", vec![leaf("i"), leaf("<"), leaf(n.to_string()), node(g, vec![self.ty.dangling_ptr(*e)?]), leaf("i"), leaf("++")]));
            }
            ty::Slice(e) if self.ty.needs_drop(*e) && self.ty.is_zst(*e) => {
                let g = self.glue(*e)?;
                body.push(node("i:", vec![leaf(int_word(self.ty.word * 8, false)), leaf("0")]));
                body.push(node("while", vec![leaf("i"), leaf("<"), node("p", vec![leaf("len")]), node(g, vec![self.ty.dangling_ptr(*e)?]), leaf("i"), leaf("++")]));
            }
            ty::Array(e, _) if self.ty.needs_drop(*e) => {
                let n = self.ty.layout(t)?.fields.count();
                let g = self.glue(*e)?;
                // its elements through q, a pointer to the first (a path
                // takes no * pointer in it)
                let mut et = self.ty.run(*e)?;
                et.push(leaf("* pointer"));
                let mut q = et.clone();
                q.push(node(":", vec![node("cast", et), leaf("p")]));
                body.push(node("q:", q));
                body.push(node("i:", vec![leaf(int_word(self.ty.word * 8, false)), leaf("0")]));
                body.push(node(
                    "while",
                    vec![
                        leaf("i"),
                        leaf("<"),
                        leaf(n.to_string()),
                        node(g, vec![node("q", vec![leaf("i")]), leaf("& address")]),
                        leaf("i"),
                        leaf("++"),
                    ],
                ));
            }
            ty::Slice(e) if self.ty.needs_drop(*e) => {
                let g = self.glue(*e)?;
                body.push(node("i:", vec![leaf(int_word(self.ty.word * 8, false)), leaf("0")]));
                body.push(node(
                    "while",
                    vec![
                        leaf("i"),
                        leaf("<"),
                        node("p", vec![leaf("len")]),
                        node(g, vec![node("p", vec![leaf("ptr"), leaf("i")]), leaf("& address")]),
                        leaf("i"),
                        leaf("++"),
                    ],
                ));
            }
            ty::Dynamic(..) => {
                // a dyn (Rc<dyn T>'s value): its vtable's drop, of its data
                let ft = "dyn drop fn".to_string();
                if self.vtstructs.insert(ft.clone()) {
                    self.ty.defs.push(node(format!("{}:", ft), vec![leaf("function"), leaf("void"), node("self:", vec![leaf("void"), leaf("* pointer")])]));
                }
                body.push(node("d:", vec![leaf(ft.clone()), leaf("* pointer"), node(":", vec![node("cast", vec![leaf(ft), leaf("* pointer")]), node("p", vec![leaf("vtable"), leaf("drop")])])]));
                body.push(node("if", vec![node(":", vec![leaf("d"), leaf("!="), leaf("0")]), node("d", vec![node("p", vec![leaf("data")])])]));
            }
            _ if !t.is_sized(tcx, self.ty.env) => return Err(format!("not yet: the drop of {}", show(t))),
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
                vec![node("cast", vec![leaf("u8"), leaf("* pointer")]), text_leaf(text), leaf(text.len().to_string())],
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
        let mut nsup = 0;
        let names = self.vtable_method_names(dyn_ty);
        for (k, e) in entries.iter().enumerate() {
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
                    // the trait's method of the slot (a closure's call has no name)
                    let (m, margs) = names.get(&k).copied().ok_or("not yet: a vtable slot of no method")?;
                    let mname = self.vt_field_name(dyn_ty, m);
                    let ft = self.method_fn_type(dyn_ty, m, margs, *i)?;
                    fields.push(node(format!("{}:", mname), vec![leaf(ft), leaf("* pointer")]));
                    let n = match i.def {
                        InstanceKind::Shim(ty::ShimKind::VTable(_)) => self.vtable_shim_fn(m, margs, *i)?,
                        InstanceKind::Shim(ty::ShimKind::FnPtr(..)) => self.fnptr_shim_fn(m, margs, *i)?,
                        _ => self.want(*i)?,
                    };
                    items.push(node(":", vec![leaf(n), leaf("& address")]));
                }
                ty::VtblEntry::TraitVPtr(_) => {
                    // a supertrait's vtable, for upcasting (not yet: an
                    // upcast through it stops ffrx): its slot, empty
                    fields.push(node(format!("super {}:", nsup), vec![leaf("void"), leaf("* pointer")]));
                    nsup += 1;
                    items.push(leaf("0"));
                }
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

    // the vtable struct of a dyn type without a vtable of one type (an
    // upcast's target, dyn Super: Self the dyn itself for the entries)
    fn vtable_struct(&mut self, dyn_ty: Ty<'tcx>) -> Res<String> {
        let sname = self.ty.vtable_struct_name(dyn_ty);
        if self.vtstructs.contains(&sname) {
            return Ok(sname);
        }
        let tcx = self.tcx;
        let ty::Dynamic(preds, _) = dyn_ty.kind() else { return Err("vtable".into()) };
        let princ = preds.principal().ok_or("not yet: a dyn without a trait")?;
        let tr = tcx.instantiate_bound_regions_with_erased(princ).with_self_ty(tcx, dyn_ty);
        let entries = tcx.vtable_entries(tr);
        let w = int_word(self.ty.word * 8, false);
        let mut fields = vec![leaf("struct")];
        let mut nvac = 0;
        let mut nsup = 0;
        let names = self.vtable_method_names(dyn_ty);
        for (k, e) in entries.iter().enumerate() {
            match e {
                ty::VtblEntry::MetadataDropInPlace => fields.push(node("drop:", vec![leaf("void"), leaf("* pointer")])),
                ty::VtblEntry::MetadataSize => fields.push(node("size:", vec![leaf(w.clone())])),
                ty::VtblEntry::MetadataAlign => fields.push(node("align':", vec![leaf(w.clone())])),
                ty::VtblEntry::Vacant => {
                    fields.push(node(format!("vacant {}:", nvac), vec![leaf("void"), leaf("* pointer")]));
                    nvac += 1;
                }
                ty::VtblEntry::Method(i) => {
                    let (m, margs) = names.get(&k).copied().ok_or("not yet: a vtable slot of no method")?;
                    let mname = self.vt_field_name(dyn_ty, m);
                    let ft = self.method_fn_type(dyn_ty, m, margs, *i)?;
                    fields.push(node(format!("{}:", mname), vec![leaf(ft), leaf("* pointer")]));
                }
                ty::VtblEntry::TraitVPtr(_) => {
                    fields.push(node(format!("super {}:", nsup), vec![leaf("void"), leaf("* pointer")]));
                    nsup += 1;
                }
            }
        }
        self.vtstructs.insert(sname.clone());
        self.ty.defs.push(node(format!("{}:", sname), fields));
        Ok(sname)
    }

    // a vtable slot's field: its method's name, and its trait's before it
    // when two traits of the dyn have a method of that name (Error's
    // supertraits Debug and Display: Debug fmt, Display fmt)
    fn vt_field_name(&self, dyn_ty: Ty<'tcx>, m: DefId) -> String {
        let tcx = self.tcx;
        let name = tcx.item_name(m);
        let same = self.vtable_method_names(dyn_ty).values().filter(|(x, _)| tcx.item_name(*x) == name).map(|(x, _)| tcx.parent(*x)).collect::<std::collections::HashSet<_>>().len();
        if same > 1 {
            return self.ty.safe(&format!("{} {}", tcx.item_name(tcx.parent(m)), name));
        }
        self.ty.safe(&name.to_string())
    }

    // the vtable's slots of methods: their trait methods (the principal's and
    // its supertraits'), as rustc numbers them (InstanceKind::Virtual's index)
    fn vtable_method_names(&self, dyn_ty: Ty<'tcx>) -> HashMap<usize, (DefId, ty::GenericArgsRef<'tcx>)> {
        let tcx = self.tcx;
        let mut names = HashMap::new();
        let ty::Dynamic(preds, _) = dyn_ty.kind() else { return names };
        let Some(princ) = preds.principal() else { return names };
        let tr = tcx.instantiate_bound_regions_with_erased(princ).with_self_ty(tcx, dyn_ty);
        for st in rustc_type_ir::elaborate::supertraits(tcx, ty::Binder::dummy(tr)) {
            let st = tcx.instantiate_bound_regions_with_erased(st);
            let base = tcx.first_method_vtable_slot(st);
            for (j, m) in tcx.own_existential_vtable_entries(st.def_id).iter().enumerate() {
                names.insert(base + j, (*m, st.args));
            }
        }
        names
    }

    // a trait method's result and arguments after self, Self the dyn;
    // rust-call's tuple as its fields, as every call passes them
    fn method_sig(&self, m: DefId, margs: ty::GenericArgsRef<'tcx>) -> (Ty<'tcx>, Vec<Ty<'tcx>>) {
        let tcx = self.tcx;
        let sig = tcx.fn_sig(m).instantiate(tcx, margs).skip_normalization();
        let sig = tcx.normalize_erasing_late_bound_regions(self.ty.env, sig);
        let mut ins: Vec<Ty<'tcx>> = sig.inputs().iter().skip(1).copied().collect();
        if sig.abi() == rustc_abi::ExternAbi::RustCall {
            if let Some(ty::Tuple(ts)) = ins.last().map(|t| t.kind()) {
                let ts: Vec<Ty<'tcx>> = ts.iter().collect();
                ins.pop();
                ins.extend(ts);
            }
        }
        (sig.output(), ins.into_iter().filter(|a| !self.ty.is_zst(*a)).collect())
    }

    // rustc's VTable shim, a by-value self method (call_once) in a vtable:
    // its function, the data the address of self. The function of an Fn or
    // FnMut closure's call_once (a ClosureOnce shim) is the closure's body,
    // which takes that address; another takes self's value
    fn vtable_shim_fn(&mut self, m: DefId, margs: ty::GenericArgsRef<'tcx>, i: Instance<'tcx>) -> Res<String> {
        let tcx = self.tcx;
        let name = fit_name(&format!("{} vtable shim", self.inst_name(i)?));
        if !self.wanted.insert(i) {
            return Ok(name);
        }
        let ct = i.args.type_at(0);
        let u = Instance::try_resolve(tcx, self.ty.env, i.def_id(), i.args)
            .map_err(|_| "resolve".to_string())?
            .ok_or_else(|| format!("no instance of {} for {}", tcx.item_name(i.def_id()), show(ct)))?;
        // (a ZST's address: void's, a function item's)
        let mut cp = if self.ty.is_zst(ct) { vec![leaf("void")] } else { self.ty.run(ct)? };
        cp.push(leaf("* pointer"));
        let this = node(":", vec![node("cast", cp), leaf("self")]);
        let (body, mut call) = match u.def {
            InstanceKind::Shim(ty::ShimKind::FnPtr(..)) => (self.fnptr_shim_fn(m, margs, u)?, vec![leaf("self")]),
            InstanceKind::Shim(ty::ShimKind::ClosureOnce { .. }) => {
                let ty::Closure(cd, cargs) = ct.kind() else { return Err(format!("not yet: ClosureOnce of {}", show(ct))) };
                (self.want(Instance::new_raw(*cd, cargs))?, vec![this.clone()])
            }
            InstanceKind::Item(_) => {
                // self by value: what it points to, or (indirect) the address
                let a = if self.ty.is_zst(ct) {
                    vec![]
                } else if self.ty.indirect(ct)? && def_rust(tcx, u.def_id()) {
                    vec![this.clone()]
                } else {
                    vec![node(":", vec![this.clone(), leaf("* pointer")])]
                };
                (self.want(u)?, a)
            }
            ref k => return Err(format!("not yet: a vtable shim of {:?}", k)),
        };
        let (out, ins) = self.method_sig(m, margs);
        let rm = def_rust(tcx, m);
        let mut kids = self.ty.ret_run_abi(out, rm)?;
        kids.push(node("self:", vec![leaf("void"), leaf("* pointer")]));
        for (n, a) in ins.iter().enumerate() {
            kids.push(node(format!("arg {}:", n), self.ty.arg_run(*a, rm)?));
            call.push(leaf(format!("arg {}", n)));
        }
        let sret = self.ty.sret(out, rm)?;
        if sret {
            kids.push(node("result at:", self.ty.ptr_run(out)?));
            call.push(leaf("result at"));
        }
        // the ClosureOnce shim owns the closure (moved out of its Box): its
        // drop after the call (thread::spawn's main: its Sender, its Arcs)
        let drop_self = if matches!(u.def, InstanceKind::Shim(ty::ShimKind::ClosureOnce { .. })) && self.ty.needs_drop(ct) {
            Some(node(self.glue(ct)?, vec![this]))
        } else {
            None
        };
        if sret || self.ty.is_zst(out) {
            kids.push(node(body, call));
            kids.extend(drop_self);
            kids.push(leaf("return"));
        } else if let Some(d) = drop_self {
            let mut r = self.ty.run(out)?;
            r.push(node(body, call));
            kids.push(node("r:", r));
            kids.push(d);
            kids.push(node("return", vec![leaf("r")]));
        } else {
            kids.push(node("return", vec![node(body, call)]));
        }
        self.funcs.push(node(format!("{}:", name), kids));
        Ok(name)
    }

    // a function item or pointer as a dyn Fn*'s method (FnPtrShim: std's
    // run_path_with_cstr(p, &stat)): `<F as Fn> shim`, of the vtable's
    // signature (self: void * pointer, then the arguments), a call of the
    // item, or of the pointer self points to
    fn fnptr_shim_fn(&mut self, m: DefId, margs: ty::GenericArgsRef<'tcx>, i: Instance<'tcx>) -> Res<String> {
        let tcx = self.tcx;
        let InstanceKind::Shim(ty::ShimKind::FnPtr(_, fty)) = i.def else { return Err("fnptr shim".into()) };
        let name = fit_name(&format!("<{} as {}> shim", show(fty), tcx.item_name(m)));
        if !self.vtstructs.insert(name.clone()) {
            return Ok(name);
        }
        let (out, ins) = self.method_sig(m, margs);
        let rm = def_rust(tcx, m);
        let rf = rust_abi(fty.fn_sig(tcx).abi());
        let mut kids = self.ty.ret_run_abi(out, rm)?;
        kids.push(node("self:", vec![leaf("void"), leaf("* pointer")]));
        let mut args = Vec::new();
        for (n, a) in ins.iter().enumerate() {
            kids.push(node(format!("arg {}:", n), self.ty.arg_run(*a, rm)?));
            // the shim's ABI and the function's: an indirect argument as it
            // comes, or what it points to, or its address
            let an = leaf(format!("arg {}", n));
            args.push(match (rm == rf, rm) {
                (false, _) if !self.ty.indirect(*a)? => an,
                (false, true) => node(":", vec![an, leaf("* pointer")]),
                (false, false) => node(":", vec![an, leaf("& address")]),
                _ => an,
            });
        }
        let callee = match fty.kind() {
            ty::FnDef(fd, fargs) => {
                let fargs = fargs.no_bound_vars().ok_or("bound")?;
                let fi = Instance::try_resolve(tcx, self.ty.env, *fd, fargs)
                    .map_err(|_| "resolve".to_string())?
                    .ok_or_else(|| format!("no instance of {}", show(fty)))?;
                if self.ty.needs_track_caller(fi) {
                    return Err(format!("not yet: a #[track_caller] {} as a dyn Fn", show(fty)));
                }
                self.want(fi)?
            }
            ty::FnPtr(..) => {
                let mut fr = self.ty.run(fty)?;
                let mut cp = fr.clone();
                cp.push(leaf("* pointer"));
                fr.push(node(":", vec![node(":", vec![node("cast", cp), leaf("self")]), leaf("* pointer")]));
                kids.push(node("f:", fr));
                "f".to_string()
            }
            _ => return Err(format!("not yet: a dyn Fn of {}", show(fty))),
        };
        // the result: in the caller's place (sret) when the shim's ABI
        // says so, as the function gives it
        let (sm, sf) = (self.ty.sret(out, rm)?, self.ty.sret(out, rf)?);
        if sm {
            // (kids: the parameters so far; f, a local, after them)
            let at = kids.iter().position(|k| k.is("f:")).unwrap_or(kids.len());
            kids.insert(at, node("result at:", self.ty.ptr_run(out)?));
        }
        if sf {
            if sm {
                args.push(leaf("result at"));
            } else {
                let mut r = self.ty.pass_run(out)?;
                r.push(node(":", vec![]));
                kids.push(node("r:", r));
                args.push(node(":", vec![leaf("r"), leaf("& address")]));
            }
        }
        let c = if args.is_empty() { if callee == "f" { node(callee, vec![leaf(".")]) } else { leaf(callee) } } else { node(callee, args) };
        if self.ty.is_zst(out) || (sm && sf) {
            kids.push(c);
            kids.push(leaf("return"));
        } else if sm {
            kids.push(node(":", vec![leaf("result at"), leaf("* pointer")]));
            kids.push(leaf("="));
            kids.push(c);
            kids.push(leaf("return"));
        } else if sf {
            kids.push(c);
            kids.push(node("return", vec![leaf("r")]));
        } else {
            kids.push(node("return", vec![c]));
        }
        self.funcs.push(node(format!("{}:", name), kids));
        Ok(name)
    }

    // <Trait>::method fn: / function / result / self: void * pointer / the rest
    fn method_fn_type(&mut self, dyn_ty: Ty<'tcx>, m: DefId, margs: ty::GenericArgsRef<'tcx>, i: Instance<'tcx>) -> Res<String> {
        let tcx = self.tcx;
        let tn = show(dyn_ty).trim_start_matches("dyn ").to_string();
        let name = fit_name(&format!("<{}>::{} fn", tn, tcx.item_name(m)));
        if self.vtstructs.contains(&name) {
            return Ok(name);
        }
        // the trait method's signature, Self the dyn (a closure has no fn_sig)
        let (out, ins) = self.method_sig(m, margs);
        let rm = def_rust(tcx, m);
        let mut kids = vec![leaf("function")];
        kids.extend(self.ty.ret_run_abi(out, rm)?);
        kids.push(node("self:", vec![leaf("void"), leaf("* pointer")]));
        let mut n = 0;
        for a in ins.iter() {
            if self.ty.is_zst(*a) {
                continue;
            }
            kids.push(node(format!("a{}:", n), self.ty.arg_run(*a, rm)?));
            n += 1;
        }
        if self.ty.needs_track_caller(i) {
            let mut lr = self.ty.run(tcx.caller_location_ty())?;
            lr.truncate(lr.len());
            kids.push(node("caller location:", lr));
        }
        if self.ty.sret(out, rm)? {
            kids.push(node("result at:", self.ty.ptr_run(out)?));
        }
        self.vtstructs.insert(name.clone());
        self.ty.defs.push(node(format!("{}:", name), kids));
        Ok(name)
    }

    fn function(&mut self, inst: Instance<'tcx>) -> Res<Node> {
        let tcx = self.tcx;
        let d = inst.def_id();
        if matches!(tcx.def_kind(d), DefKind::Ctor(..)) {
            // a tuple struct's or variant's constructor as a function
            // (.map(ControlFlow::Break)): no body, its value from the params
            let sig = tcx.normalize_erasing_late_bound_regions(self.ty.env, tcx.fn_sig(d).instantiate(tcx, inst.args).skip_normalization());
            let thir = Thir::new(BodyTy::Fn(sig));
            let name = self.inst_name(inst)?;
            let mut cx = FnCx::new(self, &thir, inst, name.clone(), HashSet::new());
            let kids = cx.ctor_body(sig).map_err(|e| format!("{}: {}", name, e))?;
            return Ok(node(format!("{}:", name), kids));
        }
        let (thir, root, temps, promos) = match d.as_local() {
            Some(local) => {
                self.cur_locs = None;
                let (t, r) = crate::thir_of(tcx, local).ok_or_else(|| format!("no THIR of {}", show(inst)))?;
                let temps = crate::store::temp_scopes(tcx, local, &t);
                let ps = crate::store::promoteds(tcx, local, &t).into_iter().collect();
                (t, r, temps, ps)
            }
            None => {
                let (t, r, l, temps, ps) = self.ty.store.body(d).map_err(|e| format!("{}: {}", show(inst), e))?;
                self.cur_locs = Some(l);
                (t, r, temps, ps)
            }
        };
        let promos = Rc::new(promos);
        let temps = Rc::new(temps);
        let name = self.inst_name(inst)?;
        let mut moved = HashSet::new();
        let mut cx = FnCx::new(self, &thir, inst, name.clone(), HashSet::new());
        cx.temps = temps.clone();
        cx.promos = promos.clone();
        cx.body(root).map_err(|e| format!("{}: {}", name, e))?;
        moved.extend(cx.moved.drain());
        let parts: HashSet<_> = cx.parts_moved.drain().collect();
        let mut cx = FnCx::new(self, &thir, inst, name.clone(), moved);
        cx.will_part = parts;
        cx.temps = temps;
        cx.promos = promos;
        let kids = cx.body(root).map_err(|e| format!("{}: {}", name, e))?;
        Ok(node(format!("{}:", name), kids))
    }

    // FFRX_STUBS: the stub of a function ffrx could not lower, its result
    // and parameters as callers pass them, then its name on stderr and
    // abort; the functions its body names are wanted still, so that what
    // it would call is lowered (or stubbed) too
    fn stub_function(&mut self, inst: Instance<'tcx>, name: &str) -> Res<Node> {
        let tcx = self.tcx;
        let d = inst.def_id();
        let (thir, root) = match d.as_local() {
            Some(local) => {
                self.cur_locs = None;
                crate::thir_of(tcx, local).ok_or_else(|| format!("no THIR of the stub {}", show(inst)))?
            }
            None => match self.ty.store.body(d) {
                Ok((t, r, l, _, _)) => {
                    self.cur_locs = Some(l);
                    (t, r)
                }
                // a body its store has not (core_arch's cpuid, inline asm):
                // the stub by the instance's signature
                Err(e) => return self.sig_stub(inst, name).map_err(|e2| format!("the stub {}: {} ({})", show(inst), e, e2)),
            },
        };
        let mut cx = FnCx::new(self, &thir, inst, name.to_string(), HashSet::new());
        cx.header_only = true;
        let mut kids = cx.body(root).map_err(|e| format!("{}: the stub's parameters: {}", name, e))?;
        for e in thir.exprs.iter() {
            let Ok(t) = inst.try_instantiate_mir_and_normalize_erasing_regions(tcx, self.ty.env, EarlyBinder::bind(tcx, e.ty)) else { continue };
            let ty::FnDef(fd, gargs) = crate::types::unpat(t).kind() else { continue };
            let Some(gargs) = gargs.no_bound_vars() else { continue };
            let Ok(Some(ci)) = Instance::try_resolve(tcx, self.ty.env, *fd, gargs) else { continue };
            // (not core's spin_loop and pause, which a call leaves out)
            let hint = tcx.crate_name(ci.def_id().krate).as_str() == "core" && matches!(tcx.opt_item_name(ci.def_id()).as_ref().map(|s| s.as_str()), Some("spin_loop" | "pause"));
            if matches!(ci.def, InstanceKind::Item(_)) && tcx.intrinsic(ci.def_id()).is_none() && !hint {
                let _ = self.want(ci);
            }
        }
        kids.extend(self.stub_tail(name)?);
        Ok(node(format!("{}:", name), kids))
    }

    // a stub's body: its name on stderr, then abort
    fn stub_tail(&mut self, name: &str) -> Res<Vec<Node>> {
        let msg = format!("ffrx stub: {}\n", name);
        let g = self.lit_global(name, msg.as_bytes())?;
        let vp = node(":", vec![node("cast", vec![leaf("void"), leaf("* pointer")]), node(":", vec![leaf(g), leaf("& address")])]);
        Ok(vec![node("write", vec![leaf("2"), vp, leaf(msg.len().to_string())]), leaf("abort")])
    }

    // FFRX_STUBS: the stub of a Rust function whose body was not stored, by
    // its instance's signature, as the calls pass the arguments (not a
    // closure's, a rust-call's, a track_caller's or a variadic's)
    fn sig_stub(&mut self, inst: Instance<'tcx>, name: &str) -> Res<Node> {
        let tcx = self.tcx;
        let d = inst.def_id();
        if tcx.is_closure_like(d) || !matches!(tcx.def_kind(d), DefKind::Fn | DefKind::AssocFn) || !matches!(inst.def, InstanceKind::Item(_)) || self.ty.needs_track_caller(inst) {
            return Err("no stub by its signature for it".into());
        }
        let sig = tcx.normalize_erasing_late_bound_regions(self.ty.env, tcx.fn_sig(d).instantiate(tcx, inst.args).skip_normalization());
        if sig.c_variadic() || sig.abi() == rustc_abi::ExternAbi::RustCall {
            return Err("no stub by its signature for a variadic or rust-call one".into());
        }
        let rust = def_rust(tcx, d);
        let out = crate::types::unpat(sig.output());
        let mut kids = self.ty.ret_run_abi(out, rust)?;
        for (k, t) in sig.inputs().iter().enumerate() {
            let t = crate::types::unpat(*t);
            if self.ty.is_zst(t) {
                continue;
            }
            kids.push(node(format!("arg {}:", k), self.ty.arg_run(t, rust)?));
        }
        if self.ty.sret(out, rust)? {
            kids.push(node("result at:", self.ty.ptr_run(out)?));
        }
        kids.extend(self.stub_tail(name)?);
        Ok(node(format!("{}:", name), kids))
    }

    // FFRX_STUBS: the stub of a foreign function the library has not, by
    // its declaration (a C variadic one: none)
    fn foreign_stub(&mut self, d: DefId, name: &str) -> Res<Option<Node>> {
        let tcx = self.tcx;
        let sig = tcx.normalize_erasing_late_bound_regions(self.ty.env, tcx.fn_sig(d).instantiate_identity().skip_normalization());
        if sig.c_variadic() {
            return Ok(None);
        }
        let rust = rust_abi(sig.abi());
        let mut kids = self.ty.ret_run_abi(sig.output(), rust)?;
        for (k, t) in sig.inputs().iter().enumerate() {
            if self.ty.is_zst(*t) {
                continue;
            }
            kids.push(node(format!("arg {}:", k), self.ty.arg_run(*t, rust)?));
        }
        if self.ty.sret(sig.output(), rust)? {
            kids.push(node("result at:", self.ty.ptr_run(sig.output())?));
        }
        kids.extend(self.stub_tail(name)?);
        Ok(Some(node(format!("{}:", name), kids)))
    }
}

impl<'tcx> Types<'tcx> {
    pub fn needs_track_caller(&self, i: Instance<'tcx>) -> bool {
        i.def.requires_caller_location(self.tcx)
    }
}

// is a function's ABI Rust's (its big aggregates by address): a closure's
// (rust-call), a fn item's by its signature; any other def's (a shim's) too
fn def_rust(tcx: TyCtxt<'_>, d: DefId) -> bool {
    if tcx.is_closure_like(d) {
        return true;
    }
    match tcx.def_kind(d) {
        DefKind::Fn | DefKind::AssocFn | DefKind::Ctor(..) => rust_abi(tcx.fn_sig(d).skip_binder().abi()),
        _ => true,
    }
}

// a place: a variable and a path from it (fields, elements, through
// addresses), or what an address holds
#[derive(Clone)]
enum Place {
    Path(String, Vec<Node>),
    Deref(Vec<Node>), // *v, v a value (an address)
}

// a step of a part moved out of a local: a field (variant, field), a Box's deref
#[derive(Clone, PartialEq, Eq, Hash, Debug)]
enum PProj {
    Field(u32, u32),
    Box,
}

#[derive(Clone)]
struct Drop1<'tcx> {
    name: String,
    ty: Ty<'tcx>,
    flag: Option<String>,
    gone: bool, // moved on the way here: nothing to drop
    shell: bool, // a Box whose contents were moved out (*b): its Drop only (the deallocation)
    parts: Vec<(Vec<PProj>, Option<String>)>, // parts moved out (c.next of a Box<Cell> c): not dropped; a part's live flag when moved in a branch
}

struct Scope<'tcx> {
    drops: Vec<Drop1<'tcx>>,
    lp: Option<(rustc_middle::middle::region::Scope, Option<String>)>, // a loop or a labeled block: its label, its value's temp
    is_loop: bool,
    end: Option<String>,  // the label after it, when a break goes there by goto
    next: Option<String>, // a loop's label at its body's end, when a continue goes there by goto
}

// a THIR scope entered (temporaries' drops): its drops go to scopes[at],
// or (a let's initializer: no Scope of its own, the bindings are the
// block's) to pending, dropped at the let's end
struct TFrame<'tcx> {
    sc: rustc_middle::middle::region::Scope,
    at: Option<usize>,
    depth: usize,
    pending: Vec<Drop1<'tcx>>,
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
    parts_moved: HashSet<(LocalVarId, Vec<PProj>)>, // parts moved in a branch or a loop (first pass)
    will_part: HashSet<(LocalVarId, Vec<PProj>)>,  // those: a live flag each (second pass)
    depth: usize,                          // how deep in branches and loops the code is
    decl_depth: HashMap<LocalVarId, usize>, // a droppable local's depth at its declaration
    env: Option<String>,        // a closure's self
    env_own: Option<usize>,     // an FnOnce closure's self by value: owned, at this depth
    caller: Option<String>,     // a #[track_caller] function's location parameter
    loop_label: Option<rustc_middle::middle::region::Scope>,
    rt: Option<Ty<'tcx>>,
    sret: Option<String>, // the address of the caller's place of the result (sret)
    promos: Rc<crate::store::Promos<'tcx>>, // the borrows rustc promotes, their constants
    arr_vars: HashSet<LocalVarId>, // array parameters: a struct, the array its _0 (q8 a)
    rv_temps: HashSet<String>, // temps that hold a value made for its place (a call's scrutinee): no one else owns them
    arr_names: HashSet<String>,    // the locals that hold such a struct
    fill: Option<(Node, usize, Option<u64>)>, // a repeat's value, count (and an array element's size: memcpy), for the array declared next
    fill_els: Vec<(usize, Node, u64)>, // an array of arrays' elements (index, address, size): memcpy after its declaration
    arr_temps: HashMap<String, Ty<'tcx>>, // the temps of an array type (put_dest)
    big_temps: HashMap<String, Ty<'tcx>>, // the temps of a big aggregate (put_dest's memcpy)
    temps: Rc<Vec<Option<rustc_middle::middle::region::Scope>>>, // each expression's temporary scope (rustc's), by ExprId
    tframes: Vec<TFrame<'tcx>>, // the THIR scopes entered, innermost last
    header_only: bool, // a stub's (FFRX_STUBS): the function's result and parameters only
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

// a copy of an aggregate past this many bytes is a memcpy
const BIG_COPY: u64 = 64;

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
            parts_moved: HashSet::new(),
            will_part: HashSet::new(),
            depth: 0,
            decl_depth: HashMap::new(),
            env: None,
            env_own: None,
            caller: None,
            loop_label: None,
            rt: None,
            sret: None,
            promos: Rc::new(HashMap::new()),
            arr_vars: HashSet::new(),
            rv_temps: HashSet::new(),
            arr_names: HashSet::new(),
            fill: None,
            fill_els: Vec::new(),
            arr_temps: HashMap::new(),
            big_temps: HashMap::new(),
            temps: Rc::new(Vec::new()),
            tframes: Vec::new(),
            header_only: false,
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
    // a thin pointer v (of type st, to sp) made the fat one t (to tp)
    fn unsize_ptr(&mut self, v: Vec<Node>, st: Ty<'tcx>, sp: Ty<'tcx>, tp: Ty<'tcx>, t: Ty<'tcx>) -> Res<Vec<Node>> {
        let fat = self.p.ty.run(t)?;
        let n = self.temp();
        let mut k = fat;
        match (sp.kind(), tp.kind()) {
            (ty::Array(e, _), ty::Slice(_)) => {
                let len = self.p.ty.layout(sp)?.fields.count();
                let mut c = vec![node("cast", { let mut r = self.p.ty.run(*e)?; r.push(leaf("* pointer")); r })];
                c.extend(one(v));
                k.push(node(":", c));
                k.push(leaf(len.to_string()));
            }
            (ty::Adt(..), ty::Adt(..)) if matches!(self.p.ty.dst_tail(tp).kind(), ty::Slice(_) | ty::Str) => {
                // S<[T; N]> to the custom DST S<[T]>: its address, N
                let (stail, _) = self.tcx().struct_lockstep_tails_for_codegen(sp, tp, self.p.ty.env);
                let ty::Array(_, _) = stail.kind() else { return Err(format!("not yet: unsizing {} to {}", show(st), show(t))) };
                let len = self.p.ty.layout(stail)?.fields.count();
                let mut c = vec![node("cast", { let mut r = self.p.ty.run(tp)?; r.push(leaf("* pointer")); r })];
                c.extend(one(v));
                k.push(node(":", c));
                k.push(leaf(len.to_string()));
            }
            (ty::Adt(..), ty::Adt(..)) if matches!(self.p.ty.dst_tail(tp).kind(), ty::Dynamic(..)) => {
                // S<T> to the custom DST S<dyn Tr>: its address, T's vtable
                let (stail, ttail) = self.tcx().struct_lockstep_tails_for_codegen(sp, tp, self.p.ty.env);
                let vt = self.p.vtable(stail, ttail)?;
                let mut c = vec![node("cast", { let mut r = self.p.ty.run(tp)?; r.push(leaf("* pointer")); r })];
                c.extend(one(v));
                k.push(node(":", c));
                k.push(node(":", vec![leaf(vt), leaf("& address")]));
            }
            (ty::Dynamic(sx, _), ty::Dynamic(tx, _)) => {
                // dyn T + auto traits to dyn T: the same data, the same vtable
                // dyn Sub to dyn Super (upcasting): the supertrait's vtable is
                // the start of the sub's (rustc's vtable layout) unless rustc
                // keeps a pointer to it in a slot (a TraitVPtr entry)
                if sx.principal_def_id() != tx.principal_def_id() && self.tcx().supertrait_vtable_slot((sp, tp)).is_some() {
                    return Err(format!("not yet: upcasting {} to {} through a vtable's TraitVPtr", show(st), show(t)));
                }
                let v = match v.as_slice() {
                    [x] if self.is_path(x) => v,
                    _ => vec![leaf(self.decl_temp(st, Some(v))?)],
                };
                k.extend(one(self.field_of_value(v.clone(), "data", st)?));
                let vt = self.p.vtable_struct(tp)?;
                let mut c = vec![node("cast", vec![leaf(vt), leaf("* pointer")])];
                c.extend(one(self.field_of_value(v, "vtable", st)?));
                k.push(node(":", c));
            }
            (_, ty::Dynamic(..)) => {
                let vt = self.p.vtable(sp, tp)?;
                let mut c = vec![node("cast", vec![leaf("void"), leaf("* pointer")])];
                c.extend(one(v));
                k.push(node(":", c));
                k.push(node(":", vec![leaf(vt), leaf("& address")]));
            }
            _ => return Err(format!("not yet: unsizing {} to {}", show(st), show(t))),
        }
        self.emit(node(format!("{}:", n), k));
        Ok(vec![leaf(n)])
    }

    // CoerceUnsized of a struct (as rustc's codegen): each field of the
    // same type copied, the one that differs coerced (down to a pointer
    // made fat)
    fn coerce_unsized(&mut self, src: Place, st: Ty<'tcx>, t: Ty<'tcx>) -> Res<Vec<Node>> {
        let tcx = self.tcx();
        match (st.kind(), t.kind()) {
            (ty::Ref(_, sp, _) | ty::RawPtr(sp, _), ty::Ref(_, tp, _) | ty::RawPtr(tp, _)) => {
                let v = self.pval(src);
                self.unsize_ptr(v, st, *sp, *tp, t)
            }
            (ty::Adt(sa, sargs), ty::Adt(ta, targs)) if sa.did() == ta.did() && sa.is_struct() => {
                let n = self.decl_temp(t, None)?;
                let env = self.p.ty.env;
                let norm = |x| crate::types::unpat(tcx.normalize_erasing_regions(env, x));
                let fields: Vec<(FieldIdx, Ty<'tcx>, Ty<'tcx>)> =
                    sa.non_enum_variant().fields.iter_enumerated().map(|(i, fd)| (i, norm(fd.ty(tcx, sargs)), norm(fd.ty(tcx, targs)))).collect();
                for (i, sft, tft) in fields {
                    if self.p.ty.is_zst(tft) {
                        continue;
                    }
                    let spl = self.field_place(src.clone(), st, VariantIdx::from_u32(0), i)?.ok_or("coerce: a field of no place")?;
                    let tpl = self.field_place(Place::Path(n.clone(), vec![]), t, VariantIdx::from_u32(0), i)?.ok_or("coerce: a field of no place")?;
                    let val = if sft == tft { self.pval(spl) } else { self.coerce_unsized(spl, sft, tft)? };
                    let mut a = self.pval(tpl);
                    a.push(leaf("="));
                    a.extend(one(val));
                    self.emit_all(a);
                }
                Ok(vec![leaf(n)])
            }
            _ => Err(format!("not yet: unsizing {} to {}", show(st), show(t))),
        }
    }

    // a Box's pointer: Box(Unique(NonNull(*const T)), A), field 0 down
    fn box_ptr(&mut self, mut pl: Place, bt: Ty<'tcx>) -> Res<Place> {
        let tcx = self.tcx();
        let mut ft = bt;
        while let ty::Adt(adt, fa) = ft.kind() {
            let nt = adt.non_enum_variant().fields[FieldIdx::from_u32(0)].ty(tcx, fa);
            let nt = crate::types::unpat(tcx.normalize_erasing_regions(self.p.ty.env, nt));
            pl = self.field_place(pl, ft, VariantIdx::from_u32(0), FieldIdx::from_u32(0))?.ok_or("a box without a pointer")?;
            ft = nt;
        }
        Ok(pl)
    }

    fn decl_temp(&mut self, t: Ty<'tcx>, v: Option<Vec<Node>>) -> Res<String> {
        let n = self.temp();
        if matches!(t.kind(), ty::Array(..)) {
            self.arr_temps.insert(n.clone(), t);
        }
        if self.big_copy(t)?.is_some() {
            self.big_temps.insert(n.clone(), t);
        }
        if let Some(v) = &v && self.copy_decl(&n, t, v)? {
            return Ok(n);
        }
        // a C array from an array's place (teddy's [Mask; 1] of t._0, on
        // x86_64): an empty one, then memcpy; ttpc has no array value to
        // declare it with (it stopped: "cannot compile: ")
        if matches!(t.kind(), ty::Array(..)) && let Some(v) = &v && let Some(src) = self.src_addr(v) {
            let mut k = self.p.ty.run(t)?;
            k.push(node(":", vec![]));
            self.emit(node(format!("{}:", n), k));
            let size = self.p.ty.size_align(t)?.0;
            self.emit(node("memcpy", vec![node(":", vec![leaf(n.clone()), leaf("& address")]), src, leaf(size.to_string())]));
            return Ok(n);
        }
        let mut k = self.p.ty.run(t)?;
        match v {
            // after an array type (a pointer to an array) a value of more
            // than one item in a group: ttpc took `self / _0`, `& address`
            // after it for no value ("cannot compile")
            Some(v) if v.len() > 1 && k.first().is_some_and(|x| x.is("array")) => k.push(node(":", v)),
            Some(v) => k.extend(v),
            None => k.push(self.zero(t)),
        }
        self.emit(node(format!("{}:", n), k));
        Ok(n)
    }

    // a declaration n of a big aggregate from what an address holds (a
    // place's value): an empty one, then memcpy (ttpc copies a struct a word
    // at a time, some 50 instructions each); false for anything else
    fn copy_decl(&mut self, n: &str, t: Ty<'tcx>, v: &[Node]) -> Res<bool> {
        let Some(size) = self.big_copy(t)? else { return Ok(false) };
        let Some(src) = self.src_addr(v) else { return Ok(false) };
        let mut k = self.p.ty.run(t)?;
        k.push(node(":", vec![]));
        self.emit(node(format!("{}:", n), k));
        self.emit(node("memcpy", vec![node(":", vec![leaf(n), leaf("& address")]), src, leaf(size.to_string())]));
        Ok(true)
    }

    // pl = v: a big aggregate from a place's value by memcpy
    fn assign(&mut self, pl: Place, t: Ty<'tcx>, v: Vec<Node>) -> Res<()> {
        if self.big_copy(t)?.is_some() && let Some(src) = self.src_addr(&v) {
            let size = self.p.ty.size_align(t)?.0;
            let dst = self.addr(pl);
            self.emit(node("memcpy", vec![wrap(dst), src, leaf(size.to_string())]));
            return Ok(());
        }
        let mut a = self.pval(pl);
        a.push(leaf("="));
        a.extend(one(v));
        self.emit_all(a);
        Ok(())
    }

    // the size of an aggregate (not an array: those copy by memcpy already)
    // that a copy of is better a memcpy: past BIG_COPY bytes
    fn big_copy(&mut self, t: Ty<'tcx>) -> Res<Option<u64>> {
        if !matches!(t.kind(), ty::Adt(..) | ty::Tuple(..) | ty::Closure(..)) || self.p.ty.is_zst(t) {
            return Ok(None);
        }
        let size = self.p.ty.size_align(t)?.0;
        Ok(if size > BIG_COPY { Some(size) } else { None })
    }

    // the address of a place's value: a local's path, or what a pointer
    // points to (p / * pointer); None for any other value (a call's)
    fn src_addr(&self, v: &[Node]) -> Option<Node> {
        match v {
            [x] if self.is_path(x) => Some(node(":", vec![x.clone(), leaf("& address")])),
            [x] if x.text() == ":" && x.kids.len() > 1 && x.kids.last().is_some_and(|d| d.kids.is_empty() && d.text() == "* pointer") => Some(wrap(x.kids[..x.kids.len() - 1].to_vec())),
            [.., d] if v.len() > 1 && d.kids.is_empty() && d.text() == "* pointer" => Some(wrap(v[..v.len() - 1].to_vec())),
            _ => None,
        }
    }

    // a parameter n of t: itself, or (a Rust function's big aggregate,
    // indirect) its address `n at`, copied first to the local n, which the
    // function owns and may change (so a caller passes a place's address:
    // a Copy value it still uses, two arguments of one place, are copies)
    fn param_in(&mut self, kids: &mut Vec<Node>, n: &str, t: Ty<'tcx>, rust: bool) -> Res<()> {
        let r = self.p.ty.pass_run(t)?;
        if !(rust && self.p.ty.indirect(t)?) {
            kids.push(node(format!("{}:", n), r));
            return Ok(());
        }
        let a = self.fresh(&format!("{} at", n));
        let mut pr = r.clone();
        pr.push(leaf("* pointer"));
        kids.push(node(format!("{}:", a), pr));
        let mut k = r;
        k.push(node(":", vec![]));
        self.emit(node(format!("{}:", n), k));
        let size = self.p.ty.size_align(t)?.0;
        self.emit(node("memcpy", vec![node(":", vec![leaf(n), leaf("& address")]), leaf(a), leaf(size.to_string())]));
        Ok(())
    }

    // the temp an sret call's result goes in (an array's: its struct, q8 a)
    fn sret_temp(&mut self, t: Ty<'tcx>) -> Res<String> {
        if !matches!(t.kind(), ty::Array(..)) {
            return self.decl_temp(t, None);
        }
        let n = self.temp();
        let mut k = self.p.ty.pass_run(t)?;
        k.push(node(":", vec![]));
        self.emit(node(format!("{}:", n), k));
        self.arr_names.insert(n.clone());
        Ok(n)
    }

    fn sret_val(&self, r: String, t: Ty<'tcx>) -> Vec<Node> {
        if matches!(t.kind(), ty::Array(..)) { vec![node(r, vec![leaf("_0")])] } else { vec![leaf(r)] }
    }

    // a call with one more argument last (an sret's address)
    fn add_arg(c: Node, a: Node) -> Node {
        let mut k = if c.kids.len() == 1 && c.kids[0].kids.is_empty() && c.kids[0].is(".") { vec![] } else { c.kids.clone() };
        k.push(a);
        node(c.content_str(), k)
    }

    // a Rust call's arguments (after skip): an indirect one's address, a
    // place's own (the callee copies it first), else a temp's
    fn pass_addrs(&mut self, avals: &mut [Node], tys: &[Ty<'tcx>], skip: usize) -> Res<()> {
        if avals.len() != tys.len() {
            return Err(format!("{} arguments of {} types", avals.len(), tys.len()));
        }
        for k in skip..avals.len() {
            if !self.p.ty.indirect(tys[k])? {
                continue;
            }
            let v = avals[k].clone();
            avals[k] = match self.src_addr(std::slice::from_ref(&v)) {
                Some(a) => a,
                None if matches!(tys[k].kind(), ty::Array(..)) => return Err("not yet: an array argument that is no place".into()),
                None => {
                    let n = self.decl_temp(tys[k], Some(vec![v]))?;
                    node(":", vec![leaf(n), leaf("& address")])
                }
            };
        }
        Ok(())
    }

    fn ctor_body(&mut self, sig: ty::FnSig<'tcx>) -> Res<Vec<Node>> {
        let rt = sig.output();
        self.rt = Some(rt);
        let mut kids = self.p.ty.ret_run_abi(rt, true)?;
        self.stmts.push(vec![]);
        self.scopes.push(Scope { drops: vec![], lp: None, is_loop: false, end: None, next: None });
        let mut vals = HashMap::new();
        for (i, pt) in sig.inputs().iter().enumerate() {
            let pt = *pt;
            if self.p.ty.is_zst(pt) {
                continue;
            }
            if matches!(pt.kind(), ty::Array(..)) {
                return Err("not yet: a constructor with an array field".into());
            }
            let n = self.fresh(&format!("_{}", i));
            self.param_in(&mut kids, &n, pt, true)?;
            vals.insert(i, vec![leaf(n)]);
        }
        let ty::Adt(adt, _) = rt.kind() else { return Err("a constructor of no ADT".into()) };
        let vi = adt.variant_index_with_ctor_id(self.inst.def_id());
        let v = self.aggregate_vals(rt, vi, vals, false)?;
        if self.p.ty.sret(rt, true)? {
            let a = self.fresh("result at");
            kids.push(node(format!("{}:", a), self.p.ty.ptr_run(rt)?));
            self.sret = Some(a);
            self.ret(v)?;
            kids.extend(self.stmts.pop().unwrap());
            return Ok(kids);
        }
        kids.extend(self.stmts.pop().unwrap());
        kids.push(match v {
            Some(v) => node("return", one(v)),
            None => leaf("return"),
        });
        Ok(kids)
    }

    fn body(&mut self, root: ExprId) -> Res<Vec<Node>> {
        let tcx = self.tcx();
        let mut kids = Vec::new();
        let rt = self.ety(root);
        self.rt = Some(rt);
        let is_closure = tcx.is_closure_like(self.inst.def_id());
        // a Rust function's big aggregates come by address (indirect), its
        // big result goes to the caller's place (sret)
        let rust = is_closure
            || !matches!(tcx.def_kind(self.inst.def_id()), DefKind::Fn | DefKind::AssocFn)
            || def_rust(tcx, self.inst.def_id());
        kids.extend(self.p.ty.ret_run_abi(rt, rust)?);
        self.stmts.push(vec![]);
        self.scopes.push(Scope { drops: vec![], lp: None, is_loop: false, end: None, next: None });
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
                        if self.p.ty.needs_drop(ft) && !self.header_only {
                            return Err(format!("not yet: a rust-call argument that is a ZST and needs a drop ({})", show(ft)));
                        }
                        continue;
                    }
                    let n = self.fresh(&format!("{} {}", base, j));
                    if matches!(ft.kind(), ty::Array(..)) {
                        // an array comes as its struct (q8 a), as every call passes it
                        if self.p.ty.needs_drop(ft) && !self.header_only {
                            return Err("not yet: an array that needs a drop in a rust-call tuple".into());
                        }
                        self.param_in(&mut kids, &n, ft, rust)?;
                        self.arr_names.insert(n.clone());
                        items.push((j, vec![node(n, vec![leaf("_0")])]));
                        continue;
                    }
                    self.param_in(&mut kids, &n, ft, rust)?;
                    items.push((j, vec![leaf(n)]));
                }
                tuples.push((prm.pat.as_deref().ok_or("a rust-call tuple without a pattern")?, t, items));
                continue;
            }
            if is_closure && i == 0 && self.p.ty.is_zst(t) {
                // a closure of no captures taken by value: no self
                if self.p.ty.needs_drop(t) && !self.header_only {
                    return Err(format!("not yet: a closure taken by value whose captures are ZSTs that need a drop ({})", show(t)));
                }
                continue;
            }
            if is_closure && i == 0 {
                // the closure's self: its captures (by address, or by value)
                let n = self.fresh("self");
                self.param_in(&mut kids, &n, t, rust)?;
                if matches!(t.kind(), ty::Closure(..)) && self.p.ty.needs_drop(t) {
                    // FnOnce's body, self by value: it owns the captures,
                    // those not moved out dropped at its end
                    self.env_own = Some(self.depth);
                    self.scopes.last_mut().unwrap().drops.push(Drop1 { name: n.clone(), ty: t, flag: None, gone: false, shell: false, parts: vec![] });
                }
                self.env = Some(n);
                continue;
            }
            if self.p.ty.is_zst(t) {
                if self.p.ty.needs_drop(t) && !self.header_only {
                    // the caller passes nothing; the function owns it
                    let n = self.decl_temp(tcx.types.u8, None)?;
                    match prm.pat.as_deref().map(|p| &p.kind) {
                        Some(PatKind::Binding { mode, var, subpattern: None, .. }) if mode.0 == rustc_ast::ByRef::No => {
                            self.locals.insert(*var, n.clone());
                            self.own(*var, n, t);
                        }
                        Some(PatKind::Wild) | None => {
                            self.scopes.last_mut().unwrap().drops.push(Drop1 { name: n, ty: t, flag: None, gone: false, shell: false, parts: vec![] });
                        }
                        _ => return Err(format!("not yet: a parameter's pattern of a ZST that needs a drop ({})", show(t))),
                    }
                }
                continue;
            }
            // an array comes as its struct (q8 a): the array is its _0
            let is_arr = matches!(t.kind(), ty::Array(..));
            // (one that needs a drop: its binding owns it, dropped at the
            // struct's address, the array's; other patterns not yet)
            if is_arr && self.p.ty.needs_drop(t) && !self.header_only
                && !matches!(prm.pat.as_deref().map(|p| &p.kind), Some(PatKind::Binding { mode, subpattern: None, .. }) if mode.0 == rustc_ast::ByRef::No)
            {
                return Err("not yet: an array that needs a drop as a parameter's pattern".into());
            }
            match prm.pat.as_deref().map(|p| &p.kind) {
                Some(PatKind::Binding { name, mode, var, subpattern: None, .. }) if mode.0 == rustc_ast::ByRef::No => {
                    let n = self.fresh(&name.to_string());
                    self.param_in(&mut kids, &n, t, rust)?;
                    self.locals.insert(*var, n.clone());
                    if is_arr {
                        self.arr_vars.insert(*var);
                        self.arr_names.insert(n.clone());
                        if self.p.ty.needs_drop(t) {
                            self.own(*var, n, t);
                        }
                    } else {
                        self.own(*var, n, t);
                    }
                }
                Some(_) => {
                    let n = self.fresh(&format!("arg {}", i));
                    self.param_in(&mut kids, &n, t, rust)?;
                    if is_arr {
                        self.arr_names.insert(n.clone());
                    }
                    binds.push((prm.pat.as_deref().unwrap(), n, is_arr));
                }
                None => {
                    let n = self.fresh(&format!("arg {}", i));
                    self.param_in(&mut kids, &n, t, rust)?;
                }
            }
        }
        if self.p.ty.needs_track_caller(self.inst) {
            let n = self.fresh("caller location");
            kids.push(node(format!("{}:", n), self.p.ty.run(tcx.caller_location_ty())?));
            self.caller = Some(n);
        }
        if self.p.ty.sret(rt, rust)? {
            let a = self.fresh("result at");
            kids.push(node(format!("{}:", a), self.p.ty.ptr_run(rt)?));
            self.sret = Some(a);
        }
        if self.header_only {
            return Ok(kids);
        }
        for (pat, t, items) in tuples {
            // the tuple again, field by field (a declaration with one item of
            // the first field's struct type is read as a copy of the whole:
            // the (&str,) of an FnOnce shim's args was wrong)
            let v = self.aggregate_vals(t, VariantIdx::from_u32(0), items.into_iter().collect(), false)?;
            let n = match v.as_deref() {
                Some([x]) if self.is_path(x) && x.kids.is_empty() => x.content_str(),
                _ => self.decl_temp(t, v)?,
            };
            // the moved parameters' tuple: its binding owns it (&mut F's
            // call_mut(args) of an (OsString, OsString))
            self.rv_temps.insert(n.clone());
            self.bind(pat, Place::Path(n, vec![]))?;
        }
        for (pat, n, is_arr) in binds {
            // a parameter of a pattern (a closure's |(k, v)|): its bindings
            // own what they move out of it
            self.rv_temps.insert(n.clone());
            let path = if is_arr { vec![leaf("_0")] } else { vec![] };
            self.bind(pat, Place::Path(n, path))?;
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

    // a THIR scope: the temporaries whose scope it is (rustc's
    // temporary_scope) are dropped at its end, after its value is kept
    fn in_frame<F: FnOnce(&mut Self) -> Res<Option<Vec<Node>>>>(&mut self, sc: rustc_middle::middle::region::Scope, t: Ty<'tcx>, f: F) -> Res<Option<Vec<Node>>> {
        self.scopes.push(Scope { drops: vec![], lp: None, is_loop: false, end: None, next: None });
        self.tframes.push(TFrame { sc, at: Some(self.scopes.len() - 1), depth: self.depth, pending: vec![] });
        let r = f(self);
        self.tframes.pop();
        let frame = self.scopes.pop().unwrap();
        let mut v = r?;
        self.frame_end(&frame.drops, &mut v, t)?;
        Ok(v)
    }

    // a let's initializer scope: its temporaries dropped after the bindings
    fn in_let_frame<F: FnOnce(&mut Self) -> Res<()>>(&mut self, sc: rustc_middle::middle::region::Scope, f: F) -> Res<()> {
        self.tframes.push(TFrame { sc, at: None, depth: self.depth, pending: vec![] });
        let r = f(self);
        let frame = self.tframes.pop().unwrap();
        r?;
        let mut v = None;
        self.frame_end(&frame.pending, &mut v, self.tcx().types.unit)
    }

    fn frame_end(&mut self, drops: &[Drop1<'tcx>], v: &mut Option<Vec<Node>>, t: Ty<'tcx>) -> Res<()> {
        if drops.iter().any(|d| !d.gone) {
            if let Some(val) = v.take() {
                if t.is_never() || self.p.ty.is_zst(t) {
                    if !(val.len() == 1 && val[0].kids.is_empty()) {
                        self.emit_all(val);
                    }
                } else {
                    let n = self.decl_temp(t, Some(val))?;
                    *v = Some(vec![leaf(n)]);
                }
            }
            let ds = self.drop_stmts(drops)?;
            self.emit_all(ds);
            // (a frame in a loop: made again in the next round, or not)
            for d in drops.iter().filter(|d| !d.gone) {
                if let Some(f) = &d.flag {
                    self.emit_all(vec![leaf(f.clone()), leaf("="), leaf("0")]);
                }
            }
        }
        Ok(())
    }

    // a temporary made for a place (a.borrow_mut().push(x)'s RefMut): dropped
    // at the end of its temporary scope, if that scope is one entered here
    // (else not at all, as before); made deeper than that scope's start: a
    // live flag, declared at the function's top
    fn temp_drop(&mut self, e: ExprId, n: &str, t: Ty<'tcx>) -> Res<()> {
        if !self.p.ty.needs_drop(t) {
            return Ok(());
        }
        if std::env::var_os("FFRX_TEMPS").is_some() {
            eprintln!("ffrx temps: {} {} of {}: {:?} frames {:?}", self.name, n, self.temps.len(), self.temps.get(e.as_usize()), self.tframes.iter().map(|f| f.sc).collect::<Vec<_>>());
        }
        let Some(Some(sc)) = self.temps.get(e.as_usize()).copied() else { return Ok(()) };
        let Some(fi) = self.tframes.iter().rposition(|f| f.sc == sc) else { return Ok(()) };
        let flag = if self.depth > self.tframes[fi].depth {
            let f = self.fresh(&format!("{} live", n));
            self.stmts[0].insert(0, node(format!("{}:", f), vec![leaf("u8"), leaf("0")]));
            self.emit_all(vec![leaf(f.clone()), leaf("="), leaf("1")]);
            Some(f)
        } else {
            None
        };
        let d = Drop1 { name: n.to_string(), ty: t, flag, gone: false, shell: false, parts: vec![] };
        match self.tframes[fi].at {
            Some(i) => self.scopes[i].drops.push(d),
            None => self.tframes[fi].pending.push(d),
        }
        Ok(())
    }

    // a temporary moved out of (into a binding, or a field of it read by
    // value): not dropped
    fn temp_moved(&mut self, n: &str) {
        let in_pending = self.tframes.iter().any(|f| f.pending.iter().any(|d| d.name == n));
        let d = if in_pending {
            self.tframes.iter_mut().rev().flat_map(|f| f.pending.iter_mut()).find(|d| d.name == n)
        } else {
            self.drop_entry(n)
        };
        let f = match d {
            Some(d) => match d.flag.clone() {
                Some(f) => f,
                None => {
                    d.gone = true;
                    return;
                }
            },
            None => return,
        };
        self.emit_all(vec![leaf(f), leaf("="), leaf("0")]);
    }

    // *b moved out of a Box local b (let x = *b; call_once(*self, ..)): b
    // keeps only its deallocation
    fn box_moved(&mut self, e: ExprId) {
        let ex = strip_scope(self.thir, e);
        let ExprKind::Deref { arg } = self.thir[ex].kind else { return };
        let a = strip_scope(self.thir, arg);
        let ExprKind::VarRef { id } = self.thir[a].kind else { return };
        let t = self.ety(ex);
        if !self.ety(a).is_box() || !self.p.ty.needs_drop(t) || (t.is_sized(self.tcx(), self.p.ty.env) && self.tcx().type_is_copy_modulo_regions(self.p.ty.env, t)) {
            return;
        }
        // moved in a branch or a loop: the contents' live flag (as a part's,
        // [Box]); on the straight way without one: the box is a shell
        let straight = self.decl_depth.get(&id).map(|d| *d == self.depth).unwrap_or(false);
        if !straight {
            self.parts_moved.insert((id, vec![PProj::Box]));
        }
        let Some(n) = self.locals.get(&id).cloned() else { return };
        let Some(d) = self.drop_entry(&n) else { return };
        match d.parts.iter().find(|(p, _)| *p == [PProj::Box]).map(|(_, f)| f.clone()) {
            Some(Some(f)) => self.emit_all(vec![leaf(f), leaf("="), leaf("0")]),
            Some(None) => {}
            None if straight => d.shell = true,
            None => {}
        }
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
        // a part moved in a branch or a loop: its live flag
        let mut wp: Vec<Vec<PProj>> = self.will_part.iter().filter(|(v, _)| *v == var).map(|(_, p)| p.clone()).collect();
        wp.sort_by_key(|p| format!("{:?}", p));
        let mut parts = Vec::new();
        for pp in wp {
            let f = self.fresh(&format!("{} live", name));
            self.emit(node(format!("{}:", f), vec![leaf("u8"), leaf("1")]));
            parts.push((pp, Some(f)));
        }
        self.scopes.last_mut().unwrap().drops.push(Drop1 { name, ty: t, flag, gone: false, shell: false, parts });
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
            let calls = if !x.parts.is_empty() {
                self.part_drop(Place::Path(x.name.clone(), vec![]), x.ty, &x.parts)?
            } else {
                let g = if x.shell { self.p.drop_impl(x.ty)? } else { self.p.glue(x.ty)? };
                if self.p.ty.is_zst(x.ty) {
                    vec![node(g, vec![self.p.ty.dangling_ptr(x.ty)?])]
                } else {
                    vec![node(g, vec![leaf(x.name.clone()), leaf("& address")])]
                }
            };
            match &x.flag {
                Some(f) => {
                    if !calls.is_empty() {
                        let mut k = vec![leaf(f.clone())];
                        k.extend(calls);
                        out.push(node("if", k));
                    }
                }
                None => out.extend(calls),
            }
        }
        Ok(out)
    }

    // the drop of a local some of whose parts were moved out: the other
    // parts' (a Box's deallocation after its contents'), as rustc's
    // elaborated drops; a part moved in a branch behind its live flag
    fn part_drop(&mut self, pl: Place, t: Ty<'tcx>, parts: &[(Vec<PProj>, Option<String>)]) -> Res<Vec<Node>> {
        let mut whole: Vec<Option<String>> = parts.iter().filter(|(p, _)| p.is_empty()).map(|(_, f)| f.clone()).collect();
        if whole.iter().any(|f| f.is_none()) || !self.p.ty.needs_drop(t) {
            return Ok(vec![]);
        }
        let rest: Vec<(Vec<PProj>, Option<String>)> = parts.iter().filter(|(p, _)| !p.is_empty()).cloned().collect();
        let mut out = Vec::new();
        if rest.is_empty() {
            out.push(node(self.p.glue(t)?, self.addr(pl.clone())));
        } else if t.is_box() {
            let inner: Vec<(Vec<PProj>, Option<String>)> = rest.iter().filter(|(p, _)| p[0] == PProj::Box).map(|(p, f)| (p[1..].to_vec(), f.clone())).collect();
            if inner.len() != rest.len() {
                return Err("not yet: a part of a Box moved, not its contents'".into());
            }
            let bt = t.boxed_ty().ok_or("a box without its type")?;
            let dpl = self.box_deref(pl.clone(), t)?;
            out.extend(self.part_drop(dpl, bt, &inner)?);
            out.push(node(self.p.drop_impl(t)?, self.addr(pl.clone())));
        } else {
            let ok = match t.kind() {
                ty::Adt(adt, _) => adt.is_struct() && !adt.has_dtor(self.tcx()),
                ty::Tuple(..) | ty::Closure(..) => true,
                _ => false,
            };
            if !ok {
                return Err(format!("not yet: a part moved out of {}", show(t)));
            }
            let fl = self.p.ty.fields(t, 0)?;
            let mut fs: Vec<(usize, Ty<'tcx>, bool)> = fl.iter().filter_map(|f| Some((f.idx?, f.ty?, false))).collect();
            fs.extend(self.p.ty.zst_drop_fields(t, 0)?.into_iter().map(|(i, ft)| (i, ft, true)));
            fs.sort_by_key(|f| f.0);
            for (i, ft, zst) in fs {
                if !self.p.ty.needs_drop(ft) {
                    continue;
                }
                let sub: Vec<(Vec<PProj>, Option<String>)> = rest.iter().filter(|(p, _)| p[0] == PProj::Field(0, i as u32)).map(|(p, f)| (p[1..].to_vec(), f.clone())).collect();
                if zst {
                    // a ZST field that needs a drop: its glue of a dangling
                    // address unless it was moved (behind its flag when moved
                    // in a branch)
                    let g = node(self.p.glue(ft)?, vec![self.p.ty.dangling_ptr(ft)?]);
                    if sub.iter().any(|(p, _)| !p.is_empty()) {
                        return Err(format!("not yet: a part of a ZST field moved ({})", show(ft)));
                    }
                    match sub.first() {
                        None => out.push(g),
                        Some((_, None)) => {}
                        Some((_, Some(f))) => out.push(node("if", vec![leaf(f.clone()), g])),
                    }
                    continue;
                }
                let Some(fpl) = self.field_place(pl.clone(), t, VariantIdx::from_u32(0), FieldIdx::from_usize(i))? else { continue };
                if sub.is_empty() {
                    out.push(node(self.p.glue(ft)?, self.addr(fpl)));
                } else {
                    out.extend(self.part_drop(fpl, ft, &sub)?);
                }
            }
        }
        // the whole moved in a branch: all of it behind that flag
        if let Some(Some(f)) = whole.pop() {
            if out.is_empty() {
                return Ok(out);
            }
            let mut k = vec![leaf(f)];
            k.extend(out);
            return Ok(vec![node("if", k)]);
        }
        Ok(out)
    }

    // *b of a Box b's place: its pointer, field 0 down to the raw pointer
    // (Box(Unique(NonNull(*const T)), A))
    fn box_deref(&mut self, mut pl: Place, at: Ty<'tcx>) -> Res<Place> {
        let tcx = self.tcx();
        let mut t = at;
        while let ty::Adt(adt, args) = t.kind() {
            let ft = adt.non_enum_variant().fields[FieldIdx::from_u32(0)].ty(tcx, args);
            let ft = crate::types::unpat(tcx.normalize_erasing_regions(self.p.ty.env, ft));
            pl = self.field_place(pl, t, VariantIdx::from_u32(0), FieldIdx::from_u32(0))?.ok_or("a box without a pointer")?;
            t = ft;
        }
        let v = self.pval(pl);
        if self.p.ty.is_fat_ptr(t) {
            let n = match v.as_slice() {
                [x] if self.is_path(x) => v,
                _ => vec![leaf(self.decl_temp(t, Some(v))?)],
            };
            return Ok(Place::Deref(n));
        }
        Ok(Place::Deref(v))
    }

    // a place expression that is a part of a local (fields, a Box's
    // deref): the local and the steps
    fn part_path(&self, e: ExprId) -> Option<(LocalVarId, Vec<PProj>)> {
        let mut steps = Vec::new();
        let mut x = e;
        let id = loop {
            match &self.thir[x].kind {
                ExprKind::Scope { value, .. } => x = *value,
                ExprKind::Field { lhs, variant_index, name } => {
                    steps.push(PProj::Field(variant_index.as_u32(), name.as_u32()));
                    x = *lhs;
                }
                ExprKind::Deref { arg } if self.ety(*arg).is_box() => {
                    steps.push(PProj::Box);
                    x = *arg;
                }
                ExprKind::VarRef { id } => break *id,
                _ => return None,
            }
        };
        steps.reverse();
        Some((id, steps))
    }

    // a part of a local moved out (let n = c.next; c a Box<Cell>): left out
    // of the local's drop; moved in a branch: its live flag cleared
    fn part_moved(&mut self, e: ExprId) -> Res<()> {
        let Some((id, steps)) = self.part_path(e) else { return Ok(()) };
        if steps.is_empty() || steps == [PProj::Box] {
            return Ok(()); // the local itself, or *b (box_moved)
        }
        let Some(n) = self.locals.get(&id).cloned() else { return Ok(()) };
        let straight = self.decl_depth.get(&id).map(|d| *d == self.depth).unwrap_or(false);
        if !straight {
            self.parts_moved.insert((id, steps.clone()));
        }
        let Some(d) = self.drop_entry(&n) else { return Ok(()) };
        match d.parts.iter().find(|(p, _)| *p == steps).map(|(_, f)| f.clone()) {
            Some(Some(f)) => self.emit_all(vec![leaf(f), leaf("="), leaf("0")]),
            Some(None) => {}
            None if straight => d.parts.push((steps, None)),
            None => {}
        }
        Ok(())
    }

    // return v: v first into returned, then the drops of every scope
    fn ret(&mut self, v: Option<Vec<Node>>) -> Res<()> {
        let all: Vec<Drop1<'tcx>> = self
            .scopes
            .iter()
            .flat_map(|s| s.drops.iter().cloned())
            .collect();
        let drops = self.drop_stmts(&all)?;
        let rt = self.rt.ok_or("a return outside a body")?;
        let v = match v {
            Some(v) if matches!(rt.kind(), ty::Array(..)) => Some(self.arr_out(v, rt)?),
            v => v,
        };
        if let Some(a) = self.sret.clone() {
            // the result into the caller's place (by memcpy from a place),
            // then the drops
            if let Some(v) = v {
                match self.src_addr(&v) {
                    Some(s) => {
                        let size = self.p.ty.size_align(rt)?.0;
                        self.emit(node("memcpy", vec![leaf(a), s, leaf(size.to_string())]));
                    }
                    None => {
                        let mut x = vec![node(":", vec![leaf(a), leaf("* pointer")]), leaf("=")];
                        x.extend(one(v));
                        self.emit_all(x);
                    }
                }
            }
            self.emit_all(drops);
            self.emit(leaf("return"));
            return Ok(());
        }
        match v {
            Some(v) if !drops.is_empty() => {
                let mut k = self.p.ty.ret_run(rt)?;
                k.extend(v);
                let n = self.fresh("returned");
                self.emit(node(format!("{}:", n), k));
                self.emit_all(drops);
                self.emit(node("return", vec![leaf(n)]));
            }
            Some(v) => self.emit(node("return", v)),
            None if !self.p.ty.is_zst(rt) && !rt.is_never() && !matches!(self.p.ty.run(rt)?.as_slice(), [x] if x.is("void")) => {
                // no value where one is due: the end after a diverging body
                // (a return before it, a param that is uninhabited): a zero
                // of the type, as the C layer has no bare return there
                self.emit_all(drops);
                let ends = matches!(self.stmts.last().and_then(|s| s.last()), Some(x) if x.is("return"));
                if !ends {
                    let n = self.decl_temp(rt, None)?;
                    self.emit(node("return", vec![leaf(n)]));
                }
            }
            None => {
                self.emit_all(drops);
                self.emit(leaf("return"));
            }
        }
        Ok(())
    }

    // an expression as a statement: its value goes
    fn stmt_expr(&mut self, e: ExprId) -> Res<()> {
        let t = self.ety(e);
        let is_call = matches!(self.thir[strip_scope(self.thir, e)].kind, ExprKind::Call { .. });
        if self.p.ty.is_zst(t) && self.p.ty.needs_drop(t) && !t.is_never() {
            // a ZST with a Drop no one takes (guard(); g; let _ = guard()):
            // dropped at once, its glue of a dangling address
            if let Some(v) = self.value(e)? {
                self.emit_all(v);
            }
            let g = self.p.glue(t)?;
            let d = self.p.ty.dangling_ptr(t)?;
            self.emit(node(g, vec![d]));
            return Ok(());
        }
        if is_call && !self.p.ty.is_zst(t) && self.p.ty.needs_drop(t) {
            // a call's value no one takes (String's Drain drop: self_vec.drain(a..b);
            // let _ = f()): dropped at once, as rustc's
            if let Some(v) = self.value(e)? {
                let n = self.decl_temp(t, Some(v))?;
                let ds = self.drop_stmts(&[Drop1 { name: n, ty: t, flag: None, gone: false, shell: false, parts: vec![] }])?;
                self.emit_all(ds);
            }
            return Ok(());
        }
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
    // a scope of its own in nested statements (a match arm's, an if let's
    // then): the bindings' drops at its end, in its C block
    fn scoped<F: FnOnce(&mut Self) -> Res<()>>(&mut self, f: F) -> Res<Vec<Node>> {
        self.nested(|s| {
            s.scopes.push(Scope { drops: vec![], lp: None, is_loop: false, end: None, next: None });
            let r = f(s);
            let sc = s.scopes.pop().unwrap();
            r?;
            let ds = s.drop_stmts(&sc.drops)?;
            s.emit_all(ds);
            Ok(())
        })
    }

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
        let nframes = self.tframes.len();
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
                self.put_dest(d, val)?;
            }
        }
        let sc = self.scopes.pop().unwrap();
        self.tframes.truncate(nframes);
        let ds = self.drop_stmts(&sc.drops)?;
        self.emit_all(ds);
        Ok(v)
    }

    fn stmt(&mut self, s: StmtId) -> Res<()> {
        match &self.thir[s].kind {
            StmtKind::Expr { expr, scope } => {
                let expr = *expr;
                let unit = self.tcx().types.unit;
                self.in_frame(*scope, unit, |s| s.stmt_expr(expr).map(|_| None)).map(|_| ())
            }
            StmtKind::Let { init_scope, remainder_scope, .. } => {
                // the temporaries of its initializer: dropped at its end, or
                // (extended: let r = &make();) at the block's
                let (init_scope, remainder_scope) = (*init_scope, *remainder_scope);
                let at = self.scopes.len() - 1;
                self.tframes.push(TFrame { sc: remainder_scope, at: Some(at), depth: self.depth, pending: vec![] });
                self.in_let_frame(init_scope, |x| x.let_stmt(s))
            }
        }
    }

    fn let_stmt(&mut self, s: StmtId) -> Res<()> {
        match &self.thir[s].kind {
            StmtKind::Expr { .. } => Err("a let of no let".into()),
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
                        // a ZST with a Drop (std's UnlockOnDrop of
                        // spin_lock_in_setup): the binding owns it, a u8 for
                        // its name, its drop at the scope's end (else
                        // SPIN_LOCK stays held: the next thread's setup
                        // pauses for ever)
                        if self.p.ty.needs_drop(t) {
                            if mode.0 != rustc_ast::ByRef::No {
                                return Err(format!("not yet: a ref binding of a ZST that needs a drop ({})", show(t)));
                            }
                            if let Some(i) = initializer {
                                if let Some(v) = self.value(*i)? {
                                    self.emit_all(v);
                                }
                            }
                            let n = self.decl_temp(self.tcx().types.u8, None)?;
                            self.locals.insert(*var, n.clone());
                            self.own(*var, n, t);
                            return Ok(());
                        }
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
                                let v = self.value(*i)?;
                                // a fresh temp's value (a call's, an sret's, a
                                // match's) no one owns yet: the binding is it
                                if let Some([x]) = v.as_deref()
                                    && x.kids.is_empty()
                                    && self.is_path(x)
                                {
                                    let r = x.content_str();
                                    if r.strip_prefix("t ").is_some_and(|k| k.parse::<u32>().is_ok())
                                        && !self.rv_temps.contains(&r)
                                        && self.drop_entry(&r).is_none()
                                        && !self.locals.values().any(|l| *l == r)
                                    {
                                        self.locals.insert(*var, r.clone());
                                        self.own(*var, r, t);
                                        return Ok(());
                                    }
                                }
                                // a big one from a place: memcpy
                                if let Some(v) = &v
                                    && self.big_copy(t)?.is_some()
                                    && self.src_addr(v).is_some()
                                {
                                    let n = self.fresh(&name.to_string());
                                    self.copy_decl(&n, t, v)?;
                                    self.locals.insert(*var, n.clone());
                                    self.own(*var, n, t);
                                    return Ok(());
                                }
                                v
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
                    self.emit_fill(&n);
                    self.locals.insert(*var, n.clone());
                    if initializer.is_some() {
                        self.own(*var, n, t);
                    } else if self.p.ty.needs_drop(t) {
                        // a later initialized local (let x; .. x = v): its live
                        // flag starts 0, the assignment sets it (Assign's flag case)
                        let f = self.fresh(&format!("{} live", n));
                        self.emit(node(format!("{}:", f), vec![leaf("u8"), leaf("0")]));
                        self.flags.insert(*var, f.clone());
                        self.decl_depth.insert(*var, self.depth);
                        self.scopes.last_mut().unwrap().drops.push(Drop1 { name: n, ty: t, flag: Some(f), gone: false, shell: false, parts: vec![] });
                    }
                    return Ok(());
                }
                if matches!(pattern.kind, PatKind::Wild) {
                    if let Some(i) = initializer {
                        // let _ = a: a place is not moved (a stays, dropped at
                        // its scope's end); a value (let _ = f()) is dropped now
                        let k = &self.thir[strip_scope(self.thir, *i)].kind;
                        if matches!(k, ExprKind::VarRef { .. } | ExprKind::UpvarRef { .. } | ExprKind::Field { .. } | ExprKind::Deref { .. } | ExprKind::Index { .. }) {
                            let _ = self.place(*i)?;
                        } else {
                            self.stmt_expr(*i)?;
                        }
                    }
                    return Ok(());
                }
                let Some(i) = initializer else {
                    // let (a, b); its bindings declared, initialized later
                    return self.declare_later(pattern);
                };
                let pl = self.place(*i)?;
                self.bind(pattern, pl)
            }
        }
    }

    // the bindings of a let without a value (let (a, b);): each a zeroed
    // local, one that needs a drop with a live flag at 0 (Assign sets it)
    fn declare_later(&mut self, pat: &Pat<'tcx>) -> Res<()> {
        match &pat.kind {
            PatKind::Wild => Ok(()),
            PatKind::Binding { name, mode, var, ty, subpattern: None, .. } if mode.0 == rustc_ast::ByRef::No => {
                let t = self.mono(*ty);
                if self.p.ty.is_zst(t) {
                    if self.p.ty.needs_drop(t) {
                        return Err(format!("not yet: a let without a value of a ZST that needs a drop ({})", show(t)));
                    }
                    return Ok(());
                }
                let n = self.fresh(&name.to_string());
                let mut k = self.p.ty.run(t)?;
                k.push(self.zero(t));
                self.emit(node(format!("{}:", n), k));
                self.locals.insert(*var, n.clone());
                if self.p.ty.needs_drop(t) {
                    let f = self.fresh(&format!("{} live", n));
                    self.emit(node(format!("{}:", f), vec![leaf("u8"), leaf("0")]));
                    self.flags.insert(*var, f.clone());
                    self.decl_depth.insert(*var, self.depth);
                    self.scopes.last_mut().unwrap().drops.push(Drop1 { name: n, ty: t, flag: Some(f), gone: false, shell: false, parts: vec![] });
                }
                Ok(())
            }
            PatKind::Leaf { subpatterns } => {
                for fp in subpatterns {
                    self.declare_later(&fp.pattern)?;
                }
                Ok(())
            }
            _ => Err("not yet: a pattern without a value".into()),
        }
    }

    // a binding by value that needs a drop, of a place (n its copy): the
    // binding owns it, and the place is moved
    fn bind_moved(&mut self, var: LocalVarId, name: &str, n: String, t: Ty<'tcx>, pl: &Place) -> Res<()> {
        // a move out of a temp made for its place (for's
        // `mut iter` of the iterator): the binding owns it
        match pl {
            Place::Path(r, _) if self.rv_temps.contains(r) => {
                self.own(var, n.clone(), t);
                self.temp_moved(&r.clone());
            }
            // out of a local (Option::unwrap's match self { Some(val) .. }):
            // the binding owns it, the local is moved (its live
            // flag cleared; one on the straight way: nothing left
            // to drop). A partial move leaks the local's other parts.
            Place::Path(r, _) if self.locals.iter().any(|(_, x)| x == r) => {
                let id = *self.locals.iter().find(|(_, x)| *x == r).unwrap().0;
                let straight = self.decl_depth.get(&id).map(|d| *d == self.depth).unwrap_or(false);
                if !straight {
                    self.moved.insert(id);
                }
                if let Some(f) = self.flags.get(&id).cloned() {
                    self.emit_all(vec![leaf(f), leaf("="), leaf("0")]);
                } else if straight {
                    let rn = r.clone();
                    if let Some(d) = self.drop_entry(&rn) {
                        d.gone = true;
                    }
                }
                self.own(var, n.clone(), t);
            }
            _ => {
                let what = match &pl { Place::Path(r, _) => format!("path {}", r), Place::Deref(v) => format!("deref {:?}", v.first().map(|x| x.content_str())) };
                return Err(format!("not yet: a binding ({}) that moves out of a place ({})", name, what));
            }
        }
        Ok(())
    }

    // the bindings of an irrefutable pattern (or a matched one) on a place
    fn bind(&mut self, pat: &Pat<'tcx>, pl: Place) -> Res<()> {
        match &pat.kind {
            PatKind::Wild | PatKind::Constant { .. } | PatKind::Range(_) | PatKind::Missing | PatKind::Never => Ok(()),
            PatKind::Binding { name, mode, var, ty, subpattern, .. } => {
                let t = self.mono(*ty);
                if !self.p.ty.is_zst(t) && mode.0 == rustc_ast::ByRef::No && matches!(t.kind(), ty::Array(..)) {
                    // a C array copies by memcpy, not by a declaration
                    let src = self.addr(pl.clone());
                    let n = self.fresh(&name.to_string());
                    let mut k = self.p.ty.run(t)?;
                    k.push(node(":", vec![]));
                    self.emit(node(format!("{}:", n), k));
                    let size = self.p.ty.size_align(t)?.0;
                    self.emit(node("memcpy", vec![node(":", vec![leaf(n.clone()), leaf("& address")]), wrap(src), leaf(size.to_string())]));
                    self.locals.insert(*var, n.clone());
                    if self.p.ty.needs_drop(t) {
                        // (Result<[Vec<_>; 8], _>::unwrap's Ok(t) => t)
                        self.bind_moved(*var, &name.to_string(), n.clone(), t, &pl)?;
                    }
                } else if self.p.ty.is_zst(t) && mode.0 == rustc_ast::ByRef::No && self.p.ty.needs_drop(t) {
                    return Err(format!("not yet: a pattern's binding of a ZST that needs a drop ({})", show(t)));
                } else if !self.p.ty.is_zst(t) && mode.0 == rustc_ast::ByRef::No && matches!(&pl, Place::Path(r, st) if st.is_empty() && self.rv_temps.contains(r)) {
                    // the whole of a temp made for this value (let core =
                    // match ..., let x = f()): the binding is that temp, no
                    // copy of it (the temp is the binding's from here on: a
                    // local, no more a temp)
                    let Place::Path(r, _) = &pl else { unreachable!() };
                    let r = r.clone();
                    self.locals.insert(*var, r.clone());
                    if self.p.ty.needs_drop(t) {
                        self.temp_moved(&r);
                        self.own(*var, r.clone(), t);
                    }
                    self.rv_temps.remove(&r);
                } else if !self.p.ty.is_zst(t) {
                    let v = if mode.0 != rustc_ast::ByRef::No { self.addr(pl.clone()) } else { self.pval(pl.clone()) };
                    let n = self.fresh(&name.to_string());
                    if mode.0 == rustc_ast::ByRef::No && self.copy_decl(&n, t, &v)? {
                        // (a big one by memcpy)
                    } else {
                        let mut k = self.p.ty.run(t)?;
                        k.extend(v);
                        self.emit(node(format!("{}:", n), k));
                    }
                    self.locals.insert(*var, n.clone());
                    if mode.0 == rustc_ast::ByRef::No && self.p.ty.needs_drop(t) {
                        self.bind_moved(*var, &name.to_string(), n.clone(), t, &pl)?;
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
                    // a ZST field has no place: a by-ref binding of it
                    // (derive(Debug)'s Err(__self_0) of an Err(())) a dangling one
                    let fpl = match fpl { Some(p) => p, None => Place::Deref(self.dangling(self.mono(fp.pattern.ty))?) };
                    self.bind(&fp.pattern, fpl)?;
                }
                Ok(())
            }
            PatKind::Leaf { subpatterns } => {
                let t = self.mono(pat.ty);
                for fp in subpatterns {
                    let fpl = self.field_place(pl.clone(), t, VariantIdx::from_u32(0), fp.field)?;
                    // a ZST field has no place: a by-ref binding of it
                    // (derive(Debug)'s Err(__self_0) of an Err(())) a dangling one
                    let fpl = match fpl { Some(p) => p, None => Place::Deref(self.dangling(self.mono(fp.pattern.ty))?) };
                    self.bind(&fp.pattern, fpl)?;
                }
                Ok(())
            }
            PatKind::Or { pats } => {
                // the bindings of an or-pattern (A(x) | B(x)): declared once,
                // zeroed; each alternative's test, and if it is the first that
                // matches, its bindings into them (the body names the first
                // alternative's)
                let mut names = Vec::new();
                pats[0].walk_always(|p| {
                    if let PatKind::Binding { name, var, ty, .. } = &p.kind {
                        names.push((*name, *var, *ty));
                    }
                });
                if names.is_empty() {
                    return Ok(());
                }
                let mut shared: HashMap<rustc_span::Symbol, String> = HashMap::new();
                for (name, var, ty) in &names {
                    let t = self.mono(*ty);
                    if self.p.ty.is_zst(t) && !self.p.ty.needs_drop(t) {
                        continue;
                    }
                    if self.p.ty.needs_drop(t) || matches!(t.kind(), ty::Array(..)) {
                        return Err("not yet: an or-pattern's binding that needs a drop or is an array".into());
                    }
                    let n = self.decl_temp(t, None)?;
                    shared.insert(*name, n.clone());
                    self.locals.insert(*var, n);
                }
                let done = self.decl_temp(self.tcx().types.u8, None)?;
                for p in pats.iter() {
                    let c = self.test(p, pl.clone())?;
                    let pl2 = pl.clone();
                    let stm = self.nested(|s| {
                        s.bind(p, pl2)?;
                        let mut alt = Vec::new();
                        p.walk_always(|q| {
                            if let PatKind::Binding { name, var, .. } = &q.kind {
                                alt.push((*name, *var));
                            }
                        });
                        for (name, var) in alt {
                            if let Some(n) = shared.get(&name) {
                                if let Some(x) = s.locals.get(&var).cloned() && &x != n {
                                    s.emit_all(vec![leaf(n.clone()), leaf("="), leaf(x)]);
                                }
                                s.locals.insert(var, n.clone());
                            }
                        }
                        s.emit_all(vec![leaf(done.clone()), leaf("="), leaf("1")]);
                        Ok(())
                    })?;
                    let mut k = vec![leaf("!"), leaf(done.clone())];
                    if let Some(c) = c {
                        k.push(leaf("&&"));
                        k.extend(one(c));
                    }
                    k.extend(stm);
                    self.emit(node("if", k));
                }
                Ok(())
            }
            PatKind::Slice { prefix, slice, suffix } | PatKind::Array { prefix, slice, suffix } => {
                let t = self.mono(pat.ty);
                if let Some(sp) = slice.as_deref() && !matches!(sp.kind, PatKind::Wild) {
                    // `rest @ ..` of a slice: the subslice, a fat pointer of its own
                    let ty::Slice(e) = t.kind() else { return Err("not yet: a binding of an array pattern's rest".into()) };
                    let (len, base) = self.elems(pl.clone(), t)?;
                    let first = self.extend_index(base, vec![leaf(prefix.len().to_string())]);
                    let mut c = vec![node("cast", { let mut r = self.p.ty.run(*e)?; r.push(leaf("* pointer")); r })];
                    c.extend(one(self.addr(first)));
                    let mut n = len;
                    n.push(leaf("-"));
                    n.push(leaf((prefix.len() + suffix.len()).to_string()));
                    let fat = self.decl_temp(Ty::new_imm_ptr(self.tcx(), t), Some(vec![node(":", c), node(":", n)]))?;
                    self.bind(sp, Place::Deref(vec![leaf(fat)]))?;
                }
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
                let tcx = self.tcx();
                let bytes_ty = |t: Ty<'tcx>| t.is_str() || matches!(t.kind(), ty::Slice(e) if *e == tcx.types.u8);
                let by_ref = matches!(t.kind(), ty::Ref(_, inner, _) if bytes_ty(*inner));
                if by_ref || bytes_ty(t) {
                    // "push" => ..: its len, then its bytes by memcmp; a str
                    // place (a string deref pattern) is a fat pointer's pointee
                    // (raw bytes are read of a &str's or &[u8]'s value: a str's as one)
                    let rv = if by_ref { *value } else { ty::Value { ty: Ty::new_imm_ref(tcx, tcx.lifetimes.re_static, t), valtree: value.valtree } };
                    let b = rv.try_to_raw_bytes(tcx).ok_or_else(|| format!("not yet: the bytes of a constant pattern of {}", show(t)))?;
                    let fv = if by_ref {
                        self.pval(pl)
                    } else {
                        match pl {
                            Place::Deref(fv) => fv,
                            _ => return Err(format!("not yet: a {} pattern not behind an address", show(t))),
                        }
                    };
                    let ft = if by_ref { t } else { Ty::new_imm_ptr(tcx, t) };
                    let fat = match fv.as_slice() {
                        [x] if self.is_path(x) => x.clone(),
                        _ => leaf(self.decl_temp(ft, Some(fv.clone()))?),
                    };
                    let mut l = fat.clone();
                    l.kids.push(leaf("len"));
                    let mut c = vec![l, leaf("=="), leaf(b.len().to_string())];
                    if !b.is_empty() {
                        let mut p = fat;
                        p.kids.push(leaf("ptr"));
                        let lit = match std::str::from_utf8(b) {
                            Ok(s) if s.len() <= 255 && !s.contains('\0') => node(":", vec![node("cast", vec![leaf("u8"), leaf("* pointer")]), text_leaf(s)]),
                            _ => {
                                let g = self.p.lit_global(&self.name.clone(), b)?;
                                node(":", vec![leaf(g), leaf("& address")])
                            }
                        };
                        let vp = |x: Node| node(":", vec![node("cast", vec![leaf("void"), leaf("* pointer")]), x]);
                        c.push(leaf("&&"));
                        c.push(node(":", vec![node("memcmp", vec![vp(p), vp(lit), leaf(b.len().to_string())]), leaf("=="), leaf("0")]));
                    }
                    return Ok(Some(c));
                }
                let bits = value
                    .try_to_bits(self.tcx(), self.p.ty.env)
                    .ok_or_else(|| format!("not yet: the constant pattern of {}", show(t)))?;
                let n = self.int_node(bits, t);
                { let pv = self.pval(pl); Some(self.cmp_vals("==", pv, vec![n], t)) }
            }
            PatKind::Range(r) => {
                let t = self.mono(pat.ty);
                let mut c = None;
                if let Some(lo) = r.lo.as_finite() {
                    let b = lo.to_leaf().to_bits_unchecked();
                    let n = self.int_node(b, t);
                    let pv = self.pval(pl.clone());
                    c = Some(self.cmp_vals(">=", pv, vec![n], t));
                }
                if let Some(hi) = r.hi.as_finite() {
                    let b = hi.to_leaf().to_bits_unchecked();
                    let n = self.int_node(b, t);
                    let pv = self.pval(pl);
                    let v = self.cmp_vals(if r.end == rustc_hir::RangeEnd::Included { "<=" } else { "<" }, pv, vec![n], t);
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
                    // one variant in the layout (the others uninhabited, as
                    // ControlFlow<NeverShortCircuitResidual, ()>'s Break): only
                    // that one matches
                    None => match self.p.ty.layout(t)?.variants {
                        rustc_abi::Variants::Single { index } if index != *variant_index => Some(vec![leaf("0")]),
                        rustc_abi::Variants::Empty => Some(vec![leaf("0")]),
                        _ => None,
                    },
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
                // one item: an && after it (a tuple's next field) must not
                // bind tighter than this ||
                c.map(|v| if v.len() > 1 { vec![node(":", v)] } else { v })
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
                // `rest @ ..`: a binding of a wild (its subslice matches always)
                let wild = |p: &Pat<'tcx>| matches!(p.kind, PatKind::Wild);
                if let Some(sp) = slice.as_deref()
                    && !matches!(&sp.kind, PatKind::Wild | PatKind::Binding { subpattern: None, .. })
                    && !matches!(&sp.kind, PatKind::Binding { subpattern: Some(sub), .. } if wild(sub))
                {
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

    fn const_value(&mut self, v: rustc_middle::mir::ConstValue, t: Ty<'tcx>, owner: &str) -> Res<Option<Vec<Node>>> {
        use rustc_middle::mir::interpret::Scalar;
        use rustc_middle::mir::ConstValue;
        if self.p.ty.is_zst(t) {
            return Ok(None);
        }
        match v {
            ConstValue::ZeroSized => Ok(None),
            ConstValue::Scalar(Scalar::Int(i)) if t.is_floating_point() => {
                let size = self.p.ty.size_align(t)?.0;
                let (neg, lit) = consts::float_item(i.to_bits_unchecked(), size).ok_or_else(|| format!("not yet: the float const {}", show(t)))?;
                Ok(Some(if neg { vec![node(":", vec![leaf("-"), leaf(lit)])] } else { vec![leaf(lit)] }))
            }
            // a struct (or a fieldless enum, a tuple) held as one scalar: its
            // bytes into a zeroed temp of its type (a bare number is no item of
            // a struct field: the item after it is then misread, RawVecInner's
            // cap: Cap::ZERO)
            ConstValue::Scalar(Scalar::Int(i))
                if matches!(t.kind(), ty::Adt(..) | ty::Tuple(..) | ty::Closure(..) | ty::Array(..))
                    && self.p.ty.run(t)?.last().is_some_and(|n| n.content != b"* pointer") =>
            {
                let size = i.size().bytes();
                let it = match size {
                    1 => self.tcx().types.u8,
                    2 => self.tcx().types.u16,
                    4 => self.tcx().types.u32,
                    8 => self.tcx().types.u64,
                    16 => self.tcx().types.u128,
                    _ => return Err(format!("not yet: a scalar const of {} bytes {}", size, show(t))),
                };
                let src = self.decl_temp(it, Some(vec![self.int_node(i.to_bits_unchecked(), it)]))?;
                let dn = self.decl_temp(t, None)?;
                self.emit(node("memcpy", vec![node(":", vec![leaf(dn.clone()), leaf("& address")]), node(":", vec![leaf(src), leaf("& address")]), leaf(size.to_string())]));
                Ok(Some(vec![leaf(dn)]))
            }
            ConstValue::Scalar(Scalar::Int(i)) => Ok(Some(vec![self.int_node(i.to_bits_unchecked(), t)])),
            ConstValue::Slice { alloc_id, meta }
                if matches!(t.kind(), ty::Ref(_, s, _) if s.is_str())
                    && meta > 0
                    && meta <= 255
                    && std::str::from_utf8(self.tcx().global_alloc(alloc_id).unwrap_memory().inner().inspect_with_uninit_and_ptr_outside_interpreter(0..meta as usize)).is_ok_and(|s| !s.contains('\0')) =>
            {
                let a = self.tcx().global_alloc(alloc_id).unwrap_memory();
                let a = a.inner();
                let bytes = a.inspect_with_uninit_and_ptr_outside_interpreter(0..meta as usize);
                let s = std::str::from_utf8(bytes).map_err(|_| "a const text not UTF-8".to_string())?.to_string();
                let n = self.temp();
                let mut k = self.p.ty.run(t)?;
                k.push(node(":", vec![node("cast", vec![leaf("u8"), leaf("* pointer")]), text_leaf(&s)]));
                k.push(leaf(s.len().to_string()));
                self.emit(node(format!("{}:", n), k));
                Ok(Some(vec![leaf(n)]))
            }
            // held in memory (q7 c): its allocation's global
            ConstValue::Slice { alloc_id, meta } => {
                let ty::Ref(_, p, _) = t.kind() else { return Err(format!("not yet: a const slice {}", show(t))) };
                let elem = match p.kind() {
                    ty::Slice(e) => *e,
                    _ => self.tcx().types.u8,
                };
                let a = self.tcx().global_alloc(alloc_id).unwrap_memory();
                let ptr = if a.inner().size().bytes() == 0 {
                    leaf(self.p.ty.layout(elem)?.align.abi.bytes().to_string())
                } else {
                    let g = self.p.alloc_global(alloc_id, owner, Some(elem), 0)?;
                    let mut pr = if self.p.ty.is_zst(elem) { vec![leaf("void")] } else { self.p.ty.run(elem)? };
                    pr.push(leaf("* pointer"));
                    node(":", vec![node("cast", pr), node(":", vec![leaf(g.name), leaf("& address")])])
                };
                let n = self.temp();
                let mut k = self.p.ty.run(t)?;
                k.push(ptr);
                k.push(leaf(meta.to_string()));
                self.emit(node(format!("{}:", n), k));
                Ok(Some(vec![leaf(n)]))
            }
            ConstValue::Indirect { alloc_id, offset } => {
                let g = self.p.alloc_global(alloc_id, owner, Some(t), offset.bytes())?;
                if g.ty == Some(t) && offset.bytes() == 0 && !matches!(t.kind(), ty::Array(..)) {
                    return Ok(Some(vec![leaf(g.name)]));
                }
                let addr = self.mem_addr(&g.name, offset.bytes(), t)?;
                Ok(Some(vec![addr, leaf("* pointer")]))
            }
            ConstValue::Scalar(Scalar::Ptr(ptr, _)) => {
                // a struct of one pointer (LocalKey's fn, io::Error's
                // Repr(NonNull<()>)): a temp of it, the pointer set through
                // its fields (= of a pointer to a struct copies the pointee)
                let outer = t;
                let mut t = t;
                let mut path: Vec<Node> = Vec::new();
                while let ty::Adt(adt, _) = t.kind() && adt.is_struct() {
                    let fl = self.p.ty.fields(t, 0)?;
                    let nz: Vec<(Ty<'tcx>, String)> = fl.iter().filter_map(|f| f.ty.map(|x| (x, f.name.clone()))).filter(|(ft, _)| !self.p.ty.is_zst(*ft)).collect();
                    match nz.as_slice() {
                        [(ft, name)] => {
                            t = *ft;
                            path.push(leaf(name.clone()));
                        }
                        _ => break,
                    }
                }
                let wrapped = !path.is_empty();
                let (prov, at) = ptr.prov_and_relative_offset();
                let pointee = self.p.thin_pointee(t);
                let id = prov.alloc_id();
                let name = match self.tcx().global_alloc(id) {
                    rustc_middle::mir::interpret::GlobalAlloc::Memory(_) => self.p.alloc_global(id, owner, pointee, at.bytes())?.name,
                    _ => self.p.target(id, 0, pointee, owner)?.0,
                };
                let a = if at.bytes() == 0 {
                    node(":", vec![leaf(name), leaf("& address")])
                } else {
                    node(":", vec![node("cast", vec![leaf("u8"), leaf("* pointer")]), node(":", vec![leaf(name), leaf("& address")]), leaf("+"), leaf(at.bytes().to_string())])
                };
                let v = node(":", vec![node("cast", self.p.ty.run(t)?), a]);
                if wrapped {
                    let n = self.decl_temp(outer, None)?;
                    self.emit_all(vec![node(n.clone(), path), leaf("="), v]);
                    return Ok(Some(vec![leaf(n)]));
                }
                Ok(Some(vec![v]))
            }
            _ => Err(format!("not yet: a const {} held in memory", show(t))),
        }
    }

    // the address of a value of type t at off in a global: a cast of it
    fn mem_addr(&mut self, g: &str, off: u64, t: Ty<'tcx>) -> Res<Node> {
        let mut pr = self.p.ty.run(t)?;
        pr.push(leaf("* pointer"));
        let a = node(":", vec![leaf(g.to_string()), leaf("& address")]);
        let a = if off == 0 { a } else { node(":", vec![node("cast", vec![leaf("u8"), leaf("* pointer")]), a, leaf("+"), leaf(off.to_string())]) };
        Ok(node(":", vec![node("cast", pr), a]))
    }

    // an int literal as a node: ttpc takes a hex literal of 64 bits whose
    // value as an i64 fits an int (0xffffffff80000000 up) as that int, and
    // holds no literal past 64 bits (ttpc faults F-28): such a number of a 64-bit type
    // a cast of it, of a 128-bit type made of its two halves
    fn int_node(&self, bits: u128, t: Ty<'tcx>) -> Node {
        let size = self.p.ty.layout(t).map(|l| l.size.bits()).unwrap_or(64);
        let cast = |ty: &str, v: Node| node(":", vec![node("cast", vec![leaf(ty)]), v]);
        let risky = |x: u64| x >= 0xffff_ffff_8000_0000;
        if size == 128 && self.p.ty.word == 4 {
            // arm's u128 pair: halves u128 pair (lo, hi)
            let u = self.tcx().types.u64;
            return self.p.ty.pair_call("halves", false, vec![self.int_node(bits as u64 as u128, u), self.int_node((bits >> 64) as u64 as u128, u)]);
        }
        if size == 128 {
            let signed = matches!(t.kind(), ty::Int(_));
            if signed && (bits as i128) >= i64::MIN as i128 && (bits as i128) <= i32::MAX as i128 {
                return leaf(self.int_lit(bits, t));
            }
            if bits <= i32::MAX as u128 {
                return leaf(lit_u(bits));
            }
            let half = |x: u64| cast("u128", cast("u64", leaf(lit_u(x as u128))));
            let (hi, lo) = ((bits >> 64) as u64, bits as u64);
            let mut v = half(lo);
            if hi != 0 {
                v = node(":", vec![node(":", vec![half(hi), leaf("<<"), leaf("64")]), leaf("|"), v]);
            }
            return if signed { cast("i128", v) } else { v };
        }
        if size == 64 && !matches!(t.kind(), ty::Int(_)) && risky(bits as u64) {
            return cast("u64", leaf(lit_u(bits)));
        }
        leaf(self.int_lit(bits, t))
    }

    fn int_lit(&self, bits: u128, t: Ty<'tcx>) -> String {
        let signed = matches!(t.kind(), ty::Int(_));
        if signed {
            let size = self.p.ty.layout(t).map(|l| l.size.bits()).unwrap_or(64);
            let v = if size < 128 { ((bits << (128 - size)) as i128) >> (128 - size) } else { bits as i128 };
            if v < 0 {
                // (a negative leaf is a number of its own, signed: a hex one
                // of 64 bits would be unsigned long, 0 > i64::MIN false)
                if v >= i64::MIN as i128 { format!("-{}", -v) } else { format!("0x{:x}", bits & ((1u128 << size) - 1)) }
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
        if !t.is_sized(self.tcx(), self.p.ty.env) {
            // a custom DST's place is its fat pointer (Place::Deref of it): a
            // field through its ptr; the unsized tail a fat pointer of its own
            let Place::Deref(fat) = pl else { return Err(format!("not yet: a place of {} that is no pointer's", show(t))) };
            let fat = match fat.as_slice() {
                [x] if self.is_path(x) => fat,
                _ => {
                    let pt = Ty::new_imm_ptr(self.tcx(), t);
                    vec![leaf(self.decl_temp(pt, Some(fat))?)]
                }
            };
            let thin = self.field_of_value(fat.clone(), "ptr", t)?;
            let ft = match t.kind() {
                ty::Adt(adt, args) => adt.variant(v).fields[f].ty(self.tcx(), args),
                _ => return Err(format!("not yet: the fields of {}", show(t))),
            };
            let ft = crate::types::unpat(self.tcx().normalize_erasing_regions(self.p.ty.env, ft));
            if let ty::Dynamic(..) = self.tcx().struct_tail_for_codegen(ft, self.p.ty.env).kind() {
                // a dyn tail (or a struct of one): at its static offset
                // rounded up to the vtable's align (rustc's), with the vtable
                let off = self.p.ty.layout(t)?.fields.offset(f.as_usize()).bytes();
                let mut al = fat[0].clone();
                al.kids.extend([leaf("vtable"), leaf("align'")]);
                let up = node(":", vec![node(":", vec![node(":", vec![leaf(off.to_string()), leaf("+"), al.clone(), leaf("-"), leaf("1")]), leaf("/"), al.clone()]), leaf("*"), al]);
                let mut c = vec![node("cast", vec![leaf("u8"), leaf("* pointer")])];
                c.extend(one(thin));
                let data = node(":", vec![node("cast", vec![leaf("void"), leaf("* pointer")]), node(":", vec![node(":", c), leaf("+"), up])]);
                let mut k = vec![data];
                k.extend(self.field_of_value(fat, "vtable", t)?);
                let pt = Ty::new_imm_ptr(self.tcx(), ft);
                let n = self.decl_temp(pt, Some(k))?;
                return Ok(Some(Place::Deref(vec![leaf(n)])));
            }
            let fpl = self.extend(Place::Deref(thin), vec![leaf(fname)]);
            if ft.is_sized(self.tcx(), self.p.ty.env) {
                return Ok(Some(fpl));
            }
            let ct = match ft.kind() {
                ty::Slice(e) => self.p.ty.run(*e)?,
                ty::Str => vec![leaf("u8")],
                // a struct of a slice or str tail (OsStr's Slice): its fat
                // pointer's ptr, to the struct
                ty::Adt(..) if matches!(self.p.ty.dst_tail(ft).kind(), ty::Slice(_) | ty::Str) => vec![leaf(self.p.ty.aggregate(ft)?)],
                _ => return Err(format!("not yet: the unsized field {}", show(ft))),
            };
            let pt = Ty::new_imm_ptr(self.tcx(), ft);
            let mut c = vec![node("cast", { let mut r = ct; r.push(leaf("* pointer")); r })];
            c.extend(one(self.addr(fpl)));
            let mut k = vec![node(":", c)];
            k.extend(self.field_of_value(fat, "len", t)?);
            let n = self.decl_temp(pt, Some(k))?;
            return Ok(Some(Place::Deref(vec![leaf(n)])));
        }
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
                    // a fat value that is no name (a call's): a temp first
                    _ => leaf(self.decl_temp(Ty::new_imm_ptr(self.tcx(), t), Some(fv.clone()))?),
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
    // a clone of the value at pl (rustc's clone shim of t): a Copy type's
    // value, a closure's or tuple's fields each cloned
    fn clone_of(&mut self, pl: Place, t: Ty<'tcx>) -> Res<Vec<Node>> {
        let tcx = self.tcx();
        if tcx.type_is_copy_modulo_regions(self.p.ty.env, t) {
            return Ok(self.pval(pl));
        }
        let fields: Vec<Ty<'tcx>> = match t.kind() {
            ty::Closure(_, a) => a.as_closure().upvar_tys().iter().collect(),
            ty::Tuple(ts) => ts.iter().collect(),
            _ => return Err(format!("not yet: the clone shim of {}", show(t))),
        };
        let n = self.decl_temp(t, None)?;
        for (j, ft) in fields.into_iter().enumerate() {
            if self.p.ty.is_zst(ft) {
                continue;
            }
            let f = FieldIdx::from_usize(j);
            let spl = self.field_place(pl.clone(), t, VariantIdx::from_u32(0), f)?.ok_or("clone: a field of no place")?;
            let tpl = self.field_place(Place::Path(n.clone(), vec![]), t, VariantIdx::from_u32(0), f)?.ok_or("clone: a field of no place")?;
            let val = if tcx.type_is_copy_modulo_regions(self.p.ty.env, ft) || matches!(ft.kind(), ty::Closure(..) | ty::Tuple(..)) {
                self.clone_of(spl, ft)?
            } else {
                let cd = tcx.require_lang_item(rustc_hir::attrs::lang_items::LangItem::Clone, rustc_span::DUMMY_SP);
                let m = *tcx.associated_item_def_ids(cd).iter().find(|&&m| tcx.item_name(m).as_str() == "clone").ok_or("Clone has no clone")?;
                let ci = Instance::try_resolve(tcx, self.p.ty.env, m, tcx.mk_args(&[ft.into()]))
                    .map_err(|_| "resolve".to_string())?
                    .ok_or_else(|| format!("no Clone::clone of {}", show(ft)))?;
                if !matches!(ci.def, InstanceKind::Item(_)) {
                    return Err(format!("not yet: the clone of {} by {:?}", show(ft), ci.def));
                }
                let cn = self.p.want(ci)?;
                if self.p.ty.sret(ft, true)? {
                    // into the field's place (sret)
                    let a = wrap(self.addr(tpl));
                    let s = wrap(self.addr(spl));
                    self.emit(node(cn, vec![s, a]));
                    continue;
                }
                vec![node(cn, vec![wrap(self.addr(spl))])]
            };
            let mut a = self.pval(tpl);
            a.push(leaf("="));
            a.extend(one(val));
            self.emit_all(a);
        }
        Ok(vec![leaf(n)])
    }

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

    // a closure's capture of a part of a variable (Rust 2021's precise
    // captures): the place an expression names when its steps from the
    // upvar are the capture's
    fn capture_at(&mut self, e: ExprId) -> Res<Option<Place>> {
        use crate::store::Proj;
        if self.env.is_none() || !matches!(self.thir[e].kind, ExprKind::Field { .. } | ExprKind::Deref { .. }) {
            return Ok(None);
        }
        let mut steps = Vec::new();
        let mut x = e;
        let var = loop {
            match &self.thir[x].kind {
                ExprKind::Scope { value, .. } => x = *value,
                ExprKind::Field { lhs, variant_index, name } => {
                    steps.push(Proj::Field(name.as_u32(), variant_index.as_u32()));
                    x = *lhs;
                }
                ExprKind::Deref { arg } => {
                    steps.push(Proj::Deref);
                    x = *arg;
                }
                ExprKind::UpvarRef { var_hir_id, .. } => break var_hir_id.0,
                _ => return Ok(None),
            }
        };
        steps.reverse();
        let caps = self.p.ty.captures(self.inst.def_id())?;
        let Some(i) = caps.iter().position(|c| c.var == var && !c.proj.is_empty() && c.proj == steps) else { return Ok(None) };
        let tcx = self.tcx();
        let ct = Ty::new_closure(tcx, self.inst.def_id(), self.inst.args);
        let Some(fname) = self.p.ty.field_name(ct, 0, i)? else {
            return Ok(Some(Place::Deref(self.dangling(self.ety(e))?)));
        };
        let env = self.env.clone().ok_or("an upvar outside a closure")?;
        let pl = Place::Path(env, vec![leaf(fname)]);
        if caps[i].by_ref {
            let v = self.pval(pl);
            return Ok(Some(Place::Deref(v)));
        }
        Ok(Some(pl))
    }

    // a place expression
    fn place(&mut self, e: ExprId) -> Res<Place> {
        if let Some(pl) = self.capture_at(e)? {
            return Ok(pl);
        }
        let ex = &self.thir[e];
        match &ex.kind {
            ExprKind::Scope { value, .. } => self.place(*value),
            ExprKind::VarRef { id } => {
                if let Some(n) = self.locals.get(id).cloned() {
                    let path = if self.arr_vars.contains(id) { vec![leaf("_0")] } else { vec![] };
                    return Ok(Place::Path(n, path));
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
                if at.is_box() {
                    let pl = self.place(*arg)?;
                    return self.box_deref(pl, at);
                }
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
                match self.field_place(pl, lt, *variant_index, *name)? {
                    Some(fpl) => Ok(fpl),
                    None => {
                        // a ZST field (Box's allocator, a marker): a dangling place
                        let t = self.ety(e);
                        if self.p.ty.is_zst(t) {
                            return Ok(Place::Deref(self.dangling(t)?));
                        }
                        Err("a field without a size".to_string())
                    }
                }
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
                    if let Some(v) = v {
                        self.emit_all(v);
                    }
                    let n = self.decl_temp(self.tcx().types.u8, None)?;
                    if self.p.ty.needs_drop(t) {
                        // a temporary of a ZST with a Drop (&guard()): its
                        // drop at its scope's end
                        self.rv_temps.insert(n.clone());
                        self.temp_drop(e, &n, t)?;
                    }
                    return Ok(Place::Path(n, vec![]));
                }
                let v = v.ok_or("a place of nothing")?;
                if let [x] = v.as_slice() {
                    if self.is_path(x) {
                        // a temp the value is in (a call's, a block's, a
                        // match's): made for this value, its owner, as one
                        // made here
                        let r = x.content_str();
                        if r.strip_prefix("t ").is_some_and(|k| k.parse::<u32>().is_ok()) && !self.rv_temps.contains(&r) {
                            self.rv_temps.insert(r.clone());
                            if x.kids.is_empty() {
                                self.temp_drop(e, &r, t)?;
                            }
                        }
                        return Ok(Place::Path(r, x.kids.clone()));
                    }
                }
                if matches!(t.kind(), ty::Array(..)) {
                    // what an address holds (a const in memory): a copy, by memcpy
                    if let [.., l] = v.as_slice() && l.is("* pointer") {
                        let src = v[..v.len() - 1].to_vec();
                        let n = self.decl_temp(t, None)?;
                        let size = self.p.ty.size_align(t)?.0;
                        self.emit(node("memcpy", vec![node(":", vec![leaf(n.clone()), leaf("& address")]), wrap(src), leaf(size.to_string())]));
                        return Ok(Place::Path(n, vec![]));
                    }
                }
                let n = self.decl_temp(t, Some(v))?;
                self.rv_temps.insert(n.clone());
                self.temp_drop(e, &n, t)?;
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
        // FFRX_TRACE=WORD: each expression of the functions whose name has WORD
        if let Ok(w) = std::env::var("FFRX_TRACE") && self.name.contains(&w) {
            eprintln!("TRACE {}: {} : {} -> {}", self.name, expr_kind_name(&self.thir[e].kind), show(t), v.as_ref().map(|v| v.len() as i64).unwrap_or(-1));
        }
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
            // but a field of a call's value (fold's try_fold(..).0 of a
            // ZST): the call still runs
            let mut b = e;
            loop {
                match &self.thir[b].kind {
                    ExprKind::Scope { value, .. } => b = *value,
                    ExprKind::Field { lhs, .. } => b = *lhs,
                    _ => break,
                }
            }
            if !matches!(self.thir[b].kind, ExprKind::VarRef { .. } | ExprKind::UpvarRef { .. } | ExprKind::Deref { .. }) {
                self.stmt_expr(b)?;
            }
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
                let value = *value;
                return self.in_frame(*region_scope, t, |s| s.value(value));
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
                    let bits = if *neg { v.wrapping_neg() & self.mask(t) } else { v };
                    Some(vec![self.int_node(bits, t)])
                }
                LitKind::Bool(b) => Some(vec![leaf(if b { "1" } else { "0" })]),
                LitKind::Char(c) => Some(vec![leaf((c as u32).to_string())]),
                LitKind::Byte(b) => Some(vec![leaf(b.to_string())]),
                LitKind::Str(s, _) if s.as_str().len() > 255 || s.as_str().contains('\0') => {
                    // no text of the C layer: its bytes, a global (q7's)
                    let s = s.as_str();
                    let g = self.p.lit_global(&self.name.clone(), s.as_bytes())?;
                    let n = self.temp();
                    let mut k = self.p.ty.run(t)?;
                    k.push(node(":", vec![node("cast", vec![leaf("u8"), leaf("* pointer")]), node(":", vec![leaf(g), leaf("& address")])]));
                    k.push(leaf(s.len().to_string()));
                    self.emit(node(format!("{}:", n), k));
                    Some(vec![leaf(n)])
                }
                LitKind::Str(s, _) => {
                    let s = s.as_str();
                    let n = self.temp();
                    let fat = self.p.ty.run(t)?;
                    let mut k = fat;
                    // the text in a : of its own: a text such as - is no minus
                    k.push(node(":", vec![node("cast", vec![leaf("u8"), leaf("* pointer")]), text_leaf(s)]));
                    k.push(leaf(s.len().to_string()));
                    self.emit(node(format!("{}:", n), k));
                    Some(vec![leaf(n)])
                }
                LitKind::CStr(ref b, _) => {
                    // c"..": a &CStr, its bytes with their NUL and that
                    // length; a text of the C layer (its NUL after it) when
                    // it is one, else a global of the bytes
                    let b = b.as_byte_str();
                    let ty::Ref(_, cs, _) = t.kind() else { return Err(format!("a C string literal of {}", show(t))) };
                    let p = vec![leaf(self.p.ty.aggregate(*cs)?), leaf("* pointer")];
                    let body = &b[..b.len().saturating_sub(1)];
                    let item = match std::str::from_utf8(body) {
                        // (a text after a cast to u8 * pointer only: else a name)
                        Ok(s) if s.len() <= 255 && !s.contains('\0') && !s.is_empty() => node(":", vec![node("cast", vec![leaf("u8"), leaf("* pointer")]), text_leaf(s)]),
                        _ => {
                            let g = self.p.lit_global(&self.name.clone(), b)?;
                            node(":", vec![leaf(g), leaf("& address")])
                        }
                    };
                    let n = self.temp();
                    let mut k = self.p.ty.run(t)?;
                    k.push(node(":", vec![node("cast", p), item]));
                    k.push(leaf(b.len().to_string()));
                    self.emit(node(format!("{}:", n), k));
                    Some(vec![leaf(n)])
                }
                LitKind::ByteStr(ref b, _) if !self.p.ty.is_fat_ptr(t) => {
                    // b"..": the address of its bytes, a text (no NUL in it)
                    let b = b.as_byte_str();
                    let mut k = vec![node("cast", self.p.ty.run(t)?)];
                    match std::str::from_utf8(b) {
                        Ok(s) if s.len() <= 255 && !s.contains('\0') && !s.is_empty() => {
                            k.push(node(":", vec![node("cast", vec![leaf("u8"), leaf("* pointer")]), text_leaf(s)]));
                        }
                        // b"": no bytes, a dangling address (u8's alignment)
                        _ if b.is_empty() => k.push(leaf("1")),
                        // no text of the C layer: its bytes, a global (q7's)
                        _ => {
                            let g = self.p.lit_global(&self.name.clone(), b)?;
                            k.push(node(":", vec![leaf(g), leaf("& address")]));
                        }
                    }
                    Some(k)
                }
                LitKind::Float(s, _) => {
                    // its bits as rustc's (both round to nearest), a hex literal
                    let s = s.as_str().replace('_', "");
                    let (bits, size) = match t.kind() {
                        ty::Float(ty::FloatTy::F32) => (s.parse::<f32>().map_err(|e| format!("the float literal {}: {}", s, e))?.to_bits() as u128, 4),
                        ty::Float(ty::FloatTy::F64) => (s.parse::<f64>().map_err(|e| format!("the float literal {}: {}", s, e))?.to_bits() as u128, 8),
                        _ => return Err(format!("not yet: the float literal {} of {}", s, show(t))),
                    };
                    let bits = if *neg { bits ^ (1u128 << (size * 8 - 1)) } else { bits };
                    let (ng, lit) = consts::float_item(bits, size).ok_or_else(|| format!("not yet: the float literal {}", s))?;
                    Some(if ng { vec![node(":", vec![leaf("-"), leaf(lit)])] } else { vec![leaf(lit)] })
                }
                ref k => return Err(format!("not yet: the literal {:?}", k)),
            },
            ExprKind::NonHirLiteral { lit, .. } => Some(vec![self.int_node(lit.to_bits_unchecked(), t)]),
            ExprKind::NamedConst { def_id, args, .. } => {
                // a const: rustc works it out; a number, nothing, or a text
                let args = self.inst.instantiate_mir_and_normalize_erasing_regions(tcx, self.p.ty.env, EarlyBinder::bind(tcx, *args));
                let uv = rustc_middle::mir::UnevaluatedConst::new(*def_id, args);
                let c = rustc_middle::mir::Const::Unevaluated(uv, t);
                let v = c.eval(tcx, self.p.ty.env, span).map_err(|_| format!("the const {} does not work out", show(t)))?;
                let owner = fit_name(&path_args_str(tcx, *def_id, args));
                return self.const_value(v, t, &owner);
            }
            ExprKind::ConstBlock { did, args } => {
                let args = self.inst.instantiate_mir_and_normalize_erasing_regions(tcx, self.p.ty.env, EarlyBinder::bind(tcx, *args));
                let uv = rustc_middle::mir::UnevaluatedConst::new(*did, args);
                let c = rustc_middle::mir::Const::Unevaluated(uv, t);
                let v = c.eval(tcx, self.p.ty.env, span).map_err(|_| format!("the const block {} does not work out", show(t)))?;
                let owner = fit_name(&path_args_str(tcx, *did, args));
                return self.const_value(v, t, &owner);
            }
            ExprKind::StaticRef { def_id, .. } | ExprKind::ThreadLocalRef(def_id) => {
                // a static's address (q7 c): its global, by its path (a
                // thread local's: its thread's)
                let pointee = match t.kind() {
                    ty::Ref(_, p, _) | ty::RawPtr(p, _) => *p,
                    _ => return Err(format!("a static's address of {}", show(t))),
                };
                if self.p.ty.is_zst(pointee) {
                    return Ok(Some(self.dangling(pointee)?));
                }
                let g = self.p.static_global(*def_id)?;
                Some(vec![node(":", vec![node("cast", self.p.ty.run(t)?), node(":", vec![leaf(g.name), leaf("& address")])])])
            }
            ExprKind::ConstParam { param, .. } => {
                // a const generic: the instance's argument (a number, a bool, a char)
                let c = self.inst.args.const_at(param.index as usize);
                let leafv = c.try_to_leaf().ok_or_else(|| format!("not yet: the const parameter {}", show(c)))?;
                Some(vec![self.int_node(leafv.to_bits_unchecked(), t)])
            }
            ExprKind::ZstLiteral { .. } => None,
            ExprKind::VarRef { .. } | ExprKind::UpvarRef { .. } | ExprKind::Field { .. } | ExprKind::Index { .. } | ExprKind::Deref { .. } => {
                if self.env_own.is_some() && self.p.ty.needs_drop(t) && !tcx.type_is_copy_modulo_regions(self.p.ty.env, t) {
                    // a capture moved out of an owned self: a part moved
                    let mut x = e;
                    let mut steps = 0;
                    loop {
                        match &self.thir[x].kind {
                            ExprKind::Scope { value, .. } => x = *value,
                            ExprKind::Field { lhs, .. } => {
                                steps += 1;
                                x = *lhs;
                            }
                            _ => break,
                        }
                    }
                    if let ExprKind::UpvarRef { var_hir_id, .. } = &self.thir[x].kind {
                        if steps > 0 {
                            return Err("not yet: a move of a part of a capture out of an FnOnce closure's self".into());
                        }
                        if self.env_own != Some(self.depth) {
                            return Err("not yet: a capture moved in a branch or a loop of an FnOnce closure's body".into());
                        }
                        let caps = self.p.ty.captures(self.inst.def_id())?;
                        let i = caps.iter().position(|c| c.var == var_hir_id.0 && c.whole).ok_or("not yet: a capture of a part of a variable")?;
                        let env = self.env.clone().ok_or("an upvar outside a closure")?;
                        if let Some(d) = self.drop_entry(&env) {
                            d.parts.push((vec![PProj::Field(0, i as u32)], None));
                        }
                        if self.p.ty.is_zst(t) {
                            return Ok(None);
                        }
                    }
                }
                if self.p.ty.is_zst(t) && self.p.ty.needs_drop(t) && !tcx.type_is_copy_modulo_regions(self.p.ty.env, t) {
                    match &ex.kind {
                        ExprKind::VarRef { id } => {
                            let straight = self.decl_depth.get(id).map(|d| *d == self.depth).unwrap_or(false);
                            if !straight {
                                self.moved.insert(*id);
                            }
                            if let Some(f) = self.flags.get(id).cloned() {
                                self.emit_all(vec![leaf(f), leaf("="), leaf("0")]);
                            } else if straight && let Some(n) = self.locals.get(id).cloned() && let Some(d) = self.drop_entry(&n) {
                                d.gone = true;
                            }
                        }
                        ExprKind::Field { .. } if self.part_path(e).is_some_and(|(id, s)| self.locals.contains_key(&id) && !s.contains(&PProj::Box)) => {
                            self.part_moved(e)?;
                        }
                        k => return Err(format!("not yet: a move of a ZST that needs a drop ({}) out of {}", show(t), expr_kind_name(k))),
                    }
                    return Ok(None);
                }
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
                self.box_moved(e);
                if self.p.ty.needs_drop(t) && !tcx.type_is_copy_modulo_regions(self.p.ty.env, t) {
                    self.part_moved(e)?;
                }
                let pl = self.place(e)?;
                if let Place::Path(r, _) = &pl {
                    if self.rv_temps.contains(r) && self.p.ty.needs_drop(t) && !tcx.type_is_copy_modulo_regions(self.p.ty.env, t) {
                        // a move out of a temporary (make().field): it is
                        // not dropped (the rest of it leaks, as a partial move)
                        self.temp_moved(&r.clone());
                    }
                }
                Some(self.pval(pl))
            }
            ExprKind::Borrow { .. } if let Some(c) = self.promos.get(&e).copied() => {
                let Some(c) = c else {
                    return Err(format!("not yet: a borrow {} that rustc promotes, but which of the function's promoteds it is ffrx can't tell", show(t)));
                };
                // a borrow rustc promotes to a static (store::promoteds):
                // its constant, the instance's, a global's address; what
                // ffrx cannot write as one stops (never a stack temp, which
                // the reference outlives)
                if let rustc_middle::mir::Const::Unevaluated(uv, _) = c
                    && !uv.def.is_local()
                    && !tcx.is_mir_available(uv.def)
                {
                    // a generic function's promoted that its crate's store
                    // could not work out (zmij::write::<f64>'s
                    // &Float::FIXED_DEC_EXP), with no MIR to work it out by:
                    // the borrow of a named const is its value in static
                    // memory, the address of the allocation the const is
                    let ExprKind::Borrow { arg, .. } = &self.thir[e].kind else { unreachable!() };
                    let a = strip_scope(self.thir, *arg);
                    let ExprKind::NamedConst { def_id, args, .. } = &self.thir[a].kind else {
                        return Err(format!("not yet: a promoted constant {} of {} that its store could not work out, of a {}", show(t), show(self.inst), expr_kind_name(&self.thir[a].kind)));
                    };
                    let pointee = self.ety(a);
                    let args = self.inst.instantiate_mir_and_normalize_erasing_regions(tcx, self.p.ty.env, EarlyBinder::bind(tcx, *args));
                    let uv = rustc_middle::mir::UnevaluatedConst::new(*def_id, args);
                    let v = rustc_middle::mir::Const::Unevaluated(uv, pointee).eval(tcx, self.p.ty.env, span).map_err(|_| format!("the const {} does not work out", show(pointee)))?;
                    let rustc_middle::mir::ConstValue::Indirect { alloc_id, offset } = v else {
                        return Err(format!("not yet: a promoted constant {} of {} that its store could not work out, a const held as no memory", show(t), show(self.inst)));
                    };
                    let owner = fit_name(&path_args_str(tcx, *def_id, args));
                    let g = self.p.alloc_global(alloc_id, &owner, Some(pointee), offset.bytes())?;
                    if g.ty == Some(pointee) && offset.bytes() == 0 && !matches!(pointee.kind(), ty::Array(..)) {
                        return Ok(Some(vec![node(":", vec![leaf(g.name), leaf("& address")])]));
                    }
                    return Ok(Some(vec![self.mem_addr(&g.name, offset.bytes(), pointee)?]));
                }
                let c = self.inst.instantiate_mir_and_normalize_erasing_regions(tcx, self.p.ty.env, EarlyBinder::bind(tcx, c));
                let v = c.eval(tcx, self.p.ty.env, span).map_err(|_| format!("the promoted constant {} does not work out", show(t)))?;
                let owner = self.name.clone();
                return self.const_value(v, t, &owner).map_err(|m| format!("the promoted constant {}: {}", show(t), m));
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
                let rt = self.ety(*rhs);
                let shift = matches!(op, BinOp::Shl | BinOp::Shr | BinOp::ShlUnchecked | BinOp::ShrUnchecked);
                // (arm: a u128 pair's shift amount its lo)
                let r = if shift && self.p.ty.is_pair(rt) { self.field_of_value(r, "lo", rt)? } else { r };
                if self.p.ty.is_pair(lt) {
                    return Ok(Some(self.pair_binop(*op, l, r, lt, span)?));
                }
                // a number on the left is C's int: a shift of it, or of two
                // numbers, of a wider or an unsigned 32-bit Rust type takes a
                // cast first (1 << 61 of a u64)
                let num = |v: &Vec<Node>| matches!(v.as_slice(), [x] if x.kids.is_empty() && x.content.first().is_some_and(|c| c.is_ascii_digit()));
                let wide = matches!(op, BinOp::Shl | BinOp::Shr | BinOp::ShlUnchecked | BinOp::ShrUnchecked) || num(&r);
                let l = match l.as_slice() {
                    [x] if wide && num(&l)
                        && lt.is_integral() && (self.p.ty.size_align(lt)?.0 > 4 || (self.p.ty.size_align(lt)?.0 == 4 && !lt.is_signed())) =>
                    {
                        vec![node(":", vec![node("cast", self.p.ty.run(lt)?), x.clone()])]
                    }
                    _ => l,
                };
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
                if self.p.ty.is_pair(t) {
                    let o = if matches!(op, rustc_middle::mir::UnOp::Neg) { "neg" } else { "not" };
                    return Ok(Some(vec![self.p.ty.pair_call(o, false, vec![wrap(a)])]));
                }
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
                    // (a dyn's data, a slice's or str's ptr)
                    let f = if st.builtin_deref(true).is_some_and(|p| matches!(p.kind(), ty::Dynamic(..))) { "data" } else { "ptr" };
                    k.extend(self.field_of_value(v, f, st)?);
                    return Ok(Some(k));
                }
                if self.p.ty.is_fat_ptr(st) && self.p.ty.is_fat_ptr(t) && self.p.ty.run(st)? == self.p.ty.run(t)? {
                    // (*mut str as *const str: the same struct)
                    return Ok(Some(v));
                }
                if self.p.ty.is_fat_ptr(st) && self.p.ty.is_fat_ptr(t) && self.p.ty.run(st)? != self.p.ty.run(t)? {
                    // a fat pointer as another (*const OsStr as *const Path):
                    // its data pointer cast, its length or vtable kept
                    let tcx = self.tcx();
                    let parts = |p: Ty<'tcx>| -> (&'static str, &'static str) {
                        match p.kind() {
                            ty::Dynamic(..) => ("data", "vtable"),
                            _ if matches!(tcx.struct_tail_for_codegen(p, ty::TypingEnv::fully_monomorphized()).kind(), ty::Dynamic(..)) => ("ptr", "vtable"),
                            _ => ("ptr", "len"),
                        }
                    };
                    let sp = st.builtin_deref(true).ok_or("a cast of a fat pointer")?;
                    let tp = t.builtin_deref(true).ok_or("a cast to a fat pointer")?;
                    let (sd, sm) = parts(sp);
                    let (td, tm) = parts(tp);
                    let mut thin = match tp.kind() {
                        ty::Slice(e) => if self.p.ty.is_zst(*e) { vec![leaf("void")] } else { self.p.ty.run(*e)? },
                        ty::Str => vec![leaf("u8")],
                        ty::Dynamic(..) => vec![leaf("void")],
                        _ => vec![leaf(self.p.ty.aggregate(tp)?)],
                    };
                    thin.push(leaf("* pointer"));
                    let src = match v.as_slice() {
                        [x] if self.is_path(x) => x.clone(),
                        _ => leaf(self.decl_temp(st, Some(v))?),
                    };
                    let field = |x: &Node, f: &str| { let mut y = x.clone(); y.kids.push(leaf(f)); y };
                    let n = self.decl_temp(t, None)?;
                    self.emit_all(vec![node(n.clone(), vec![leaf(td)]), leaf("="), node(":", vec![node("cast", thin), field(&src, sd)])]);
                    self.emit_all(vec![node(n.clone(), vec![leaf(tm)]), leaf("="), field(&src, sm)]);
                    return Ok(Some(vec![leaf(n)]));
                }
                if self.p.ty.is_pair(st) || self.p.ty.is_pair(t) {
                    return Ok(Some(self.pair_cast(v, st, t)?));
                }
                if let ty::Adt(adt, _) = st.kind() {
                    // an enum as an int: its discriminant, the tag's bits
                    // (rustc's Direct encoding keeps the discriminant there)
                    use rustc_abi::{Primitive, TagEncoding, Variants};
                    let tcx = self.tcx();
                    let l = self.p.ty.layout(st)?;
                    let (off, size, signed) = match &l.variants {
                        Variants::Single { index } if adt.is_enum() => {
                            let d = adt.discriminant_for_variant(tcx, *index).val;
                            let mut k = vec![node("cast", self.p.ty.run(t)?)];
                            k.push(leaf(lit_u(d)));
                            return Ok(Some(k));
                        }
                        Variants::Multiple { tag, tag_encoding: TagEncoding::Direct, tag_field, .. } => {
                            (l.fields.offset(tag_field.as_usize()).bytes(), tag.size(&tcx).bytes(), matches!(tag.primitive(), Primitive::Int(_, true)))
                        }
                        _ => return Err(format!("not yet: a cast of the enum {}", show(st))),
                    };
                    let it = match (size, signed) {
                        (1, false) => tcx.types.u8,
                        (2, false) => tcx.types.u16,
                        (4, false) => tcx.types.u32,
                        (8, false) => tcx.types.u64,
                        (1, true) => tcx.types.i8,
                        (2, true) => tcx.types.i16,
                        (4, true) => tcx.types.i32,
                        (8, true) => tcx.types.i64,
                        _ => return Err(format!("not yet: a cast of the enum {}", show(st))),
                    };
                    let src = match v.as_slice() {
                        [x] if self.is_path(x) => x.clone(),
                        _ => leaf(self.decl_temp(st, Some(v))?),
                    };
                    let mut a = vec![node("cast", vec![leaf("u8"), leaf("* pointer")]), node(":", vec![src, leaf("& address")])];
                    if off > 0 {
                        a = vec![node(":", a), leaf("+"), leaf(off.to_string())];
                    }
                    let tv = self.decl_temp(it, None)?;
                    self.emit(node("memcpy", vec![node(":", vec![leaf(tv.clone()), leaf("& address")]), node(":", a), leaf(size.to_string())]));
                    let mut k = vec![node("cast", self.p.ty.run(t)?)];
                    k.push(leaf(tv));
                    return Ok(Some(k));
                }
                if st.is_floating_point() && t.is_integral() {
                    // Rust's as: saturating, a NaN 0 (C's cast is not
                    // defined out of the range): the bounds are powers of
                    // two, exact in the float
                    let bits = self.p.ty.size_align(t)?.0 * 8;
                    let signed = t.is_signed();
                    let x = match v.as_slice() {
                        [x] if self.is_path(x) => x.clone(),
                        _ => leaf(self.decl_temp(st, Some(v))?),
                    };
                    let f = |e: u64| {
                        let mut l = format!("0x1p+{}", e);
                        if self.p.ty.size_align(st).map(|z| z.0) == Ok(4) { l.push('f'); }
                        l
                    };
                    let (lo, hi) = if signed { (node(":", vec![leaf("-"), leaf(f(bits - 1))]), leaf(f(bits - 1))) } else { (leaf("0"), leaf(f(bits))) };
                    let mask = if bits == 128 { u128::MAX } else { (1u128 << bits) - 1 };
                    let (min, max): (Vec<Node>, Vec<Node>) = if signed {
                        (vec![self.int_node(1u128 << (bits - 1), t)], vec![self.int_node((1u128 << (bits - 1)) - 1, t)])
                    } else {
                        (vec![leaf("0")], vec![self.int_node(mask, t)])
                    };
                    let r = self.decl_temp(t, Some(vec![leaf("0")]))?;
                    let set = |val: Vec<Node>, tr: &[Node]| {
                        let mut k = vec![leaf(r.clone()), leaf("=")];
                        let mut c = vec![node("cast", tr.to_vec())];
                        c.extend(val);
                        k.push(node(":", c));
                        k
                    };
                    let tr = self.p.ty.run(t)?;
                    let mut inner = vec![node(":", vec![x.clone(), leaf("<="), lo])];
                    inner.extend(set(min, &tr));
                    let mut hi_if = vec![node(":", vec![x.clone(), leaf(">="), hi])];
                    hi_if.extend(set(max, &tr));
                    let mut cx = vec![node("cast", tr.clone())];
                    cx.push(x.clone());
                    let mut last = vec![leaf(r.clone()), leaf("=")];
                    last.push(node(":", cx));
                    let body = vec![node("if", inner), node("else", vec![node("if", hi_if), node("else", last)])];
                    let mut k = vec![node(":", vec![x.clone(), leaf("=="), x])];
                    k.extend(body);
                    self.emit(node("if", k));
                    return Ok(Some(vec![leaf(r)]));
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
                    PointerCoercion::ClosureFnPointer(_) => {
                        // a closure of no captures (std's cgroups' |p| ...):
                        // its FnOnce, the body or closure_once_fn's function
                        let ty::Closure(cd, cargs) = st.kind() else { return Err(format!("not yet: a function pointer of {}", show(st))) };
                        let i = Instance::resolve_closure(tcx, *cd, cargs, ty::ClosureKind::FnOnce);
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
                        if st.is_box() && t.is_box() {
                            // Box<T> to Box<dyn Tr> or Box<[T]>: the pointer inside, made fat
                            let sp = st.boxed_ty().ok_or("a box")?;
                            let tp = t.boxed_ty().ok_or("a box")?;
                            let sn = match v.as_slice() {
                                [x] if self.is_path(x) && x.kids.is_empty() => x.content_str(),
                                _ => self.decl_temp(st, Some(v))?,
                            };
                            let spl = self.box_ptr(Place::Path(sn, vec![]), st)?;
                            let thin = self.pval(spl);
                            let fat = self.unsize_ptr(thin, Ty::new_imm_ptr(tcx, sp), sp, tp, Ty::new_imm_ptr(tcx, tp))?;
                            let n = self.decl_temp(t, None)?;
                            let tpl = self.box_ptr(Place::Path(n.clone(), vec![]), t)?;
                            let mut a = self.pval(tpl);
                            a.push(leaf("="));
                            a.extend(fat);
                            self.emit_all(a);
                            return Ok(Some(vec![leaf(n)]));
                        }
                        if let (ty::Adt(..), ty::Adt(..)) = (st.kind(), t.kind()) {
                            // Rc<T> to Rc<dyn Tr>, Arc<[T; N]> to Arc<[T]>, ...
                            let sn = match v.as_slice() {
                                [x] if self.is_path(x) && x.kids.is_empty() => x.content_str(),
                                _ => self.decl_temp(st, Some(v))?,
                            };
                            return Ok(Some(self.coerce_unsized(Place::Path(sn, vec![]), st, t)?));
                        }
                        let (ty::Ref(_, sp, _) | ty::RawPtr(sp, _)) = st.kind() else { return Err(format!("not yet: unsizing {} to {}", show(st), show(t))) };
                        let (ty::Ref(_, tp, _) | ty::RawPtr(tp, _)) = t.kind() else { return Err("unsize".into()) };
                        Some(self.unsize_ptr(v, st, *sp, *tp, t)?)
                    }
                    _ => return Err(format!("not yet: the coercion {:?}", cast)),
                }
            }
            ExprKind::Call { fun, args, fn_span, .. } => return self.call(*fun, args, *fn_span, t),
            ExprKind::Assign { lhs, rhs } => {
                let lt = self.ety(*lhs);
                let r = self.value(*rhs)?;
                if r.is_none() && self.p.ty.is_zst(lt) && self.p.ty.needs_drop(lt) {
                    let id = match self.thir[strip_scope(self.thir, *lhs)].kind {
                        ExprKind::VarRef { id } => id,
                        _ => return Err(format!("not yet: an assignment of a ZST that needs a drop ({}) to no local", show(lt))),
                    };
                    let n = self.locals.get(&id).cloned().ok_or("an assignment to a ZST local before its declaration")?;
                    let g = node(self.p.glue(lt)?, vec![self.p.ty.dangling_ptr(lt)?]);
                    if let Some(f) = self.flags.get(&id).cloned() {
                        self.emit(node("if", vec![leaf(f.clone()), g]));
                        self.emit_all(vec![leaf(f), leaf("="), leaf("1")]);
                    } else {
                        let d = self.drop_entry(&n).ok_or("an assignment to a ZST local no one owns")?;
                        if d.gone {
                            d.gone = false;
                        } else {
                            self.emit(g);
                        }
                    }
                    return Ok(None);
                }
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
                    // a part moved out before (c.next = prev after c.next
                    // was moved): nothing to drop, it is the part's again
                    if let Some((pid, steps)) = self.part_path(*lhs) && !steps.is_empty() && let Some(n) = self.locals.get(&pid).cloned() {
                        let straight = self.decl_depth.get(&pid).map(|d| *d == self.depth).unwrap_or(false);
                        let found = self.drop_entry(&n).and_then(|d| d.parts.iter().position(|(p, _)| *p == steps).map(|k| (k, d.parts[k].1.clone())));
                        if let Some((k, f)) = found {
                            let tn = self.decl_temp(lt, Some(r))?;
                            let pl = self.place(*lhs)?;
                            match f {
                                Some(f) => {
                                    let g = self.p.glue(lt)?;
                                    let ad = self.addr(pl.clone());
                                    self.emit(node("if", vec![leaf(f.clone()), node(g, ad)]));
                                    self.assign(pl, lt, vec![leaf(tn)])?;
                                    self.emit_all(vec![leaf(f), leaf("="), leaf("1")]);
                                }
                                None => {
                                    self.assign(pl, lt, vec![leaf(tn)])?;
                                    if straight {
                                        self.drop_entry(&n).unwrap().parts.remove(k);
                                    }
                                }
                            }
                            return Ok(None);
                        }
                        // parts moved out of the old value (*x.sub moved,
                        // then x.sub = ..): the rest of the old value only (a
                        // Box's deallocation), and the place is whole again
                        let pre: Vec<(Vec<PProj>, Option<String>)> = self
                            .drop_entry(&n)
                            .map(|d| d.parts.iter().filter(|(p, _)| p.len() > steps.len() && p.starts_with(&steps)).map(|(p, f)| (p[steps.len()..].to_vec(), f.clone())).collect())
                            .unwrap_or_default();
                        if !pre.is_empty() {
                            let tn = self.decl_temp(lt, Some(r))?;
                            let pl = self.place(*lhs)?;
                            let calls = self.part_drop(pl.clone(), lt, &pre)?;
                            self.emit_all(calls);
                            self.assign(pl, lt, vec![leaf(tn)])?;
                            for f in pre.iter().filter_map(|(_, f)| f.clone()) {
                                self.emit_all(vec![leaf(f), leaf("="), leaf("1")]);
                            }
                            if straight {
                                let d = self.drop_entry(&n).unwrap();
                                d.parts.retain(|(p, f)| f.is_some() || !(p.len() > steps.len() && p.starts_with(&steps)));
                            }
                            return Ok(None);
                        }
                    }
                    let tn = self.decl_temp(lt, Some(r))?;
                    let pl = self.place(*lhs)?;
                    let g = self.p.glue(lt)?;
                    let mut calls = vec![node(g, self.addr(pl.clone()))];
                    // a local some of whose parts were moved out: the others'
                    // drop; on the straight way it is whole again after this
                    let mut post = Vec::new();
                    if let Some(n) = id.and_then(|i| self.locals.get(&i).cloned()) {
                        let parts = self.drop_entry(&n).map(|d| d.parts.clone()).unwrap_or_default();
                        if !parts.is_empty() {
                            calls = self.part_drop(pl.clone(), lt, &parts)?;
                            let straight = self.decl_depth.get(&id.unwrap()).map(|d| *d == self.depth).unwrap_or(false);
                            // whole again: the parts' live flags set, also
                            // off the straight way (moved and assigned in a loop)
                            let d = self.drop_entry(&n).unwrap();
                            if straight {
                                d.parts.retain(|(_, f)| f.is_some());
                            }
                            post = d.parts.iter().filter_map(|(_, f)| f.clone()).collect();
                        }
                    }
                    // a Box local whose contents were moved out (*z, then
                    // z = ..): the old box's deallocation only
                    if let Some(n) = id.and_then(|i| self.locals.get(&i).cloned())
                        && self.drop_entry(&n).is_some_and(|d| d.shell)
                    {
                        calls = vec![node(self.p.drop_impl(lt)?, self.addr(pl.clone()))];
                        let straight = self.decl_depth.get(&id.unwrap()).map(|d| *d == self.depth).unwrap_or(false);
                        if straight {
                            self.drop_entry(&n).unwrap().shell = false;
                        }
                    }
                    let gone = id.and_then(|i| self.locals.get(&i).cloned()).and_then(|n| self.drop_entry(&n).map(|d| d.gone)).unwrap_or(false);
                    if gone {
                        self.assign(pl, lt, vec![leaf(tn)])?;
                        let n = self.locals[&id.unwrap()].clone();
                        self.drop_entry(&n).unwrap().gone = false;
                        return Ok(None);
                    }
                    match id.and_then(|i| self.flags.get(&i).cloned()) {
                        Some(f) => {
                            if !calls.is_empty() {
                                let mut k = vec![leaf(f.clone())];
                                k.extend(calls);
                                self.emit(node("if", k));
                            }
                            self.assign(pl, lt, vec![leaf(tn)])?;
                            self.emit_all(vec![leaf(f), leaf("="), leaf("1")]);
                        }
                        None => {
                            self.emit_all(calls);
                            self.assign(pl, lt, vec![leaf(tn)])?;
                        }
                    }
                    for f in post {
                        self.emit_all(vec![leaf(f), leaf("="), leaf("1")]);
                    }
                    return Ok(None);
                }
                let pl = self.place(*lhs)?;
                if matches!(lt.kind(), ty::Array(..)) {
                    // a C array copies by memcpy
                    let src = match r.as_slice() {
                        [x] if self.is_path(x) => vec![x.clone(), leaf("& address")],
                        // through a pointer (encoding_rs's *dst = *src of
                        // &[u8; 16]): the pointer
                        [.., d] if r.len() > 1 && d.kids.is_empty() && d.text() == "* pointer" => r[..r.len() - 1].to_vec(),
                        [x] if x.text() == ":" && x.kids.len() > 1 && x.kids.last().is_some_and(|d| d.kids.is_empty() && d.text() == "* pointer") => x.kids[..x.kids.len() - 1].to_vec(),
                        _ => return Err("not yet: an array assigned from a value".into()),
                    };
                    let size = self.p.ty.size_align(lt)?.0;
                    let dst = self.addr(pl);
                    self.emit(node("memcpy", vec![wrap(dst), wrap(src), leaf(size.to_string())]));
                    return Ok(None);
                }
                self.assign(pl, lt, r)?;
                None
            }
            ExprKind::AssignOp { op, lhs, rhs } => {
                let lt = self.ety(*lhs);
                let r = self.value(*rhs)?.ok_or("an operand of nothing")?;
                let pl = self.place(*lhs)?;
                let op: BinOp = (*op).into();
                let rt = self.ety(*rhs);
                // (arm: a u128 pair's shift amount its lo)
                let r = if matches!(op, BinOp::Shl | BinOp::Shr) && self.p.ty.is_pair(rt) { self.field_of_value(r, "lo", rt)? } else { r };
                if self.p.ty.is_pair(lt) {
                    // arm's u128 pair: x = <op> u128 pair(x, r)
                    let a = self.pval(pl);
                    let v = self.pair_binop(op, a.clone(), r, lt, span)?;
                    let mut k = a;
                    k.push(leaf("="));
                    k.extend(v);
                    self.emit_all(k);
                    return Ok(None);
                }
                if op == BinOp::Rem && lt.is_floating_point() {
                    return Err(format!("not yet: %= of {} (fmod)", show(lt)));
                }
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
                        self.put_dest(&d, val)?;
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
                if let AdtExprBase::Base(fru) = &a.base {
                    // S { f: x, ..base }: the given fields (first, as Rust), then
                    // a copy of base with them set
                    let mut vals = Vec::new();
                    for f in a.fields.iter() {
                        if let Some(x) = self.value(f.expr)? {
                            let ft = self.ety(f.expr);
                            let x = match x.as_slice() {
                                [y] if y.kids.is_empty() => x,
                                _ => vec![leaf(self.decl_temp(ft, Some(x))?)],
                            };
                            vals.push((f.name, x, ft));
                        }
                    }
                    let bv = self.value(fru.base)?;
                    if self.p.ty.is_zst(t) {
                        return Ok(None);
                    }
                    let n = self.decl_temp(t, bv)?;
                    for (f, x, ft) in vals {
                        let Some(fname) = self.p.ty.field_name(t, a.variant_index.as_usize(), f.as_usize())? else { continue };
                        self.set_field(node(n.clone(), vec![leaf(fname)]), x, Some(ft))?;
                    }
                    return Ok(Some(vec![leaf(n)]));
                }
                if !matches!(a.base, AdtExprBase::None) {
                    return Err("not yet: a struct update of default fields".into());
                }
                let idx: Vec<(FieldIdx, ExprId)> = a.fields.iter().map(|f| (f.name, f.expr)).collect();
                return self.aggregate_value(t, a.variant_index, &idx);
            }
            ExprKind::Closure(c) => {
                let idx: Vec<(FieldIdx, ExprId)> = c.upvars.iter().enumerate().map(|(i, f)| (FieldIdx::from_usize(i), *f)).collect();
                return self.aggregate_value(t, VariantIdx::from_u32(0), &idx);
            }
            ExprKind::Array { .. } | ExprKind::Repeat { .. } if self.p.ty.is_zst(t) => {
                // [] or [x; 0] (AlignedStorage's _align): no value (a declaration
                // without an item right after a function's type is a parameter)
                // [G, G] of a ZST that needs a drop: the array owns them (its
                // glue drops them), no statement's drop
                if let ExprKind::Array { fields } = &ex.kind {
                    for f in fields.iter() {
                        if let Some(v) = self.value(*f)? {
                            self.emit_all(v);
                        }
                    }
                }
                None
            }
            ExprKind::Array { .. } | ExprKind::Repeat { .. } => {
                let mut k = self.p.ty.run(t)?;
                k.extend(self.array_items(e)?);
                let n = self.temp();
                self.emit(node(format!("{}:", n), k));
                self.emit_fill(&n);
                Some(vec![leaf(n)])
            }
            ExprKind::InlineAsm(a) => {
                // an asm! whose template is only comments (zmij's compiler
                // barriers, asm!("/*{0}*/", inout(reg) p)): no instruction
                // but the barrier, its operands' values as they are (a
                // split inout's output the input)
                let mut text = String::new();
                for piece in a.template.iter() {
                    match piece {
                        rustc_ast::InlineAsmTemplatePiece::String(x) => text.push_str(x),
                        rustc_ast::InlineAsmTemplatePiece::Placeholder { .. } => text.push('x'),
                    }
                }
                let mut rest = text.trim();
                while let Some(r) = rest.strip_prefix("/*") {
                    let Some(end) = r.find("*/") else { break };
                    rest = r[end + 2..].trim_start();
                }
                if !rest.is_empty() || a.options.contains(rustc_ast::InlineAsmOptions::NORETURN) {
                    return Err(format!("not yet: inline asm, {:?}", text));
                }
                // without nomem it is a compiler barrier (memory read and
                // written as far as the compiler knows): a signal fence,
                // compiler_fence's call (glibc in ff's asm function, which
                // ttpc does not see into), so no load or store moves across
                if !a.options.contains(rustc_ast::InlineAsmOptions::NOMEM) {
                    self.emit(node("__atomic_signal_fence", vec![leaf("5")]));
                }
                for o in a.operands.iter() {
                    match o {
                        InlineAsmOperand::In { expr, .. } => {
                            self.value(*expr)?;
                        }
                        InlineAsmOperand::InOut { .. } | InlineAsmOperand::SplitInOut { out_expr: None, .. } => {}
                        InlineAsmOperand::SplitInOut { in_expr, out_expr: Some(o), .. } => {
                            let ot = self.ety(*o);
                            let v = self.value(*in_expr)?.ok_or("inline asm: an input of nothing")?;
                            let pl = self.place(*o)?;
                            self.assign(pl, ot, v)?;
                        }
                        _ => return Err(format!("not yet: inline asm with an output only, {:?}", text)),
                    }
                }
                None
            }
            k => return Err(format!("not yet: the expression {}", expr_kind_name(k))),
        })
    }

    // a repeat's loop after its array's declaration: each element a copy
    fn emit_fill(&mut self, arr: &str) {
        for (i, src, size) in std::mem::take(&mut self.fill_els) {
            let dst = node(":", vec![node(arr.to_string(), vec![leaf(i.to_string())]), leaf("& address")]);
            self.emit(node("memcpy", vec![dst, src, leaf(size.to_string())]));
        }
        let Some((v, n, el)) = self.fill.take() else { return };
        let i = self.fresh("i");
        self.emit(node(format!("{}:", i), vec![leaf("u64"), leaf("0")]));
        let mut body = vec![node(":", vec![leaf(i.clone()), leaf("<"), leaf(n.to_string())])];
        match el {
            Some(size) => body.push(node(
                "memcpy",
                vec![node(":", vec![node(arr.to_string(), vec![leaf(i.clone())]), leaf("& address")]), node(":", vec![v, leaf("& address")]), leaf(size.to_string())],
            )),
            None => body.extend([node(arr.to_string(), vec![leaf(i.clone())]), leaf("="), v]),
        }
        body.extend([leaf(i), leaf("++")]);
        self.emit(node("while", body));
    }

    // an array's items, as a declaration takes them
    fn array_items(&mut self, e: ExprId) -> Res<Vec<Node>> {
        let t = self.ety(e);
        let mut k = vec![];
        match &self.thir[e].kind {
            ExprKind::Array { fields } => {
                let et = match t.kind() { ty::Array(et, _) => Some(*et), _ => None };
                if let Some(et) = et && (matches!(et.kind(), ty::Array(..)) || self.is_c_union(et)) {
                    // C arrays of arrays (or of unions: an enum of variants)
                    // take no array (union) variable as an item past the
                    // first: zero, then each element by memcpy (emit_fill)
                    let size = self.p.ty.size_align(et)?.0;
                    // each element moves in: its value (a local's move, a
                    // temp's), not its place (a place's temp was dropped at
                    // the statement's end: [Tok::Word(s), ..] freed s)
                    let mut els = Vec::new();
                    for (i, f) in fields.iter().enumerate() {
                        let v = self.value(*f)?.ok_or("an element of nothing")?;
                        let a = match v.as_slice() {
                            [x] if self.is_path(x) => vec![x.clone(), leaf("& address")],
                            [y, s] if s.is("* pointer") => vec![y.clone()],
                            _ => vec![leaf(self.decl_temp(et, Some(v))?), leaf("& address")],
                        };
                        els.push((i, wrap(a), size));
                    }
                    k.push(node(":", vec![]));
                    self.fill_els = els;
                } else {
                    for f in fields.iter() {
                        let v = self.value(*f)?.ok_or("an element of nothing")?;
                        k.extend(one(v));
                    }
                }
            }
            ExprKind::Repeat { value, .. } => {
                let n = self.p.ty.layout(t)?.fields.count();
                let mut v = self.value(*value)?.ok_or("an element of nothing")?;
                // [x; n] evaluates x once (a call, say), then copies it
                let is_num = |x: &Node| x.kids.is_empty() && x.text().starts_with(|c: char| c.is_ascii_digit() || c == '-');
                if !(v.len() == 1 && (is_num(&v[0]) || self.is_path(&v[0]))) {
                    let et = self.ety(*value);
                    v = vec![leaf(self.decl_temp(et, Some(v))?)];
                }
                let et = self.ety(*value);
                if v.len() == 1 && v[0].is("0") {
                    k.push(node(":", vec![]));
                } else if n <= 64 && !self.is_agg(et) {
                    for _ in 0..n {
                        k.extend(one(v.clone()));
                    }
                } else {
                    // zero, then a loop (a struct's or a union's copies, or many)
                    k.push(node(":", vec![]));
                    let el = if matches!(et.kind(), ty::Array(..)) { Some(self.p.ty.size_align(et)?.0) } else { None };
                    self.fill = Some((wrap(v), n, el));
                }
            }
            _ => return Err("array items".into()),
        }
        // a leaf item of a char, u8 or i8 array is text, whatever it names
        // (language.ff.txt): a local x was the byte 'x'; a variable goes in a :
        if let ty::Array(et, _) = t.kind() {
            if matches!(self.p.ty.run(*et)?.as_slice(), [x] if x.is("u8") || x.is("i8") || x.is("char")) {
                let is_num = |x: &Node| x.text().starts_with(|c: char| c.is_ascii_digit() || c == '-');
                for x in k.iter_mut() {
                    if x.kids.is_empty() && !is_num(x) && !x.is(":") {
                        *x = node(":", vec![x.clone()]);
                    }
                }
            }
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

    // a comparison op of two values of type t (arm's u128 pair: its helpers)
    fn cmp_vals(&self, op: &str, l: Vec<Node>, r: Vec<Node>, t: Ty<'tcx>) -> Vec<Node> {
        if !self.p.ty.is_pair(t) {
            let mut v = one(l);
            v.push(leaf(op));
            v.extend(one(r));
            return v;
        }
        let s = t.is_signed();
        let lt = if s { "slt" } else { "ult" };
        let (a, b) = (wrap(l), wrap(r));
        let c = |o: &str, x: Node, y: Node| self.p.ty.pair_call(o, s && o == "slt", vec![x, y]);
        match op {
            "==" => vec![c("eq", a, b)],
            "!=" => vec![leaf("!"), c("eq", a, b)],
            "<" => vec![c(lt, a, b)],
            ">" => vec![c(lt, b, a)],
            "<=" => vec![leaf("!"), c(lt, b, a)],
            _ => vec![leaf("!"), c(lt, a, b)],
        }
    }

    // a binary op on arm's u128 pairs (pair.rs): a helper's call
    fn pair_binop(&mut self, op: BinOp, l: Vec<Node>, r: Vec<Node>, lt: Ty<'tcx>, span: Span) -> Res<Vec<Node>> {
        let s = lt.is_signed();
        let call = |me: &Self, o: &str, sg: bool, a: Vec<Node>, b: Vec<Node>| me.p.ty.pair_call(o, sg, vec![wrap(a), wrap(b)]);
        Ok(match op {
            BinOp::Add | BinOp::AddUnchecked => vec![call(self, "add", false, l, r)],
            BinOp::Sub | BinOp::SubUnchecked => vec![call(self, "sub", false, l, r)],
            BinOp::Mul | BinOp::MulUnchecked => vec![call(self, "mul", false, l, r)],
            BinOp::BitAnd => vec![call(self, "and", false, l, r)],
            BinOp::BitOr => vec![call(self, "or", false, l, r)],
            BinOp::BitXor => vec![call(self, "xor", false, l, r)],
            BinOp::Shl | BinOp::ShlUnchecked => vec![self.p.ty.pair_call("shl", false, vec![wrap(l), node(":", vec![node("cast", vec![leaf("u32")]), wrap(r)])])],
            BinOp::Shr | BinOp::ShrUnchecked => {
                let o = if s { "ashr" } else { "lshr" };
                vec![self.p.ty.pair_call(o, s, vec![wrap(l), node(":", vec![node("cast", vec![leaf("u32")]), wrap(r)])])]
            }
            BinOp::Div | BinOp::Rem => {
                // b == 0: core's panic, as for the other ints
                let b = self.decl_temp(lt, Some(r))?;
                let zero = self.int_node(0, lt);
                let mut c = vec![self.p.ty.pair_call("eq", false, vec![leaf(b.clone()), zero])];
                let li = self.tcx().lang_items();
                let f = li.get(rustc_hir::attrs::lang_items::LangItem::PanicDivZero).ok_or("no panic_const_div_by_zero lang item")?;
                let i = Instance::mono(self.tcx(), f);
                let n = self.p.want(i)?;
                let args = if self.p.ty.needs_track_caller(i) { vec![self.loc_arg(span)?] } else { vec![] };
                c.push(if args.is_empty() { leaf(n) } else { node(n, args) });
                self.emit(node("if", c));
                let o = match (op, s) {
                    (BinOp::Div, false) => "udiv",
                    (BinOp::Div, true) => "sdiv",
                    (_, false) => "urem",
                    _ => "srem",
                };
                vec![call(self, o, s, l, vec![leaf(b)])]
            }
            BinOp::Eq => self.cmp_vals("==", l, r, lt),
            BinOp::Ne => self.cmp_vals("!=", l, r, lt),
            BinOp::Lt => self.cmp_vals("<", l, r, lt),
            BinOp::Gt => self.cmp_vals(">", l, r, lt),
            BinOp::Le => self.cmp_vals("<=", l, r, lt),
            BinOp::Ge => self.cmp_vals(">=", l, r, lt),
            _ => return Err(format!("not yet: the operator {:?} of a 128-bit integer on arm", op)),
        })
    }

    // a cast from or to arm's u128 pair: to a narrower integer its lo, from
    // one zero- or sign-extended
    fn pair_cast(&mut self, v: Vec<Node>, st: Ty<'tcx>, t: Ty<'tcx>) -> Res<Vec<Node>> {
        let (sp, tp) = (self.p.ty.is_pair(st), self.p.ty.is_pair(t));
        if sp && tp {
            return Ok(v);
        }
        if sp && (t.is_integral() || t.is_bool() || t.is_char()) {
            let mut k = vec![node("cast", self.p.ty.run(t)?)];
            k.extend(self.field_of_value(v, "lo", st)?);
            return Ok(k);
        }
        if tp && (st.is_integral() || st.is_bool() || st.is_char()) {
            let s = st.is_signed();
            let w = if s { "i64" } else { "u64" };
            let x = node(":", vec![node("cast", vec![leaf(w)]), wrap(v)]);
            return Ok(vec![self.p.ty.pair_call(if s { "from i64" } else { "from u64" }, s, vec![x])]);
        }
        Err(format!("not yet: a cast of {} to {} on arm", show(st), show(t)))
    }

    // the intrinsics of arm's u128 pair (pair.rs) that core's i128 and u128 use
    fn pair_intrinsic(&mut self, name: &str, it: Ty<'tcx>, args: &[ExprId], t: Ty<'tcx>) -> Res<Option<Vec<Node>>> {
        let tcx = self.tcx();
        let s = it.is_signed();
        let op = match name {
            "wrapping_add" | "unchecked_add" => "add",
            "wrapping_sub" | "unchecked_sub" => "sub",
            "wrapping_mul" | "unchecked_mul" => "mul",
            "unchecked_div" | "exact_div" => if s { "sdiv" } else { "udiv" },
            "unchecked_rem" => if s { "srem" } else { "urem" },
            "unchecked_shl" => "shl",
            "unchecked_shr" => if s { "ashr" } else { "lshr" },
            "add_with_overflow" | "sub_with_overflow" => "",
            "saturating_add" | "saturating_sub" | "three_way_compare" | "rotate_left" | "rotate_right" | "bswap" => "",
            "ctpop" | "ctlz" | "cttz" | "ctlz_nonzero" | "cttz_nonzero" => "",
            "mul_with_overflow" | "bitreverse" => return Err(format!("not yet: {} of {} on arm", name, show(it))),
            _ => return Ok(None),
        };
        let mut v = self.arg_vals(args)?;
        let g = |x: Vec<Node>| node(":", x);
        let l = |x: &str| leaf(x.to_string());
        if matches!(name, "ctpop" | "ctlz" | "cttz" | "ctlz_nonzero" | "cttz_nonzero") {
            // the u64 halves' counts
            let x = self.decl_temp(it, Some(v[0].clone()))?;
            let fl = self.field_of_value(vec![l(&x)], "lo", it)?;
            let lo = self.decl_temp(tcx.types.u64, Some(fl))?;
            let fh = self.field_of_value(vec![l(&x)], "hi", it)?;
            let hi = self.decl_temp(tcx.types.u64, Some(fh))?;
            let b = |f: &str, x: &str| g(vec![node("cast", vec![l("u32")]), g(vec![node(f.to_string(), vec![l(x)])])]);
            let base = name.trim_end_matches("_nonzero");
            if base == "ctpop" {
                let n = self.decl_temp(t, Some(vec![b("__builtin_popcountll", &lo), l("+"), b("__builtin_popcountll", &hi)]))?;
                return Ok(Some(vec![l(&n)]));
            }
            // ctlz: hi's, or 64 + lo's; cttz: lo's, or 64 + hi's; 128 for 0
            let (f, first, second) = if base == "ctlz" { ("__builtin_clzll", &hi, &lo) } else { ("__builtin_ctzll", &lo, &hi) };
            let n = self.decl_temp(t, Some(vec![l("128")]))?;
            self.emit(node("if", vec![g(vec![l(first), l("!="), l("0")]), l(&n), l("="), b(f, first)]));
            let c = g(vec![g(vec![l(first), l("=="), l("0")]), l("&&"), g(vec![l(second), l("!="), l("0")])]);
            self.emit(node("if", vec![c, l(&n), l("="), g(vec![l("64"), l("+"), b(f, second)])]));
            return Ok(Some(vec![l(&n)]));
        }
        if name == "bswap" {
            // the halves swapped, each one's bytes
            let x = self.decl_temp(it, Some(v[0].clone()))?;
            let lo = self.field_of_value(vec![l(&x)], "lo", it)?;
            let hi = self.field_of_value(vec![l(&x)], "hi", it)?;
            let sw = |h: Vec<Node>| node("__builtin_bswap64", vec![wrap(h)]);
            return Ok(Some(vec![self.p.ty.pair_call("halves", false, vec![sw(hi), sw(lo)])]));
        }
        if name == "rotate_left" || name == "rotate_right" {
            // x << n | x >> (128 - n), the counts & 127 (n 0: x | x)
            let x = self.decl_temp(it, Some(v[0].clone()))?;
            let n = self.decl_temp(tcx.types.u32, Some(vec![g(vec![node("cast", vec![l("u32")]), wrap(v[1].clone())]), l("&"), l("127")]))?;
            let m = g(vec![g(vec![l("128"), l("-"), l(&n)]), l("&"), l("127")]);
            let (a, b) = if name == "rotate_left" { ("shl", "lshr") } else { ("lshr", "shl") };
            let p = self.p.ty.pair_call(a, false, vec![l(&x), l(&n)]);
            let q = self.p.ty.pair_call(b, false, vec![l(&x), m]);
            return Ok(Some(vec![self.p.ty.pair_call("or", false, vec![p, q])]));
        }
        if name == "three_way_compare" {
            // Ordering's tag: (b < a) - (a < b)
            let a = self.decl_temp(it, Some(v[0].clone()))?;
            let b = self.decl_temp(it, Some(v[1].clone()))?;
            let lt = if s { "slt" } else { "ult" };
            let x = self.p.ty.pair_call(lt, s, vec![l(&b), l(&a)]);
            let y = self.p.ty.pair_call(lt, s, vec![l(&a), l(&b)]);
            let n = self.decl_temp(t, None)?;
            let e = vec![g(vec![node("cast", vec![l("i8")]), x]), l("-"), g(vec![node("cast", vec![l("i8")]), y])];
            self.emit_all(vec![node(n.clone(), vec![l("tag")]), l("="), g(e)]);
            return Ok(Some(vec![l(&n)]));
        }
        if name == "saturating_add" || name == "saturating_sub" {
            let add = name == "saturating_add";
            let a = self.decl_temp(it, Some(v[0].clone()))?;
            let b = self.decl_temp(it, Some(v[1].clone()))?;
            let r = self.decl_temp(it, Some(vec![self.p.ty.pair_call(if add { "add" } else { "sub" }, false, vec![l(&a), l(&b)])]))?;
            if !s {
                let (c, sat) = if add {
                    (self.p.ty.pair_call("ult", false, vec![l(&r), l(&a)]), self.int_node(u128::MAX, it))
                } else {
                    (self.p.ty.pair_call("ult", false, vec![l(&a), l(&b)]), self.int_node(0, it))
                };
                self.emit(node("if", vec![c, l(&r), l("="), sat]));
            } else {
                let x = |me: &Self, p: &str, q: &str| me.p.ty.pair_call("xor", false, vec![l(p), l(q)]);
                let m = if add { (x(self, &a, &r), x(self, &b, &r)) } else { (x(self, &a, &b), x(self, &a, &r)) };
                let w = self.decl_temp(it, Some(vec![self.p.ty.pair_call("and", false, vec![m.0, m.1])]))?;
                let o = self.decl_temp(tcx.types.u8, Some(vec![g(vec![node("cast", vec![l("i64")]), node(w, vec![l("hi")])]), l("<"), l("0")]))?;
                let neg = g(vec![g(vec![node("cast", vec![l("i64")]), node(a.clone(), vec![l("hi")])]), l("<"), l("0")]);
                self.emit(node("if", vec![l(&o), l(&r), l("="), self.int_node(u128::MAX >> 1, it)]));
                self.emit(node("if", vec![g(vec![l(&o), l("&&"), neg]), l(&r), l("="), self.int_node(1u128 << 127, it)]));
            }
            return Ok(Some(vec![l(&r)]));
        }
        if !op.is_empty() {
            let sg = s && matches!(op, "sdiv" | "srem" | "ashr");
            if matches!(op, "shl" | "lshr" | "ashr") {
                let rt = self.ety(args[1]);
                let r = if self.p.ty.is_pair(rt) { self.field_of_value(v[1].clone(), "lo", rt)? } else { v[1].clone() };
                return Ok(Some(vec![self.p.ty.pair_call(op, sg, vec![wrap(v[0].clone()), node(":", vec![node("cast", vec![leaf("u32")]), wrap(r)])])]));
            }
            let b = v.remove(1);
            return Ok(Some(vec![self.p.ty.pair_call(op, sg, vec![wrap(v.remove(0)), wrap(b)])]));
        }
        // (the wrapped result, whether it overflowed)
        let add = name == "add_with_overflow";
        let a = self.decl_temp(it, Some(v[0].clone()))?;
        let b = self.decl_temp(it, Some(v[1].clone()))?;
        let r = self.decl_temp(it, Some(vec![self.p.ty.pair_call(if add { "add" } else { "sub" }, false, vec![leaf(a.clone()), leaf(b.clone())])]))?;
        let c: Vec<Node> = if !s {
            if add { vec![self.p.ty.pair_call("ult", false, vec![leaf(r.clone()), leaf(a.clone())])] } else { vec![self.p.ty.pair_call("ult", false, vec![leaf(a.clone()), leaf(b.clone())])] }
        } else {
            // the sign of (a ^ r) & (b ^ r) for add, (a ^ b) & (a ^ r) for sub
            let x = |me: &Self, p: &str, q: &str| me.p.ty.pair_call("xor", false, vec![leaf(p), leaf(q)]);
            let m = if add { (x(self, &a, &r), x(self, &b, &r)) } else { (x(self, &a, &b), x(self, &a, &r)) };
            let w = self.decl_temp(it, Some(vec![self.p.ty.pair_call("and", false, vec![m.0, m.1])]))?;
            vec![node(":", vec![node("cast", vec![leaf("i64")]), node(w, vec![leaf("hi")])]), leaf("<"), leaf("0")]
        };
        let _ = tcx;
        Ok(Some(vec![leaf(self.decl_temp(t, Some(vec![leaf(r), node(":", c)]))?)]))
    }

    fn binop(&mut self, op: BinOp, l: Vec<Node>, r: Vec<Node>, lt: Ty<'tcx>, t: Ty<'tcx>, span: Span) -> Res<Vec<Node>> {
        if self.p.ty.is_pair(lt) {
            return self.pair_binop(op, l, r, lt, span);
        }
        if op == BinOp::Rem && lt.is_floating_point() {
            // the C layer's % takes no floats (ttpc: "cannot compile: "); rustc's is libm's fmod
            return Err(format!("not yet: % of {} (fmod)", show(lt)));
        }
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
        self.aggregate_vals(t, v, vals, as_items)
    }

    // a struct's or a variant's value from its fields' values
    fn aggregate_vals(&mut self, t: Ty<'tcx>, v: VariantIdx, mut vals: HashMap<usize, Vec<Node>>, as_items: bool) -> Res<Option<Vec<Node>>> {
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
                self.set_field(node(n.clone(), vec![leaf(m.clone()), leaf(f.name.clone())]), x, f.ty)?;
            }
            return Ok(Some(vec![leaf(n)]));
        }
        if matches!(t.kind(), ty::Adt(adt, _) if adt.is_union()) {
            // a union: zero, then the one field it is given
            let n = self.decl_temp(t, None)?;
            for f in fl.iter() {
                if let Some(x) = f.idx.and_then(|i| vals.remove(&i)) {
                    self.set_field(node(n.clone(), vec![leaf(f.name.clone())]), x, f.ty)?;
                }
            }
            return Ok(Some(vec![leaf(n)]));
        }
        // one field that is itself a struct, union or array: a declaration
        // with one item of the field's type would read it as a copy of the
        // whole (language.ff.txt): zero, then the field
        let live: Vec<&crate::types::Field<'tcx>> = fl.iter().filter(|f| f.ty.is_some()).collect();
        if let [f] = live.as_slice() && self.is_agg(f.ty.unwrap()) {
            if as_items {
                return Ok(None);
            }
            let ft = f.ty.unwrap();
            let fname = f.name.clone();
            let x = f.idx.and_then(|i| vals.remove(&i));
            let n = self.decl_temp(t, None)?;
            if let Some(x) = x {
                if matches!(ft.kind(), ty::Array(..)) {
                    let src = match x.as_slice() {
                        [p] if self.is_path(p) => vec![p.clone(), leaf("& address")],
                        _ => return Err("not yet: an array field from a value".into()),
                    };
                    let size = self.p.ty.size_align(ft)?.0;
                    self.emit(node("memcpy", vec![node(":", vec![node(n.clone(), vec![leaf(fname)]), leaf("& address")]), wrap(src), leaf(size.to_string())]));
                } else {
                    let mut a = vec![node(n.clone(), vec![leaf(fname)]), leaf("=")];
                    a.extend(one(x));
                    self.emit_all(a);
                }
            }
            return Ok(Some(vec![leaf(n)]));
        }
        let mut items = vec![];
        // an array field from an array variable (no item: a C array is no
        // value): zero, then a copy of its bytes after the declaration
        let mut late = vec![];
        let pads = self.p.ty.pads(&fl, self.p.ty.size_align(t)?.1)?;
        for (f, pad) in fl.iter().zip(pads) {
            if pad {
                // the pad member struct_def puts before it
                items.push(node(":", vec![]));
            }
            match f.idx {
                Some(i) => {
                    let x = vals.remove(&i).unwrap_or_else(|| vec![leaf("0")]);
                    let ft = f.ty.unwrap();
                    if matches!(ft.kind(), ty::Array(..)) && !matches!(x.as_slice(), [g] if g.is(":") || g.is("0")) {
                        let src = match x.as_slice() {
                            [p] if self.is_path(p) => vec![p.clone(), leaf("& address")],
                            [p, d] if d.is("* pointer") => vec![p.clone()],
                            _ => return Err("not yet: an array field from a value".into()),
                        };
                        late.push((f.name.clone(), src, self.p.ty.size_align(ft)?.0));
                        items.push(node(":", vec![]));
                    } else {
                        items.extend(one(x));
                    }
                }
                None => items.push(node(":", vec![])),
            }
        }
        if !late.is_empty() && as_items {
            return Ok(None);
        }
        if as_items {
            // a declaration's items, one a field
            return Ok(Some(items));
        }
        let mut k = self.p.ty.run(t)?;
        k.extend(items);
        let n = self.temp();
        self.emit(node(format!("{}:", n), k));
        for (fname, src, size) in late {
            self.emit(node("memcpy", vec![node(":", vec![node(n.clone(), vec![leaf(fname)]), leaf("& address")]), wrap(src), leaf(size.to_string())]));
        }
        Ok(Some(vec![leaf(n)]))
    }

    // dst = x for a field of type ft: an array by memcpy (a C array is no value)
    fn set_field(&mut self, dst: Node, x: Vec<Node>, ft: Option<Ty<'tcx>>) -> Res<()> {
        if let Some(ft) = ft && matches!(ft.kind(), ty::Array(..)) && !matches!(x.as_slice(), [g] if g.is("0")) {
            let src = match x.as_slice() {
                [p] if self.is_path(p) => vec![p.clone(), leaf("& address")],
                [p, d] if d.is("* pointer") => vec![p.clone()],
                _ => return Err("not yet: an array field from a value".into()),
            };
            let size = self.p.ty.size_align(ft)?.0;
            self.emit(node("memcpy", vec![node(":", vec![dst, leaf("& address")]), wrap(src), leaf(size.to_string())]));
            return Ok(());
        }
        let mut a = vec![dst, leaf("=")];
        a.extend(one(x));
        self.emit_all(a);
        Ok(())
    }

    // a type the C layer holds as a union: a Rust union, an enum of
    // variants (not one that is a thin pointer)
    fn is_c_union(&mut self, t: Ty<'tcx>) -> bool {
        match t.kind() {
            ty::Adt(adt, _) if adt.is_union() => true,
            ty::Adt(adt, _) if adt.is_enum() => {
                matches!(self.p.ty.layout(t).map(|l| matches!(l.variants, rustc_abi::Variants::Multiple { .. })), Ok(true))
                    && !matches!(self.p.ty.enum_repr(t), Ok(Some(EnumRepr::NullPtr { .. })))
            }
            _ => false,
        }
    }

    // a type the C layer holds as a struct, union or array (not a scalar,
    // not an address)
    fn is_agg(&mut self, t: Ty<'tcx>) -> bool {
        if self.p.ty.is_fat_ptr(t) {
            return true;
        }
        match t.kind() {
            ty::Array(..) | ty::Closure(..) => true,
            ty::Tuple(l) => !l.is_empty(),
            ty::Adt(..) => !matches!(self.p.ty.enum_repr(t), Ok(Some(EnumRepr::NullPtr { .. }))),
            _ => false,
        }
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

    // a struct over a thin raw pointer (NonNull<T>: one field down to a
    // *const T, each struct of one field): the field names to it; None for
    // anything else
    fn ptr_steps(&mut self, t: Ty<'tcx>) -> Res<Option<Vec<Node>>> {
        let tcx = self.tcx();
        let mut cur = t;
        let mut steps = Vec::new();
        while let ty::Adt(adt, gargs) = cur.kind() {
            if !adt.is_struct() || adt.non_enum_variant().fields.len() != 1 {
                return Ok(None);
            }
            let Some(f) = self.p.ty.field_name(cur, 0, 0)? else { return Ok(None) };
            steps.push(leaf(f));
            let ft = adt.non_enum_variant().fields[FieldIdx::from_u32(0)].ty(tcx, gargs);
            cur = crate::types::unpat(tcx.normalize_erasing_regions(self.p.ty.env, ft));
        }
        if steps.is_empty() || !matches!(cur.kind(), ty::RawPtr(..)) || self.p.ty.is_fat_ptr(cur) {
            return Ok(None);
        }
        Ok(Some(steps))
    }

    fn call(&mut self, fun: ExprId, args: &[ExprId], span: Span, t: Ty<'tcx>) -> Res<Option<Vec<Node>>> {
        let tcx = self.tcx();
        let ft = self.ety(fun);
        let mut avals = Vec::new();
        let mut atys = Vec::new();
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
            // core::hint::spin_loop: a hint only (its body is each target's
            // inline asm, pause, yield): nothing
            let d = i.def_id();
            if matches!(i.def, InstanceKind::Item(_)) && tcx.crate_name(d.krate).as_str() == "core" && matches!(tcx.opt_item_name(d).as_ref().map(|s| s.as_str()), Some("spin_loop" | "pause")) {
                return Ok(None);
            }
            // llvm.prefetch (core_arch's _mm_prefetch, aho-corasick's): a hint only
            if matches!(i.def, InstanceKind::LlvmIntrinsic(_)) && tcx.opt_item_name(d).is_some_and(|s| s.as_str() == "prefetch") {
                return Ok(None);
            }
            // llvm's pshufb (core_arch's _mm_shuffle_epi8, _mm256_shuffle_epi8:
            // aho-corasick's teddy on x86_64): a loop over the bytes (simd)
            if matches!(i.def, InstanceKind::LlvmIntrinsic(_)) && tcx.opt_item_name(d).is_some_and(|s| matches!(s.as_str(), "pshufb128" | "pshufb")) {
                return self.simd("pshufb", args, t);
            }
            // core_arch's x86 cpuid (inline asm there; x86_64 only): the
            // asm function __ffrx_cpuid (x86_asm), the result by its address;
            // __cpuid(leaf) is __cpuid_count(leaf, 0)
            if matches!(i.def, InstanceKind::Item(_)) && tcx.crate_name(d.krate).as_str() == "core" && matches!(tcx.opt_item_name(d).as_ref().map(|s| s.as_str()), Some("__cpuid" | "__cpuid_count")) && tcx.def_path_str(d).contains("cpuid") {
                let mut v = self.arg_vals(args)?;
                if v.len() == 1 {
                    v.push(vec![leaf("0")]);
                }
                let r = self.decl_temp(t, None)?;
                let mut k: Vec<Node> = v.into_iter().map(wrap).collect();
                k.push(node(":", vec![leaf(r.clone()), leaf("& address")]));
                self.emit(node("__ffrx_cpuid", k));
                self.p.asm_used.insert("__ffrx_cpuid");
                return Ok(Some(vec![leaf(r)]));
            }
            // llvm's xgetbv (core_arch's _xgetbv): the asm function __ffrx_xgetbv
            if matches!(i.def, InstanceKind::LlvmIntrinsic(_)) && tcx.opt_item_name(d).is_some_and(|s| s.as_str() == "xgetbv") {
                let v = self.arg_vals(args)?;
                let k: Vec<Node> = v.into_iter().map(wrap).collect();
                self.p.asm_used.insert("__ffrx_xgetbv");
                let r = self.decl_temp(t, Some(vec![node("__ffrx_xgetbv", k)]))?;
                return Ok(Some(vec![leaf(r)]));
            }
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
                        let ft = self.ety(*f);
                        if let Some(v) = self.value(*f)? {
                            let v = if matches!(ft.kind(), ty::Array(..)) { self.arr_out(v, ft)? } else { v };
                            avals.push(wrap(v));
                            atys.push(ft);
                        }
                    }
                } else {
                    // the tuple's value (a move of a local clears its drop:
                    // &mut F's call_mut(args) passes its args on), then its fields
                    let Some(v) = self.value(*a)? else { continue };
                    let n = match v.as_slice() {
                        [x] if self.is_path(x) && x.kids.is_empty() => x.content_str(),
                        _ => self.decl_temp(at, Some(v))?,
                    };
                    let pl = Place::Path(n, vec![]);
                    let ty::Tuple(ts) = at.kind() else { return Err("rust-call".into()) };
                    for j in 0..ts.len() {
                        if let Some(fp) = self.field_place(pl.clone(), at, VariantIdx::from_u32(0), FieldIdx::from_usize(j))? {
                            let v = self.pval(fp);
                            let v = if matches!(ts[j].kind(), ty::Array(..)) { self.arr_out(v, ts[j])? } else { v };
                            avals.push(wrap(v));
                            atys.push(ts[j]);
                        }
                    }
                }
                continue;
            }
            if k == 0 && matches!(at.kind(), ty::Dynamic(..)) {
                // a dyn moved as self (Box<dyn FnOnce>'s call_once(*self, ..)):
                // its address, which the vtable's shim takes
                self.box_moved(*a);
                let pl = self.place(*a)?;
                avals.push(wrap(self.addr(pl)));
                atys.push(at);
                continue;
            }
            if let Some(v) = self.value(*a)? {
                let v = if matches!(at.kind(), ty::Array(..)) { self.arr_out(v, at)? } else { v };
                avals.push(wrap(v));
                atys.push(at);
            }
        }
        // a Rust callee's big aggregates by address (indirect): the ABI of
        // the function a FnPtr shim calls, else of the call's (a
        // ClosureOnce shim's self becomes the closure's address below)
        let rust = match inst.map(|i| i.def) {
            Some(InstanceKind::Shim(ty::ShimKind::FnPtr(_, fty))) => rust_abi(fty.fn_sig(tcx).abi()),
            _ => rust_abi(ft.fn_sig(tcx).abi()),
        };
        if rust {
            let skip = if matches!(inst.map(|i| i.def), Some(InstanceKind::Shim(ty::ShimKind::ClosureOnce { .. }))) { 1 } else { 0 };
            self.pass_addrs(&mut avals, &atys, skip)?;
        }
        // a foreign item's argument that is a struct over a pointer (a
        // NonNull: alloc's extern __rust_dealloc and __rust_realloc take
        // one, what defines them, a #[global_allocator]'s expansion or std's
        // shim, the *mut u8; one ABI for rustc): its pointer field goes, as
        // a C definition takes it too (ttpc takes no struct for a * pointer
        // parameter)
        if let Some(i) = inst
            && tcx.is_foreign_item(i.def_id())
        {
            let mut k = 0;
            for a in args.iter() {
                let at = self.ety(*a);
                if self.p.ty.is_zst(at) {
                    continue;
                }
                if k >= avals.len() {
                    break;
                }
                if let Some(steps) = self.ptr_steps(at)? {
                    let v = avals.remove(k);
                    let n = if v.kids.is_empty() && !v.is(":") { v.content_str() } else { self.decl_temp(at, Some(vec![v]))? };
                    avals.insert(k, node(n, steps));
                }
                k += 1;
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
                    let rt0 = self.ety(args[0]);
                    let r = if recv.kids.is_empty() || self.is_path(&recv) {
                        recv
                    } else {
                        let at = if rt0.is_sized(tcx, self.p.ty.env) { rt0 } else { Ty::new_mut_ptr(tcx, rt0) };
                        leaf(self.decl_temp(at, Some(vec![recv]))?)
                    };
                    // the method's address in a local first: ttpc's treserve keeps
                    // no room for a struct result of a call through a path's
                    // function pointer (s / vtable / method / ...)
                    let dyn_ty = if rt0.is_sized(tcx, self.p.ty.env) { rt0.builtin_deref(true).ok_or("not yet: a virtual call on a receiver that is no pointer")? } else { rt0 };
                    let mname = self.p.vt_field_name(dyn_ty, d);
                    let tn = show(dyn_ty).trim_start_matches("dyn ").to_string();
                    let ft = fit_name(&format!("<{}>::{} fn", tn, tcx.item_name(d)));
                    let mut fpath = r.kids.clone();
                    fpath.push(leaf("vtable"));
                    fpath.push(leaf(mname));
                    let fp = self.fresh("method");
                    self.emit(node(format!("{}:", fp), vec![leaf(ft), leaf("* pointer"), node(r.content_str(), fpath)]));
                    let mut data = r.clone();
                    data.kids.push(leaf("data"));
                    let mut path = vec![data];
                    path.extend(avals);
                    if self.p.ty.needs_track_caller(i) {
                        path.push(self.loc_arg(span)?);
                    }
                    vec![node(fp, path)]
                }
                // the glue of a type with nothing to drop: nothing (its argument
                // is a value without effects)
                InstanceKind::Shim(ty::ShimKind::DropGlue(_, None)) => return Ok(None),
                InstanceKind::Item(_) | InstanceKind::Shim(ty::ShimKind::DropGlue(..)) => {
                    let n = self.p.want(i)?;
                    if self.p.ty.needs_track_caller(i) {
                        avals.push(self.loc_arg(span)?);
                    }
                    if n == "syscall'" && tcx.is_foreign_item(i.def_id()) {
                        // glibc's syscall (C's syscall(long, ...)): riscv64's
                        // is C of the number and 7 longs, the others' asm
                        // that reads the registers: those 8 always, 0s after
                        while avals.len() < 8 {
                            avals.push(leaf("0"));
                        }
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
                    avals.insert(0, recv.clone());
                    if self.p.ty.needs_track_caller(ci) {
                        avals.push(self.loc_arg(span)?);
                    }
                    if self.p.ty.needs_drop(ct) {
                        // the closure, moved into the call: dropped after it
                        let c = node(n, avals);
                        let d = node(self.p.glue(ct)?, vec![recv]);
                        if self.p.ty.sret(t, true)? {
                            let r = self.sret_temp(t)?;
                            self.emit(Self::add_arg(c, node(":", vec![leaf(r.clone()), leaf("& address")])));
                            self.emit(d);
                            return Ok(Some(self.sret_val(r, t)));
                        }
                        if self.p.ty.is_zst(t) || t.is_never() {
                            self.emit(c);
                            self.emit(d);
                            vec![]
                        } else {
                            let r = self.decl_temp(t, Some(vec![c]))?;
                            self.emit(d);
                            vec![leaf(r)]
                        }
                    } else {
                        vec![node(n, avals)]
                    }
                }
                InstanceKind::Shim(ty::ShimKind::Clone(_, st)) => {
                    // Clone::clone of a closure or tuple (rustc's clone shim):
                    // *self, or each field's clone
                    let r = avals.remove(0);
                    let rn = if r.kids.is_empty() { r.content_str() } else { self.decl_temp(self.ety(args[0]), Some(vec![r]))? };
                    let v = self.clone_of(Place::Deref(vec![leaf(rn)]), st)?;
                    if !self.p.ty.is_zst(t) {
                        return Ok(Some(v));
                    }
                    v
                }
                ref k => return Err(format!("not yet: a call of the instance kind {:?}", k)),
            },
            _ => unreachable!(),
        };
        if self.p.ty.is_zst(t) || t.is_never() {
            self.emit_all(call);
            return Ok(None);
        }
        if rust && self.p.ty.sret(t, true)? && let [c] = call.as_slice() {
            // the result into a temp of the caller's (sret)
            let r = self.sret_temp(t)?;
            self.emit(Self::add_arg(c.clone(), node(":", vec![leaf(r.clone()), leaf("& address")])));
            return Ok(Some(self.sret_val(r, t)));
        }
        if matches!(t.kind(), ty::Array(..)) {
            // an array result is its struct (q8 a): a temp, the array its _0
            let n = self.temp();
            let mut k = self.p.ty.pass_run(t)?;
            k.extend(call);
            self.emit(node(format!("{}:", n), k));
            self.arr_names.insert(n.clone());
            return Ok(Some(vec![node(n, vec![leaf("_0")])]));
        }
        // a call through a local (a function pointer): it reads as a path
        // (t 5 / t 6), so its value goes in a temp of its own (a match on
        // it would take t 5 / t 6 / Some / _0 for a place, and call it again)
        if let [x] = call.as_slice() {
            if !x.kids.is_empty() && self.is_path(x) {
                let n = self.decl_temp(t, Some(call))?;
                return Ok(Some(vec![leaf(n)]));
            }
        }
        Ok(Some(call))
    }

    // an array's value as the struct it crosses a call as (q8 a): such a
    // struct's own _0 is the struct; else the array's address read as one
    fn arr_out(&mut self, v: Vec<Node>, t: Ty<'tcx>) -> Res<Vec<Node>> {
        // (one that needs a drop: its move was taken where its value was,
        // as for any value; the callee or the caller's place owns it now)
        let s = self.p.ty.arr_struct(t)?;
        let addr = match v.as_slice() {
            [x] if self.is_path(x) => {
                if x.kids.len() == 1 && x.kids[0].is("_0") && self.arr_names.contains(&x.content_str()) {
                    return Ok(vec![leaf(x.content_str())]);
                }
                vec![x.clone(), leaf("& address")]
            }
            // what an address holds: the address
            [.., l] if l.is("* pointer") => v[..v.len() - 1].to_vec(),
            [x] if x.is(":") && x.kids.last().is_some_and(|l| l.is("* pointer")) => x.kids[..x.kids.len() - 1].to_vec(),
            _ => return Err("not yet: an array passed from a value that is no place".into()),
        };
        Ok(vec![node(":", vec![node(":", vec![node("cast", vec![leaf(s), leaf("* pointer")]), wrap(addr)]), leaf("* pointer")])])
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
        if self.p.ty.word == 4 && i.args.first().and_then(|a| a.as_type()).is_some_and(|x| self.p.ty.is_pair(x)) {
            if let Some(v) = self.pair_intrinsic(&name, ta(0), args, t)? {
                return Ok(Some(Some(v)));
            }
        }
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
                // between integers and thin pointers: a cast, the same bits
                let bits = |p: &Prog<'tcx>, t: Ty<'tcx>| matches!(t.kind(), ty::Int(_) | ty::Uint(_) | ty::FnPtr(..)) || (matches!(t.kind(), ty::RawPtr(..) | ty::Ref(..)) && !p.ty.is_fat_ptr(t));
                if let Some(x) = &v && bits(self.p, src) && bits(self.p, dst) {
                    let c = node("cast", self.p.ty.run(dst)?);
                    return Ok(Some(Some(vec![node(":", vec![c, wrap(x.clone())])])));
                }
                // else a load through a cast pointer, where the source is as
                // aligned as the result (not an array: those copy by memcpy)
                if let Some(x) = &v && !matches!(src.kind(), ty::Array(..)) && !matches!(dst.kind(), ty::Array(..)) && self.p.ty.size_align(dst)?.1 <= self.p.ty.size_align(src)?.1 {
                    let from = match x.as_slice() {
                        [n] if self.is_path(n) => node(":", vec![n.clone(), leaf("& address")]),
                        _ => {
                            let n = self.decl_temp(src, Some(x.clone()))?;
                            node(":", vec![leaf(n), leaf("& address")])
                        }
                    };
                    // (the pointer in a temp of its own: p / * pointer is a
                    // value wherever one goes, an item among a struct's too)
                    let mut pr = self.p.ty.run(dst)?;
                    pr.push(leaf("* pointer"));
                    let pn = self.temp();
                    let mut k = pr.clone();
                    k.push(node(":", vec![node("cast", pr), from]));
                    self.emit(node(format!("{}:", pn), k));
                    return Ok(Some(Some(vec![leaf(pn), leaf("* pointer")])));
                }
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
            // volatile: the C layer has no word for it, and csema writes C's
            // volatile accesses as plain ones; so a read and a write as
            // read_via_copy's and write_via_move's
            "read_via_copy" | "volatile_load" => {
                let v = self.value(args[0])?.ok_or("a read of nothing")?;
                Some(self.pval(Place::Deref(v)))
            }
            "write_via_move" | "volatile_store" => {
                let v = self.arg_vals(args)?;
                let xt = self.ety(args[1]);
                if !v[1].is_empty() && matches!(xt.kind(), ty::Array(..)) {
                    // an array (Box::new([u64; 4])): a C array copies by memcpy
                    let src = match v[1].as_slice() {
                        [x] if self.is_path(x) => vec![x.clone(), leaf("& address")],
                        _ => vec![leaf(self.decl_temp(xt, Some(v[1].clone()))?), leaf("& address")],
                    };
                    let size = self.p.ty.size_align(xt)?.0;
                    self.emit(node("memcpy", vec![wrap(v[0].clone()), wrap(src), leaf(size.to_string())]));
                } else if !v[1].is_empty() {
                    let mut a = self.pval(Place::Deref(v[0].clone()));
                    a.push(leaf("="));
                    a.push(wrap(v[1].clone()));
                    self.emit_all(a);
                }
                None
            }
            "write_box_via_move" => {
                // vec!'s: x into the box's memory (Box<MaybeUninit<T>>), the box back
                let tcx = self.tcx();
                let t = ta(0);
                let bt = self.ety(args[0]);
                let bv = self.value(args[0])?.ok_or("a box of nothing")?;
                let bn = match bv.as_slice() {
                    [x] if self.is_path(x) && x.kids.is_empty() => x.content_str(),
                    _ => self.decl_temp(bt, Some(bv))?,
                };
                let xv = self.value(args[1])?;
                if let Some(xv) = xv {
                    if !self.p.ty.is_zst(t) {
                        let xn = match xv.as_slice() {
                            [x] if self.is_path(x) => vec![x.clone()],
                            _ => vec![leaf(self.decl_temp(t, Some(xv))?)],
                        };
                        // Box(Unique(NonNull(*const T)), A): field 0 down to the pointer
                        let mut pl = Place::Path(bn.clone(), vec![]);
                        let mut ft = bt;
                        while let ty::Adt(adt, fa) = ft.kind() {
                            let nt = adt.non_enum_variant().fields[FieldIdx::from_u32(0)].ty(tcx, fa);
                            let nt = crate::types::unpat(tcx.normalize_erasing_regions(self.p.ty.env, nt));
                            pl = self.field_place(pl, ft, VariantIdx::from_u32(0), FieldIdx::from_u32(0))?.ok_or("a box without a pointer")?;
                            ft = nt;
                        }
                        let ptr = self.pval(pl);
                        let size = self.p.ty.size_align(t)?.0;
                        let mut src = xn;
                        src.push(leaf("& address"));
                        self.emit(node("memcpy", vec![wrap(ptr), node(":", src), leaf(size.to_string())]));
                    }
                }
                Some(vec![leaf(bn)])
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
            // the bit counts: glibc's builtins page (gcc's __builtin_ctzll ...),
            // on the value zero-extended to 64 bits; a count of 0 is the width
            // atomics: glibc-in-ff's __atomic_*_N (gcc's libatomic calls), the
            // ordering as C's (Rust: relaxed 0 release 1 acquire 2 acqrel 3
            // seqcst 4; C: relaxed 0 acquire 2 release 3 acq_rel 4 seq_cst 5)
            n if n.starts_with("atomic_") => {
                let cord = |k: usize| -> Res<String> {
                    let c = i.args.const_at(k);
                    // an enum's valtree: a branch, its variant's index first
                    let l = c.try_to_leaf().or_else(|| c.try_to_branch().and_then(|b| b.first()).and_then(|x| x.try_to_leaf()));
                    let o = l.ok_or_else(|| format!("not yet: the ordering {}", show(c)))?.to_bits_unchecked();
                    Ok(match o { 0 => "0", 1 => "3", 2 => "2", 3 => "4", _ => "5" }.to_string())
                };
                let nargs = i.args.len();
                if n == "atomic_fence" || n == "atomic_singlethreadfence" {
                    let f = if n == "atomic_fence" { "__atomic_thread_fence" } else { "__atomic_signal_fence" };
                    self.emit(node(f, vec![leaf(cord(nargs - 1)?)]));
                    return Ok(Some(None));
                }
                let vt = ta(0);
                let size = self.p.ty.size_align(vt)?.0;
                if ![1, 2, 4, 8].contains(&size) {
                    return Err(format!("not yet: {} of {}", n, show(vt)));
                }
                let uw = int_word(size * 8, false);
                let v = self.arg_vals(args)?;
                let ptr = |x: &Vec<Node>| vec![node("cast", vec![leaf("void"), leaf("* pointer")]), wrap(x.clone())];
                let as_u = |x: &Vec<Node>| vec![node("cast", vec![leaf(uw.clone())]), wrap(x.clone())];
                let back = |s: &mut Self, call: Node| -> Res<Vec<Node>> { Ok(vec![node("cast", s.p.ty.run(vt)?), node(":", vec![call])]) };
                let op = match n {
                    "atomic_load" => "load",
                    "atomic_store" => "store",
                    "atomic_xchg" => "exchange",
                    "atomic_xadd" => "fetch_add",
                    "atomic_xsub" => "fetch_sub",
                    "atomic_and" => "fetch_and",
                    "atomic_or" => "fetch_or",
                    "atomic_xor" => "fetch_xor",
                    "atomic_nand" => "fetch_nand",
                    "atomic_cxchg" | "atomic_cxchgweak" => "compare_exchange",
                    "atomic_max" | "atomic_umax" | "atomic_min" | "atomic_umin" => {
                        // C has no fetch_max: a compare-exchange loop on the
                        // old value (its type's own comparison: signed for
                        // max/min, unsigned for umax/umin); its old value
                        let ld = back(self, node(format!("__atomic_load_{}", size), vec![node(":", ptr(&v[0])), leaf("0")]))?;
                        let old = self.decl_temp(vt, Some(ld))?;
                        let x = self.decl_temp(vt, Some(v[1].clone()))?;
                        let nw = self.temp();
                        let cmp = if n.ends_with("max") { ">" } else { "<" };
                        let cas = node(
                            format!("__atomic_compare_exchange_{}", size),
                            vec![node(":", ptr(&v[0])), node(":", vec![leaf(old.clone()), leaf("& address")]), node(":", as_u(&vec![leaf(nw.clone())])), leaf(cord(nargs - 1)?), leaf("0")],
                        );
                        let mut body = vec![leaf("1")];
                        let mut d = self.p.ty.run(vt)?;
                        d.push(leaf(old.clone()));
                        body.push(node(format!("{}:", nw), d));
                        body.push(node("if", vec![node(":", vec![leaf(x.clone()), leaf(cmp), leaf(old.clone())]), leaf(nw.clone()), leaf("="), leaf(x)]));
                        body.push(node("if", vec![node(":", vec![cas]), leaf("break")]));
                        self.emit(node("while", body));
                        return Ok(Some(Some(vec![leaf(old)])));
                    }
                    _ => return Err(format!("not yet: the intrinsic {}", n)),
                };
                let f = format!("__atomic_{}_{}", op, size);
                match op {
                    "load" => {
                        let call = node(f, vec![node(":", ptr(&v[0])), leaf(cord(nargs - 1)?)]);
                        let val = back(self, call)?;
                        Some(vec![leaf(self.decl_temp(t, Some(val))?)])
                    }
                    "store" => {
                        self.emit(node(f, vec![node(":", ptr(&v[0])), node(":", as_u(&v[1])), leaf(cord(nargs - 1)?)]));
                        None
                    }
                    "compare_exchange" => {
                        // (old, ok): the expected value in a temp the call rewrites;
                        // libatomic's call has no weak (gcc's builtin has):
                        // ptr, expected, desired, success, failure (arm's
                        // __atomic_compare_exchange_8 is C of those 5; a
                        // strong exchange does for cxchgweak)
                        let e = self.decl_temp(vt, Some(v[1].clone()))?;
                        let call = node(f, vec![node(":", ptr(&v[0])), node(":", vec![leaf(e.clone()), leaf("& address")]), node(":", as_u(&v[2])), leaf(cord(nargs - 2)?), leaf(cord(nargs - 1)?)]);
                        let ok = self.decl_temp(tcx.types.u8, Some(vec![node(":", vec![call])]))?;
                        let r = self.decl_temp(t, None)?;
                        let n0 = self.p.ty.field_name(t, 0, 0)?.ok_or("cxchg's tuple")?;
                        let n1 = self.p.ty.field_name(t, 0, 1)?.ok_or("cxchg's tuple")?;
                        let f0 = self.field_of_value(vec![leaf(r.clone())], &n0, t)?;
                        let f1 = self.field_of_value(vec![leaf(r.clone())], &n1, t)?;
                        self.emit_all(vec![f0[0].clone(), leaf("="), leaf(e)]);
                        self.emit_all(vec![f1[0].clone(), leaf("="), leaf(ok)]);
                        Some(vec![leaf(r)])
                    }
                    _ => {
                        let call = node(f, vec![node(":", ptr(&v[0])), node(":", as_u(&v[1])), leaf(cord(nargs - 1)?)]);
                        let val = back(self, call)?;
                        Some(vec![leaf(self.decl_temp(t, Some(val))?)])
                    }
                }
            }
            "ctpop" | "ctlz" | "cttz" | "ctlz_nonzero" | "cttz_nonzero" => {
                let it = ta(0);
                let bits = self.p.ty.size_align(it)?.0 * 8;
                if bits == 128 {
                    // two u64 halves: lo, hi
                    let v = self.arg_vals(args)?;
                    let x = self.decl_temp(tcx.types.u128, Some(vec![node("cast", vec![leaf("u128")]), wrap(v[0].clone())]))?;
                    let lo = self.decl_temp(tcx.types.u64, Some(vec![node("cast", vec![leaf("u64")]), leaf(x.clone())]))?;
                    let hi = self.decl_temp(tcx.types.u64, Some(vec![node("cast", vec![leaf("u64")]), node(":", vec![leaf(x), leaf(">>"), leaf("64")])]))?;
                    let b = |f: &str, x: &str| node(":", vec![node("cast", vec![leaf("u32")]), node(":", vec![node(f.to_string(), vec![leaf(x.to_string())])])]);
                    let base = name.trim_end_matches("_nonzero");
                    if base == "ctpop" {
                        let n = self.decl_temp(t, Some(vec![b("__builtin_popcountll", &lo), leaf("+"), b("__builtin_popcountll", &hi)]))?;
                        return Ok(Some(Some(vec![leaf(n)])));
                    }
                    // ctlz: hi's, or 64 + lo's; cttz: lo's, or 64 + hi's; 128 for 0
                    let (f, first, second) = if base == "ctlz" { ("__builtin_clzll", &hi, &lo) } else { ("__builtin_ctzll", &lo, &hi) };
                    let n = self.decl_temp(t, Some(vec![leaf("128")]))?;
                    let k1 = vec![node(":", vec![leaf(first.clone()), leaf("!="), leaf("0")]), leaf(n.clone()), leaf("="), b(f, first)];
                    self.emit(node("if", k1));
                    let k2 = vec![
                        node(":", vec![node(":", vec![leaf(first.clone()), leaf("=="), leaf("0")]), leaf("&&"), node(":", vec![leaf(second.clone()), leaf("!="), leaf("0")])]),
                        leaf(n.clone()),
                        leaf("="),
                        node(":", vec![leaf("64"), leaf("+"), b(f, second)]),
                    ];
                    self.emit(node("if", k2));
                    return Ok(Some(Some(vec![leaf(n)])));
                }
                if bits > 64 {
                    return Err(format!("not yet: {} of {}", name, show(it)));
                }
                let v = self.arg_vals(args)?;
                let uw = int_word(bits, false);
                let x = self.decl_temp(tcx.types.u64, Some(vec![node("cast", vec![leaf("u64")]), node(":", vec![node("cast", vec![leaf(uw)]), wrap(v[0].clone())])]))?;
                let b = |f: &str, x: &str| vec![node("cast", vec![leaf("u32")]), node(":", vec![node(f.to_string(), vec![leaf(x.to_string())])])];
                let base = name.trim_end_matches("_nonzero");
                let f = match base { "ctpop" => "__builtin_popcountll", "ctlz" => "__builtin_clzll", _ => "__builtin_ctzll" };
                let mut val = b(f, &x);
                if base == "ctlz" && bits < 64 {
                    val = vec![node(":", val), leaf("-"), leaf((64 - bits).to_string())];
                }
                if base == "ctpop" || name.ends_with("_nonzero") {
                    let n = self.decl_temp(t, Some(val))?;
                    return Ok(Some(Some(vec![leaf(n)])));
                }
                let n = self.decl_temp(t, Some(vec![leaf(bits.to_string())]))?;
                let mut k = vec![node(":", vec![leaf(x), leaf("!="), leaf("0")]), leaf(n.clone()), leaf("=")];
                k.push(node(":", val));
                self.emit(node("if", k));
                Some(vec![leaf(n)])
            }
            // carrying_mul_add(a, b, c, d) of u64s on a target of 4-byte words
            // (arm; core::fmt's u64 printing): a * b + c + d as (low, high)
            // by 32-bit halves, as its fallback's u128 the C layer has none
            // of there
            "carrying_mul_add" if self.p.ty.word == 4 && ta(0) == tcx.types.u64 => {
                let u = tcx.types.u64;
                let v = self.arg_vals(args)?;
                let mut x = Vec::new();
                for a in &v {
                    x.push(self.decl_temp(u, Some(a.clone()))?);
                }
                let m = "4294967295";
                let g = |a: Vec<Node>| node(":", a);
                let lo32 = |n: &str| g(vec![leaf(n), leaf("&"), leaf(m)]);
                let hi32 = |n: &str| g(vec![leaf(n), leaf(">>"), leaf("32")]);
                let (a0, a1, b0, b1) = (lo32(&x[0]), hi32(&x[0]), lo32(&x[1]), hi32(&x[1]));
                let p00 = self.decl_temp(u, Some(vec![a0.clone(), leaf("*"), b0.clone()]))?;
                let p01 = self.decl_temp(u, Some(vec![a0, leaf("*"), b1.clone()]))?;
                let p10 = self.decl_temp(u, Some(vec![a1.clone(), leaf("*"), b0]))?;
                let p11 = self.decl_temp(u, Some(vec![a1, leaf("*"), b1]))?;
                let mid = self.decl_temp(u, Some(vec![hi32(&p00), leaf("+"), lo32(&p01), leaf("+"), lo32(&p10)]))?;
                let lo = self.decl_temp(u, Some(vec![g(vec![leaf(mid.clone()), leaf("<<"), leaf("32")]), leaf("|"), lo32(&p00)]))?;
                let hi = self.decl_temp(u, Some(vec![leaf(p11), leaf("+"), hi32(&p01), leaf("+"), hi32(&p10), leaf("+"), hi32(&mid)]))?;
                // + c, + d: a carry into high when low wraps
                for add in [&x[2], &x[3]] {
                    self.emit_all(vec![leaf(lo.clone()), leaf("="), g(vec![leaf(lo.clone()), leaf("+"), leaf(add.clone())])]);
                    self.emit(node("if", vec![g(vec![leaf(lo.clone()), leaf("<"), leaf(add.clone())]), leaf(hi.clone()), leaf("="), g(vec![leaf(hi.clone()), leaf("+"), leaf("1")])]));
                }
                let r = self.decl_temp(t, None)?;
                let n0 = self.p.ty.field_name(t, 0, 0)?.ok_or("carrying_mul_add's tuple")?;
                let n1 = self.p.ty.field_name(t, 0, 1)?.ok_or("carrying_mul_add's tuple")?;
                let f0 = self.field_of_value(vec![leaf(r.clone())], &n0, t)?;
                let f1 = self.field_of_value(vec![leaf(r.clone())], &n1, t)?;
                self.emit_all(vec![f0[0].clone(), leaf("="), leaf(lo)]);
                self.emit_all(vec![f1[0].clone(), leaf("="), leaf(hi)]);
                Some(vec![leaf(r)])
            }
            // type_id_eq(a, b): TypeId's 16 bytes the same (its fallback body
            // compares them as u128s, which arm's C layer has none of)
            "type_id_eq" => {
                let size = self.p.ty.size_align(self.ety(args[0]))?.0;
                let mut ps = Vec::new();
                for a in args {
                    let pl = self.place(*a)?;
                    let mut c = vec![node("cast", vec![leaf("void"), leaf("* pointer")])];
                    c.extend(one(self.addr(pl)));
                    ps.push(node(":", c));
                }
                ps.push(leaf(size.to_string()));
                Some(vec![node(":", vec![node("memcmp", ps), leaf("=="), leaf("0")])])
            }
            // memcmp's sign, as glibc's
            "raw_eq" => {
                // raw_eq(&a, &b): their bytes the same (T has no padding)
                let size = self.p.ty.size_align(ta(0))?.0;
                let v = self.arg_vals(args)?;
                let vp = |x: &Vec<Node>| { let mut c = vec![node("cast", vec![leaf("void"), leaf("* pointer")])]; c.extend(one(x.clone())); node(":", c) };
                Some(vec![node(":", vec![node("memcmp", vec![vp(&v[0]), vp(&v[1]), leaf(size.to_string())]), leaf("=="), leaf("0")])])
            }
            "compare_bytes" => {
                let v = self.arg_vals(args)?;
                Some(vec![node("memcmp", vec![wrap(v[0].clone()), wrap(v[1].clone()), wrap(v[2].clone())])])
            }
            "bswap" => {
                let it = ta(0);
                let bits = self.p.ty.size_align(it)?.0 * 8;
                let v = self.arg_vals(args)?;
                if bits == 8 {
                    return Ok(Some(Some(v[0].clone())));
                }
                if bits > 64 {
                    return Err(format!("not yet: bswap of {}", show(it)));
                }
                let uw = int_word(bits, false);
                let f = format!("__builtin_bswap{}", bits);
                let c = node(f, vec![node(":", vec![node("cast", vec![leaf(uw)]), wrap(v[0].clone())])]);
                Some(vec![node("cast", self.p.ty.run(t)?), node(":", vec![c])])
            }
            "bitreverse" => {
                // swap bits by 1, 2 and 4 within each byte, then the bytes
                let it = ta(0);
                let bits = self.p.ty.size_align(it)?.0 * 8;
                if bits > 64 {
                    return Err(format!("not yet: bitreverse of {}", show(it)));
                }
                let v = self.arg_vals(args)?;
                let ut = match bits { 8 => tcx.types.u8, 16 => tcx.types.u16, 32 => tcx.types.u32, _ => tcx.types.u64 };
                let uw = int_word(bits, false);
                let x = self.decl_temp(ut, Some(vec![node("cast", vec![leaf(uw)]), wrap(v[0].clone())]))?;
                let all = if bits == 64 { u64::MAX } else { (1u64 << bits) - 1 };
                for (s, m) in [(1, 0x5555_5555_5555_5555u64), (2, 0x3333_3333_3333_3333), (4, 0x0f0f_0f0f_0f0f_0f0f)] {
                    let mn = self.int_node((m & all) as u128, ut);
                    let hi = node(":", vec![node(":", vec![leaf(x.clone()), leaf(">>"), leaf(s.to_string())]), leaf("&"), mn.clone()]);
                    let lo = node(":", vec![node(":", vec![leaf(x.clone()), leaf("&"), mn]), leaf("<<"), leaf(s.to_string())]);
                    self.emit_all(vec![leaf(x.clone()), leaf("="), node(":", vec![hi, leaf("|"), lo])]);
                }
                if bits > 8 {
                    let c = node(format!("__builtin_bswap{}", bits), vec![leaf(x.clone())]);
                    self.emit_all(vec![leaf(x.clone()), leaf("="), node("cast", vec![leaf(uw)]), node(":", vec![c])]);
                }
                Some(vec![node("cast", self.p.ty.run(t)?), node(":", vec![leaf(x)])])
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
                            let d = self.decl_temp(t, Some(vec![self.int_node(ds[0], t)]))?;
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
            "catch_unwind" => {
                // panic=abort: no panic unwinds to it; try_fn(data), then 0
                // (catch_fn is never called)
                let v = self.arg_vals(&args[..2])?;
                let f = self.decl_temp(self.ety(args[0]), Some(v[0].clone()))?;
                self.emit(node(f, vec![wrap(v[1].clone())]));
                Some(vec![leaf("0")])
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
            // the check of an inhabited type holds: nothing
            "assert_inhabited" => {
                let t0 = ta(0);
                if self.p.ty.layout(t0)?.is_uninhabited() {
                    return Err(format!("not yet: {} of the uninhabited {}", name, show(t0)));
                }
                None
            }
            // mem::zeroed's, MaybeUninit::uninit().assume_init()'s: rustc's
            // check of the type, while compiling (its panic only where it fails)
            "assert_zero_valid" | "assert_mem_uninitialized_valid" => {
                let t0 = ta(0);
                let req = if name == "assert_zero_valid" { rustc_middle::ty::layout::ValidityRequirement::Zero } else { rustc_middle::ty::layout::ValidityRequirement::UninitMitigated0x01Fill };
                if !tcx.check_validity_requirement((req, self.p.ty.env.as_query_input(t0))).unwrap_or(false) {
                    return Err(format!("not yet: {} of {}, which fails it", name, show(t0)));
                }
                None
            }
            // run time: no UB checks (as -Copt-level=2 without debug
            // assertions), nothing known while compiling
            "ub_checks" | "contract_checks" | "overflow_checks" | "is_val_statically_known" => Some(vec![leaf("0")]),
            "size_of_val" | "align_of_val" if matches!(ta(0).kind(), ty::Adt(..)) && !ta(0).is_sized(tcx, self.p.ty.env) => {
                // a custom DST's (rustc's size_and_align_of_dst): the tail at
                // its offset rounded to its align, the whole to the larger align
                let st = ta(0);
                let ty::Adt(adt, aa) = st.kind() else { unreachable!() };
                let last = adt.non_enum_variant().fields.len() - 1;
                let tt = crate::types::unpat(tcx.normalize_erasing_regions(self.p.ty.env, adt.non_enum_variant().fields[FieldIdx::from_usize(last)].ty(tcx, aa)));
                let l = self.p.ty.layout(st)?;
                let off = l.fields.offset(last).bytes();
                let sa = l.align.abi.bytes();
                let at = self.ety(args[0]);
                let v = self.value(args[0])?.ok_or("a size of nothing")?;
                let n = match v.as_slice() {
                    [x] if self.is_path(x) => x.clone(),
                    _ => leaf(self.decl_temp(at, Some(v))?),
                };
                let mut path = |f: &[&str]| { let mut x = n.clone(); x.kids.extend(f.iter().map(|s| leaf(*s))); x };
                let (tsz, tal): (Vec<Node>, Vec<Node>) = match tt.kind() {
                    ty::Dynamic(..) => (vec![path(&["vtable", "size"])], vec![path(&["vtable", "align'"])]),
                    ty::Slice(_) | ty::Str => {
                        let et = match tt.kind() { ty::Slice(e) => *e, _ => tcx.types.u8 };
                        let el = self.p.ty.layout(et)?;
                        (vec![path(&["len"]), leaf("*"), leaf(el.size.bytes().to_string())], vec![leaf(el.align.abi.bytes().to_string())])
                    }
                    _ => return Err(format!("not yet: {} of {}", name, show(st))),
                };
                let u = tcx.types.usize;
                let a = self.decl_temp(u, Some(tal))?;
                let fa = self.decl_temp(u, Some(vec![leaf(sa.to_string())]))?;
                self.emit(node("if", vec![node(":", vec![leaf(a.clone()), leaf(">"), leaf(fa.clone())]), leaf(fa.clone()), leaf("="), leaf(a.clone())]));
                if name == "align_of_val" {
                    Some(vec![leaf(fa)])
                } else {
                    let o = self.decl_temp(u, Some(vec![node(":", vec![node(":", vec![leaf(off.to_string()), leaf("+"), leaf(a.clone()), leaf("-"), leaf("1")]), leaf("/"), leaf(a.clone())]), leaf("*"), leaf(a)]))?;
                    let mut e = vec![leaf(o), leaf("+")];
                    e.push(node(":", tsz));
                    let s = self.decl_temp(u, Some(e))?;
                    Some(vec![node(":", vec![node(":", vec![leaf(s), leaf("+"), leaf(fa.clone()), leaf("-"), leaf("1")]), leaf("/"), leaf(fa.clone())]), leaf("*"), leaf(fa)])
                }
            }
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
            "size_of_val" | "align_of_val" if matches!(ta(0).kind(), ty::Dynamic(..)) => {
                // a dyn's: its vtable's size or align
                let at = self.ety(args[0]);
                let v = self.value(args[0])?.ok_or("a size of nothing")?;
                let n = match v.as_slice() {
                    [x] if self.is_path(x) => x.clone(),
                    _ => leaf(self.decl_temp(at, Some(v))?),
                };
                let mut kids = n.kids.clone();
                kids.extend([leaf("vtable"), leaf(if name == "size_of_val" { "size" } else { "align'" })]);
                Some(vec![node(n.content_str(), kids)])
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
                let mut tys = vec![];
                if let ExprKind::Tuple { fields } = &self.thir[a0].kind {
                    let fs: Vec<ExprId> = fields.iter().copied().collect();
                    for f in fs {
                        if let Some(v) = self.value(f)? {
                            av.push(wrap(v));
                            tys.push(self.ety(f));
                        }
                    }
                } else {
                    let at = self.ety(a0);
                    let pl = self.place(a0)?;
                    let ty::Tuple(ts) = at.kind() else { return Err("const_eval_select's arguments".into()) };
                    for j in 0..ts.len() {
                        if let Some(fp) = self.field_place(pl.clone(), at, VariantIdx::from_u32(0), FieldIdx::from_usize(j))? {
                            av.push(wrap(self.pval(fp)));
                            tys.push(ts[j]);
                        }
                    }
                }
                if def_rust(tcx, *gd) {
                    self.pass_addrs(&mut av, &tys, 0)?;
                }
                if self.p.ty.needs_track_caller(gi) {
                    av.push(self.loc_arg(span)?);
                }
                let c = if av.is_empty() { leaf(n) } else { node(n, av) };
                if self.p.ty.sret(t, def_rust(tcx, *gd))? {
                    let r = self.sret_temp(t)?;
                    self.emit(Self::add_arg(c, node(":", vec![leaf(r.clone()), leaf("& address")])));
                    return Ok(Some(Some(self.sret_val(r, t))));
                }
                if self.p.ty.is_zst(t) || t.is_never() {
                    self.emit(c);
                    None
                } else {
                    Some(vec![c])
                }
            }
            n if n.starts_with("simd_") => self.simd(n, args, t)?,
            _ => return Ok(None),
        };
        Ok(Some(r))
    }

    // a repr(simd) type's lanes: the element type, the count, the array field
    fn simd_lanes(&mut self, t: Ty<'tcx>) -> Res<(Ty<'tcx>, u64, String)> {
        let tcx = self.tcx();
        let ty::Adt(adt, args) = t.kind() else { return Err(format!("not yet: a SIMD value of {}", show(t))) };
        let ft = adt.non_enum_variant().fields[FieldIdx::from_u32(0)].ty(tcx, args);
        let ft = crate::types::unpat(tcx.normalize_erasing_regions(self.p.ty.env, ft));
        let ty::Array(e, _) = ft.kind() else { return Err(format!("not yet: a SIMD type of no array, {}", show(t))) };
        let n = self.p.ty.layout(ft)?.fields.count() as u64;
        let f = self.p.ty.field_name(t, 0, 0)?.ok_or("a SIMD type without its array")?;
        Ok((*e, n, f))
    }

    // core::simd's intrinsics (str::contains' simd_contains on x86_64 and
    // aarch64): each a loop over the lanes, on the vectors' arrays
    fn simd(&mut self, name: &str, args: &[ExprId], t: Ty<'tcx>) -> Res<Option<Vec<Node>>> {
        let tcx = self.tcx();
        let v = self.arg_vals(args)?;
        // each vector argument in a temp of its own: its lanes by path
        let mut vs = Vec::new();
        for (k, a) in args.iter().enumerate() {
            let at = self.ety(*a);
            let n = match v[k].as_slice() {
                [x] if self.is_path(x) && x.kids.is_empty() => x.text(),
                _ => self.decl_temp(at, Some(v[k].clone()))?,
            };
            vs.push((n, at));
        }
        let lane = |n: &str, f: &str, i: &str| node(n.to_string(), vec![leaf(f.to_string()), leaf(i.to_string())]);
        let i = self.fresh("lane");
        let lp = |me: &mut Self, count: u64, body: Vec<Node>| {
            me.emit(node(format!("{}:", i), vec![leaf("u64"), leaf("0")]));
            let mut k = vec![node(":", vec![leaf(i.clone()), leaf("<"), leaf(count.to_string())])];
            k.extend(body);
            k.extend([leaf(i.clone()), leaf("++")]);
            me.emit(node("while", k));
        };
        let bin = match name {
            "simd_eq" => Some(("==", true)),
            "simd_ne" => Some(("!=", true)),
            "simd_lt" => Some(("<", true)),
            "simd_le" => Some(("<=", true)),
            "simd_gt" => Some((">", true)),
            "simd_ge" => Some((">=", true)),
            "simd_and" => Some(("&", false)),
            "simd_or" => Some(("|", false)),
            "simd_xor" => Some(("^", false)),
            "simd_add" => Some(("+", false)),
            "simd_sub" => Some(("-", false)),
            "simd_mul" => Some(("*", false)),
            // (a shift's count is below the lane's bits: core_arch checks
            // its immediate first; >> of a signed lane is arithmetic)
            "simd_shl" => Some(("<<", false)),
            "simd_shr" => Some((">>", false)),
            _ => None,
        };
        if let Some((op, cmp)) = bin {
            // a comparison's lane: -1 (all ones) where it holds, else 0
            let (et, n, f) = self.simd_lanes(t)?;
            let (_, _, fa) = self.simd_lanes(vs[0].1)?;
            let o = self.decl_temp(t, None)?;
            let ex = node(":", vec![lane(&vs[0].0, &fa, &i), leaf(op), lane(&vs[1].0, &fa, &i)]);
            let ex = if cmp { node(":", vec![leaf("0"), leaf("-"), ex]) } else { ex };
            let mut c = vec![node("cast", self.p.ty.run(et)?)];
            c.push(ex);
            lp(self, n, vec![lane(&o, &f, &i), leaf("="), node(":", c)]);
            return Ok(Some(vec![leaf(o)]));
        }
        match name {
            "simd_splat" => {
                let (_, n, f) = self.simd_lanes(t)?;
                let o = self.decl_temp(t, None)?;
                lp(self, n, vec![lane(&o, &f, &i), leaf("="), leaf(vs[0].0.clone())]);
                Ok(Some(vec![leaf(o)]))
            }
            "simd_reduce_all" | "simd_reduce_any" => {
                let (_, n, f) = self.simd_lanes(vs[0].1)?;
                let all = name == "simd_reduce_all";
                let r = self.decl_temp(t, Some(vec![leaf(if all { "1" } else { "0" })]))?;
                let test = node(":", vec![lane(&vs[0].0, &f, &i), leaf(if all { "==" } else { "!=" }), leaf("0")]);
                lp(self, n, vec![node("if", vec![test, leaf(r.clone()), leaf("="), leaf(if all { "0" } else { "1" })])]);
                Ok(Some(vec![leaf(r)]))
            }
            "simd_bitmask" => {
                // bit i: lane i (little endian, as all four targets)
                let (_, n, f) = self.simd_lanes(vs[0].1)?;
                if !t.is_integral() {
                    return Err(format!("not yet: simd_bitmask to {}", show(t)));
                }
                let r = self.decl_temp(t, Some(vec![leaf("0")]))?;
                let mut one = vec![node("cast", self.p.ty.run(t)?)];
                one.push(leaf("1"));
                let bit = node(":", vec![node(":", one), leaf("<<"), leaf(i.clone())]);
                let test = node(":", vec![lane(&vs[0].0, &f, &i), leaf("!="), leaf("0")]);
                lp(self, n, vec![node("if", vec![test, leaf(r.clone()), leaf("="), node(":", vec![leaf(r.clone()), leaf("|"), bit])])]);
                Ok(Some(vec![leaf(r)]))
            }
            "simd_shuffle" => {
                // out lane i: lane idx[i] of a, then b's
                let (_, n, f) = self.simd_lanes(t)?;
                let (_, m, fa) = self.simd_lanes(vs[0].1)?;
                let (_, _, fi) = self.simd_lanes(vs[2].1)?;
                let o = self.decl_temp(t, None)?;
                let k = self.decl_temp(tcx.types.u64, Some(vec![leaf("0")]))?;
                let body = vec![
                    leaf(k.clone()),
                    leaf("="),
                    node(":", vec![node("cast", vec![leaf("u64")]), lane(&vs[2].0, &fi, &i)]),
                    node("if", vec![node(":", vec![leaf(k.clone()), leaf("<"), leaf(m.to_string())]), lane(&o, &f, &i), leaf("="), lane(&vs[0].0, &fa, &k)]),
                    node(
                        "if",
                        vec![
                            node(":", vec![leaf(k.clone()), leaf(">="), leaf(m.to_string())]),
                            leaf(k.clone()),
                            leaf("="),
                            node(":", vec![leaf(k.clone()), leaf("-"), leaf(m.to_string())]),
                            lane(&o, &f, &i),
                            leaf("="),
                            lane(&vs[1].0, &fa, &k),
                        ],
                    ),
                ];
                lp(self, n, body);
                Ok(Some(vec![leaf(o)]))
            }
            "simd_reduce_or" | "simd_reduce_and" | "simd_reduce_xor" => {
                let (_, n, f) = self.simd_lanes(vs[0].1)?;
                let (op, init) = match name {
                    "simd_reduce_or" => ("|", "0"),
                    "simd_reduce_xor" => ("^", "0"),
                    _ => ("&", "-1"),
                };
                let mut c = vec![node("cast", self.p.ty.run(t)?)];
                c.push(leaf(init));
                let r = self.decl_temp(t, Some(vec![node(":", c)]))?;
                lp(self, n, vec![leaf(r.clone()), leaf("="), node(":", vec![leaf(r.clone()), leaf(op), lane(&vs[0].0, &f, &i)])]);
                Ok(Some(vec![leaf(r)]))
            }
            "simd_cast" | "simd_as" => {
                // each lane converted (integers: truncated or extended, as `as`)
                let (et, n, f) = self.simd_lanes(t)?;
                let (at, _, fa) = self.simd_lanes(vs[0].1)?;
                if !(et.is_integral() && at.is_integral()) {
                    return Err(format!("not yet: {} of {} to {}", name, show(at), show(et)));
                }
                let o = self.decl_temp(t, None)?;
                let mut c = vec![node("cast", self.p.ty.run(et)?)];
                c.push(lane(&vs[0].0, &fa, &i));
                lp(self, n, vec![lane(&o, &f, &i), leaf("="), node(":", c)]);
                Ok(Some(vec![leaf(o)]))
            }
            "simd_saturating_sub" | "simd_saturating_add" => {
                // unsigned lanes: clamped at 0 and the maximum; signed ones
                // (below 64 bits) by an i64 clamped to the lane's range
                let (et, n, f) = self.simd_lanes(t)?;
                let bits = self.p.ty.size_align(et)?.0 * 8;
                let sub = name == "simd_saturating_sub";
                let (a, b) = (lane(&vs[0].0, &f, &i), lane(&vs[1].0, &f, &i));
                let o = self.decl_temp(t, None)?;
                let body = if !et.is_signed() {
                    let max = if bits == 64 { u64::MAX.to_string() } else { ((1u64 << bits) - 1).to_string() };
                    let (test, then, other) = if sub {
                        (node(":", vec![a.clone(), leaf(">="), b.clone()]), node(":", vec![a.clone(), leaf("-"), b.clone()]), leaf("0"))
                    } else {
                        (node(":", vec![a.clone(), leaf("<="), node(":", vec![node(":", vec![node("cast", self.p.ty.run(et)?), leaf(max.clone())]), leaf("-"), b.clone()])]), node(":", vec![a.clone(), leaf("+"), b.clone()]), leaf(max))
                    };
                    let mut c1 = vec![node("cast", self.p.ty.run(et)?)];
                    c1.push(then);
                    let mut c2 = vec![node("cast", self.p.ty.run(et)?)];
                    c2.push(other);
                    vec![
                        node("if", vec![test.clone(), lane(&o, &f, &i), leaf("="), node(":", c1)]),
                        node("if", vec![node(":", vec![leaf("!"), test]), lane(&o, &f, &i), leaf("="), node(":", c2)]),
                    ]
                } else {
                    if bits >= 64 {
                        return Err(format!("not yet: {} of {}", name, show(et)));
                    }
                    let w = self.decl_temp(tcx.types.i64, None)?;
                    let min = -(1i64 << (bits - 1));
                    let max = (1i64 << (bits - 1)) - 1;
                    let wa = node(":", vec![node("cast", vec![leaf("i64")]), a]);
                    let wb = node(":", vec![node("cast", vec![leaf("i64")]), b]);
                    let mut c = vec![node("cast", self.p.ty.run(et)?)];
                    c.push(leaf(w.clone()));
                    vec![
                        leaf(w.clone()),
                        leaf("="),
                        node(":", vec![wa, leaf(if sub { "-" } else { "+" }), wb]),
                        node("if", vec![node(":", vec![leaf(w.clone()), leaf("<"), leaf(min.to_string())]), leaf(w.clone()), leaf("="), leaf(min.to_string())]),
                        node("if", vec![node(":", vec![leaf(w.clone()), leaf(">"), leaf(max.to_string())]), leaf(w.clone()), leaf("="), leaf(max.to_string())]),
                        lane(&o, &f, &i),
                        leaf("="),
                        node(":", c),
                    ]
                };
                lp(self, n, body);
                Ok(Some(vec![leaf(o)]))
            }
            "pshufb" => {
                // out byte i: 0 where idx's byte i has its top bit, else the
                // byte idx & 15 of a's 16 that i is in (256 bits: two lanes
                // of 16, each shuffled in itself)
                let (et, n, f) = self.simd_lanes(t)?;
                let (_, _, fa) = self.simd_lanes(vs[0].1)?;
                let (_, _, fb) = self.simd_lanes(vs[1].1)?;
                let o = self.decl_temp(t, None)?;
                let k = self.decl_temp(tcx.types.u64, Some(vec![leaf("0")]))?;
                let bi = lane(&vs[1].0, &fb, &i);
                let top = node(":", vec![node(":", vec![bi.clone(), leaf("&"), leaf("128")]), leaf("=="), leaf("0")]);
                let mut zero = vec![node("cast", self.p.ty.run(et)?)];
                zero.push(leaf("0"));
                let body = vec![
                    leaf(k.clone()),
                    leaf("="),
                    node(
                        ":",
                        vec![
                            node(":", vec![node("cast", vec![leaf("u64")]), node(":", vec![bi, leaf("&"), leaf("15")])]),
                            leaf("+"),
                            node(":", vec![leaf(i.clone()), leaf("-"), node(":", vec![leaf(i.clone()), leaf("%"), leaf("16")])]),
                        ],
                    ),
                    node("if", vec![top.clone(), lane(&o, &f, &i), leaf("="), lane(&vs[0].0, &fa, &k)]),
                    node("if", vec![node(":", vec![leaf("!"), top]), lane(&o, &f, &i), leaf("="), node(":", zero)]),
                ];
                lp(self, n, body);
                Ok(Some(vec![leaf(o)]))
            }
            "simd_extract" | "simd_extract_dyn" => {
                // lane idx of the vector (aarch64's vget_lane_*)
                let (_, _, f) = self.simd_lanes(vs[0].1)?;
                let r = self.decl_temp(t, Some(vec![lane(&vs[0].0, &f, &vs[1].0)]))?;
                Ok(Some(vec![leaf(r)]))
            }
            "simd_insert" | "simd_insert_dyn" => {
                // the vector with lane idx changed (vset_lane_*)
                let (_, _, f) = self.simd_lanes(t)?;
                let o = self.decl_temp(t, Some(vec![leaf(vs[0].0.clone())]))?;
                self.emit_all(vec![lane(&o, &f, &vs[1].0), leaf("="), leaf(vs[2].0.clone())]);
                Ok(Some(vec![leaf(o)]))
            }
            _ => Err(format!("not yet: the intrinsic {}", name)),
        }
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
        let tb = self.scoped(|s| {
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
        // a condition that is 0 as ffrx writes it (ub_checks and the like,
        // see intrinsic): no branch, only the else. Its code never runs, and
        // ttpc would still fold its constants: on arm an i128 one stops it
        if binds.is_none() && cv.len() == 1 && cv[0].kids.is_empty() && cv[0].content == b"0" {
            if let Some(e) = els {
                self.branch(e, dest.as_deref())?;
            }
            return Ok(dest.map(|d| vec![leaf(d)]));
        }
        let d2 = dest.clone();
        let tb = self.scoped(|s| {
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
            self.put_dest(d, v)?;
        }
        Ok(())
    }

    // a value into a branch's or a break's destination temp: an array's
    // by memcpy (a C array takes no =)
    fn put_dest(&mut self, d: &str, v: Vec<Node>) -> Res<()> {
        if let Some(t) = self.big_temps.get(d).copied() && let Some(src) = self.src_addr(&v) {
            let size = self.p.ty.size_align(t)?.0;
            self.emit(node("memcpy", vec![node(":", vec![leaf(d), leaf("& address")]), src, leaf(size.to_string())]));
            return Ok(());
        }
        let Some(t) = self.arr_temps.get(d).copied() else {
            self.emit_all(vec![leaf(d), leaf("=")]);
            self.emit_all(one(v));
            return Ok(());
        };
        let src = match v.as_slice() {
            [x] if self.is_path(x) => self.addr(Place::Path(x.content_str(), x.kids.clone())),
            [.., l] if l.is("* pointer") => v[..v.len() - 1].to_vec(),
            _ => {
                let n = self.decl_temp(t, Some(v))?;
                self.addr(Place::Path(n, vec![]))
            }
        };
        let size = self.p.ty.size_align(t)?.0;
        self.emit(node("memcpy", vec![node(":", vec![leaf(d), leaf("& address")]), wrap(src), leaf(size.to_string())]));
        Ok(())
    }

    fn mtch(&mut self, scrut: ExprId, arms: &[ArmId], t: Ty<'tcx>) -> Res<Option<Vec<Node>>> {
        let dest = if self.p.ty.is_zst(t) || t.is_never() { None } else { Some(self.decl_temp(t, None)?) };
        let mut pl = self.place(scrut)?;
        // (the if chain below tests the patterns as they are: on this place)
        let pl0 = pl.clone();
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
                let stm = self.scoped(|s| {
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
        let pl = pl0;
        for a in arms.iter() {
            let arm = &self.thir[*a];
            let (pat, guard, body) = (arm.pattern.clone(), arm.guard, arm.body);
            let c = self.test(&pat, pl.clone())?;
            let d = dest.clone();
            let pl2 = pl.clone();
            let f2 = flag.clone();
            let stm = self.scoped(|s| {
                s.bind(&pat, pl2)?;
                match guard {
                    // an if-let guard (None if let Some(v) = f(x) => ..): as a let
                    // chain's ifs, its bindings in the body
                    Some(g) if {
                        let mut cs = Vec::new();
                        s.chain_conds(g, &mut cs);
                        cs.iter().any(|c| matches!(s.thir[*c].kind, ExprKind::Let { .. }))
                    } => {
                        let mut cs = Vec::new();
                        s.chain_conds(g, &mut cs);
                        s.chain_if(&cs, body, d.as_deref(), f2.as_deref())
                    }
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
            .flat_map(|s| s.drops.iter().cloned())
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

// x86_64's asm functions that ffrx calls (those used, at the tree's top):
// cpuid and xgetbv, for std_detect's is_x86_feature_detected (memchr's and
// aho-corasick's choice of SSSE3 and AVX2 at run time)
fn x86_asm(name: &str) -> Res<&'static str> {
    Ok(match name {
        "__ffrx_cpuid" => "\
comment
  __ffrx_cpuid leaf sub_leaf result: cpuid, its four results into result, the address of 16 bytes
  (core_arch's CpuidResult: eax, ebx, ecx and edx, 4 bytes each). rdi is the leaf, rsi the sub-leaf,
  rdx the result's address. rbx is saved and restored (the C layer keeps it); the result's address
  goes into r8 first, since cpuid writes edx.
__ffrx_cpuid:
  asm
  pushq
    rbx
  movq
    rdx
    r8
  movl
    edi
    eax
  movl
    esi
    ecx
  cpuid
  movl.mr
    eax
    0
    r8
  movl.mr
    ebx
    4
    r8
  movl.mr
    ecx
    8
    r8
  movl.mr
    edx
    12
    r8
  popq
    rbx
  ret
",
        "__ffrx_xgetbv" => "\
comment
  __ffrx_xgetbv xcr: xgetbv, the extended control register xcr (rdi) as one 64-bit value in rax, its
  edx the high half and eax the low (writing eax clears rax's high half). xgetbv as its bytes
  0f 01 d0: x86_64's page has no xgetbv yet.
__ffrx_xgetbv:
  asm
  movl
    edi
    ecx
  byte
    0x0f
  byte
    0x01
  byte
    0xd0
  shlq.i
    32
    rdx
  orq
    rdx
    rax
  ret
",
        _ => return Err(format!("no asm function {}", name)),
    })
}

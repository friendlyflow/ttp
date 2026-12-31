// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// ffrx: Rust in ff (lane A-rust). A rustc driver of rustc 1.99.1 (the flake's
// nixpkgs-rust, RUST_FFRX), run as rustc is run on a crate. It keeps each
// body's THIR before MIR building takes it (the mir_built query), and after
// analysis translates the instances the program reaches into the ff C layer,
// in the forms the user chose (questions q0..q6 of 2026-12-22: the C layer
// with rustc's decisions written out; paths as names; one struct per variant
// in a union and a `... variant` function per enum; drops as calls with live
// flags; fat pointers as structs; closures as a capture struct and a body;
// checks as code with Location globals).
//
//   RUSTC_BOOTSTRAP=1 FFRX_OUT=prog.ff.txt FFRX_SHARED=shared.ff.txt \
//     ffrx --target riscv64gc-unknown-linux-gnu --crate-type bin prog.rs ...
//
// FFRX_OUT: the tree's text (gen/fftext.pl makes the .ff); FFRX_SHARED: the
// shared page's text, whose names (instructions, registers, words) a local
// or field must not take; FFRX_INCLUDE: the library the tree includes
// (glibc); FFRX_MONO=1 prints rustc's own instances beside ffrx's (the check).
// FFRX_STORE_DIR: for a library, where its THIR store goes; FFRX_STORES:
// the folders (':' between) where a program's session finds its crates'.
#![feature(rustc_private)]
#![allow(rustc::usage_of_ty_tykind)]

extern crate rustc_abi;
extern crate rustc_ast;
extern crate rustc_crate_store;
extern crate rustc_data_structures;
extern crate rustc_driver;
extern crate rustc_hir;
extern crate rustc_index;
extern crate rustc_interface;
extern crate rustc_middle;
extern crate rustc_serialize;
extern crate rustc_session;
extern crate rustc_span;
extern crate rustc_type_ir;

mod check;
mod lower;
mod pair;
mod store;
mod tree;
mod types;

use rustc_data_structures::steal::Steal;
use rustc_middle::mir::Body;
use rustc_middle::thir::{ExprId, Thir};
use rustc_middle::ty::TyCtxt;
use rustc_span::def_id::LocalDefId;
use std::cell::RefCell;
use std::collections::HashMap;
use std::sync::OnceLock;

type MirBuilt = for<'tcx> fn(TyCtxt<'tcx>, LocalDefId) -> &'tcx Steal<Body<'tcx>>;
static ORIG_MIR_BUILT: OnceLock<MirBuilt> = OnceLock::new();

thread_local! {
    // each local body's THIR, kept when MIR building would take it; 'static
    // stands for the session's 'tcx (the map is read only inside it)
    static THIRS: RefCell<HashMap<LocalDefId, (Thir<'static>, ExprId)>> = RefCell::new(HashMap::new());
}

fn mir_built<'tcx>(tcx: TyCtxt<'tcx>, def: LocalDefId) -> &'tcx Steal<Body<'tcx>> {
    if let Ok((thir, expr)) = tcx.thir_body(def) {
        let t: Thir<'tcx> = thir.borrow().clone();
        let t: Thir<'static> = unsafe { std::mem::transmute(t) };
        THIRS.with(|m| m.borrow_mut().insert(def, (t, expr)));
    }
    (ORIG_MIR_BUILT.get().unwrap())(tcx, def)
}

pub fn thir_of<'tcx>(tcx: TyCtxt<'tcx>, def: LocalDefId) -> Option<(Thir<'tcx>, ExprId)> {
    let have = THIRS.with(|m| m.borrow().contains_key(&def));
    if !have {
        // not built yet (nothing asked for its MIR): build it now
        let _ = tcx.mir_built(def);
    }
    THIRS.with(|m| {
        m.borrow().get(&def).map(|(t, e)| {
            let t: Thir<'tcx> = unsafe { std::mem::transmute(t.clone()) };
            (t, *e)
        })
    })
}

struct Cb;

impl rustc_driver::Callbacks for Cb {
    fn config(&mut self, config: &mut rustc_interface::interface::Config) {
        config.override_queries = Some(|_sess, providers| {
            ORIG_MIR_BUILT.set(providers.queries.mir_built).ok();
            providers.queries.mir_built = mir_built;
        });
    }

    fn after_analysis<'tcx>(
        &mut self,
        _c: &rustc_interface::interface::Compiler,
        tcx: TyCtxt<'tcx>,
    ) -> rustc_driver::Compilation {
        // a library: compiled as rustc compiles it, and its THIR stored
        // for the crates after it (store.rs)
        if !tcx.crate_types().contains(&rustc_session::config::CrateType::Executable) {
            let Ok(dir) = std::env::var("FFRX_STORE_DIR") else {
                eprintln!("ffrx: a library needs FFRX_STORE_DIR, the folder of its THIR store");
                std::process::exit(1);
            };
            match store::write_crate(tcx, std::path::Path::new(&dir)) {
                Ok(p) => eprintln!("ffrx: stored {}", p.display()),
                Err(msg) => {
                    eprintln!("ffrx: {}", msg);
                    std::process::exit(1);
                }
            }
            return rustc_driver::Compilation::Continue;
        }
        let out = std::env::var("FFRX_OUT").unwrap_or_else(|_| "out.ff.txt".into());
        let shared = std::env::var("FFRX_SHARED").ok();
        let include = std::env::var("FFRX_INCLUDE").ok();
        match lower::program(tcx, shared.as_deref(), include.as_deref()) {
            Ok(text) => {
                std::fs::write(&out, text).unwrap_or_else(|e| {
                    eprintln!("ffrx: cannot write {}: {}", out, e);
                    std::process::exit(1)
                });
            }
            Err(msg) => {
                eprintln!("ffrx: {}", msg);
                std::process::exit(1);
            }
        }
        rustc_driver::Compilation::Stop
    }
}

fn main() {
    let mut args: Vec<String> = std::env::args().collect();
    // closures by their paths (main::{closure#0}), not their spans
    args.push("-Zspan-free-formats".into());
    rustc_driver::run_compiler(&args, &mut Cb);
}

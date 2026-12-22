// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M0: enums in a niche: one whose tag lives in a bool's spare values, and
// Option of an address, null for None.
#![feature(no_core, lang_items, rustc_attrs, intrinsics, unboxed_closures, decl_macro, auto_traits)]
#![allow(internal_features, unused_features, dead_code)]
#![no_core]
#![no_main]
#[path = "../mini/core.rs"] mod mini;
use mini::*;

enum E { A, B(bool, u32), C }
enum Opt<T> { None, Some(T) }

fn code(e: &E) -> u32 {
    match e {
        E::A => 1,
        E::B(f, n) => if *f { *n } else { 100 + *n },
        E::C => 3,
    }
}

fn get(o: Opt<&u32>) -> u32 {
    match o { Opt::Some(r) => *r, Opt::None => 7 }
}

#[unsafe(no_mangle)]
pub extern "C" fn main(_argc: i32, _argv: *const *const u8) -> i32 {
    let es = [E::A, E::B(true, 40), E::B(false, 5), E::C];
    let mut i = 0;
    let mut t = 0;
    while i < 4 { let c = code(&es[i]); print_u64(c as u64); print("\n"); t += c; i += 1; }
    let x = 30;
    t += get(Opt::Some(&x)) + get(Opt::None);
    (t - 100) as i32
}

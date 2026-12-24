// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M0: closures: one that borrows, one that takes a copy, called through
// a generic Fn bound.
#![feature(no_core, lang_items, rustc_attrs, intrinsics, unboxed_closures, decl_macro, auto_traits)]
#![allow(internal_features, unused_features, dead_code)]
#![no_core]
#![no_main]
#[path = "../mini/core.rs"] mod mini;
use mini::*;

fn apply<F: Fn(u32) -> u32>(f: F, x: u32) -> u32 { f(x) }
fn twice<F: Fn(u32) -> u32>(f: &F, x: u32) -> u32 { f(f(x)) }

#[unsafe(no_mangle)]
pub extern "C" fn main(_argc: i32, _argv: *const *const u8) -> i32 {
    let base = 10;
    let add = |n: u32| n + base;
    let k = 3;
    let mul = move |n: u32| n * k;
    let a = apply(add, 1);
    let b = twice(&mul, 2);
    print_u64(a as u64); print(" "); print_u64(b as u64); print("\n");
    (a + b) as i32
}

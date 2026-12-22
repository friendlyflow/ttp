// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M0: a bounds check that fails: the panic names the caller's place
// (a Location, #[track_caller]).
#![feature(no_core, lang_items, rustc_attrs, intrinsics, unboxed_closures, decl_macro, auto_traits)]
#![allow(internal_features, unused_features, dead_code)]
#![no_core]
#![no_main]
#[path = "../mini/core.rs"] mod mini;
use mini::*;

fn at(xs: &[u32; 4], i: usize) -> u32 { xs[i] }

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let xs = [5, 6, 7, 8];
    print_u64(at(&xs, 2) as u64); print("\n");
    let d = 3 + argc as u32;
    print_u64((100 / d) as u64); print("\n");
    at(&xs, argc as usize + 3) as i32
}

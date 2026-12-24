// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M1: items with the same printed path (q9): a macro's local fn in each
// of a function's blocks, as core's const_panic! makes them; ffrx names the
// second and later one name#N (rustc's disambiguator N).
#![feature(no_core, lang_items, rustc_attrs, intrinsics, unboxed_closures, decl_macro, auto_traits)]
#![allow(internal_features, unused_features, dead_code)]
#![no_core]
#![no_main]
#[path = "../mini/core.rs"] mod mini;
use mini::*;

macro_rules! said {
    ($msg:literal, $v:expr) => {{
        fn say(v: u32) -> u32 {
            fn inner(v: u32) -> u32 { print($msg); print_u64(v as u64); print("\n"); v }
            inner(v)
        }
        say($v)
    }};
}

fn pick(a: u32, b: u32) -> u32 {
    let mut t = 0;
    if a > b { t += said!("first ", a); }
    if b > 3 { t += said!("second ", b); }
    { t += said!("third ", a + b); }
    t
}

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    (pick(argc as u32 + 6, 4) + pick(2, 5)) as i32
}

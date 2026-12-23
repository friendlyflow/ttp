// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M1: let else, on an enum of our own and on a tuple of them.
#![feature(no_core, lang_items, rustc_attrs, intrinsics, unboxed_closures, decl_macro, auto_traits)]
#![allow(internal_features, unused_features, dead_code)]
#![no_core]
#![no_main]
#[path = "../mini/core.rs"] mod mini;
use mini::*;

enum Opt { No, Yes(u32) }

fn half(n: u32) -> Opt {
    if n % 2 == 0 { Opt::Yes(n / 2) } else { Opt::No }
}

fn quarter(n: u32) -> u32 {
    let Opt::Yes(h) = half(n) else { return 1000 };
    let Opt::Yes(q) = half(h) else {
        print("odd half\n");
        return 2000;
    };
    q
}

fn both(a: u32, b: u32) -> u32 {
    let (Opt::Yes(x), Opt::Yes(y)) = (half(a), half(b)) else { return 0 };
    x + y
}

#[unsafe(no_mangle)]
pub extern "C" fn main(_argc: i32, _argv: *const *const u8) -> i32 {
    let a = quarter(12);
    let b = quarter(6);
    let c = quarter(7);
    let d = both(4, 8) + both(4, 5);
    print_u64(a as u64); print(" "); print_u64(b as u64); print(" "); print_u64(c as u64); print(" "); print_u64(d as u64); print("\n");
    ((a + d) + (b + c) % 7) as i32
}

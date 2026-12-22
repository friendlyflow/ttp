// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M0: drops: at the end of a scope, in reverse order, a moved value only
// where it went (a live flag), a struct's fields after its own drop.
#![feature(no_core, lang_items, rustc_attrs, intrinsics, unboxed_closures, decl_macro, auto_traits)]
#![allow(internal_features, unused_features, dead_code)]
#![no_core]
#![no_main]
#[path = "../mini/core.rs"] mod mini;
use mini::*;

struct Noisy(u32);
impl Drop for Noisy { fn drop(&mut self) { print("drop "); print_u64(self.0 as u64); print("\n"); } }
struct Two { a: Noisy, b: Noisy }
impl Drop for Two { fn drop(&mut self) { print("drop two\n"); } }

fn take(n: Noisy) -> u32 { print("take\n"); n.0 }

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let a = Noisy(1);
    let b = Noisy(2);
    let mut r = 0;
    {
        let _c = Noisy(3);
        print("inner\n");
    }
    if argc > 5 { r = take(a); }
    let _t = Two { a: Noisy(4), b: Noisy(5) };
    r += take(b);
    print("end\n");
    r as i32
}

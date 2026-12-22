// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M0: &dyn Trait calls through a vtable, a slice and its bounds, arrays copied.
#![feature(no_core, lang_items, rustc_attrs, intrinsics, unboxed_closures, decl_macro, auto_traits)]
#![allow(internal_features, unused_features, dead_code)]
#![no_core]
#![no_main]
#[path = "../mini/core.rs"] mod mini;
use mini::*;

trait Shape { fn area(&self) -> u32; fn name(&self) -> &str; }
struct Sq(u32);
struct Tri { b: u32, h: u32 }
impl Shape for Sq { fn area(&self) -> u32 { self.0 * self.0 } fn name(&self) -> &str { "square" } }
impl Shape for Tri { fn area(&self) -> u32 { self.b * self.h / 2 } fn name(&self) -> &str { "triangle" } }

fn show(s: &dyn Shape) -> u32 {
    print(s.name()); print(" "); let a = s.area(); print_u64(a as u64); print("\n");
    a
}

fn total(xs: &[u32]) -> u32 {
    let mut t = 0;
    let mut i = 0;
    while i < slice_len(xs) { t += xs[i]; i += 1; }
    t
}

fn slice_len(xs: &[u32]) -> usize {
    #[repr(C)] struct Raw { p: *const u32, n: usize }
    unsafe { (*(&xs as *const &[u32] as *const Raw)).n }
}

#[unsafe(no_mangle)]
pub extern "C" fn main(_argc: i32, _argv: *const *const u8) -> i32 {
    let a = Sq(5);
    let b = Tri { b: 4, h: 6 };
    let x = show(&a) + show(&b);
    let arr = [1, 2, 3, 4];
    let mut copy = [0, 0, 0, 0];
    copy = arr;
    let again = copy;
    let y = total(&again);
    print("total "); print_u64(y as u64); print("\n");
    (x + y) as i32
}

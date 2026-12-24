// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M1: arrays passed and returned by value (q8 a): a `[T; N]` struct with
// the array its `_0`, at calls, through a function pointer and a closure.
#![feature(no_core, lang_items, rustc_attrs, intrinsics, unboxed_closures, decl_macro, auto_traits)]
#![allow(internal_features, unused_features, dead_code)]
#![no_core]
#![no_main]
#[path = "../mini/core.rs"] mod mini;
use mini::*;

// arrays are Copy: their impl, here (mini has none)
impl<T: Copy, const N: usize> Copy for [T; N] {}

fn bump(mut xs: [u32; 4]) -> [u32; 4] {
    xs[0] = 100;
    xs
}

fn sum(xs: [u32; 4]) -> u32 {
    let mut s = 0;
    let mut i = 0;
    while i < 4 {
        s += xs[i];
        i += 1;
    }
    s
}

fn pair([a, b]: [u8; 2]) -> u32 { a as u32 * 10 + b as u32 }

fn make(k: u32) -> [u32; 4] { [k, k + 1, k + 2, k + 3] }

fn via_ref(p: &[u32; 4]) -> u32 { sum(*p) }

fn pass_on(xs: [u32; 4]) -> [u32; 4] { bump(xs) }

fn line(s: &str, n: u32) { print(s); print(" "); print_u64(n as u64); print("\n"); }

#[unsafe(no_mangle)]
pub extern "C" fn main(_argc: i32, _argv: *const *const u8) -> i32 {
    let a = [1, 2, 3, 4];
    let b = bump(a);
    line("a0", a[0]);
    line("b0", b[0]);
    line("sum", sum(make(5)));
    line("pair", pair([3, 4]));
    line("ref", via_ref(&b));
    let c = pass_on(make(1));
    line("c", c[0] + c[1]);
    let f: fn([u32; 4]) -> u32 = sum;
    line("fn", f(a));
    let last = |x: [u32; 4]| x[3];
    line("closure", last(b));
    let mut d = [0u32; 4];
    d = make(7);
    line("d", d[3]);
    (a[0] + b[0]) as i32
}

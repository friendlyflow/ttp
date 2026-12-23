// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// minicore: M0's language items (tests/mini/core.rs) as a library of their
// own, with a few functions, generic and not, for the tests after it: the
// THIR store's first crate (a test takes it as `extern crate minicore;`).
#![feature(no_core, lang_items, rustc_attrs, intrinsics, unboxed_closures, decl_macro, auto_traits)]
#![allow(internal_features, unused_features, dead_code)]
#![no_core]
#[path = "../mini/core.rs"] mod mini;
pub use mini::*;

// generic: instantiated in the program's crate
pub fn apply<F: Fn(u32) -> u32>(f: F, x: u32) -> u32 { f(x) }
pub fn largest<T: PartialOrd + Copy>(xs: &[T], n: usize) -> T {
    let mut m = xs[0];
    let mut i = 1;
    while i < n { if xs[i] > m { m = xs[i]; } i += 1; }
    m
}

// a closure of this crate, called in another
pub fn adder(k: u32) -> impl Fn(u32) -> u32 { move |n| n + k }
pub fn counter<'a>(c: &'a mut u32) -> impl FnMut() -> u32 + 'a { move || { *c += 1; *c } }

// not generic: a struct, its methods, a drop
pub struct Tally { pub name: &'static str, pub n: u32 }
impl Tally {
    pub fn new(name: &'static str) -> Tally { Tally { name, n: 0 } }
    pub fn add(&mut self, k: u32) -> &mut Tally { self.n += k; self }
}
impl Drop for Tally {
    fn drop(&mut self) { print("drop "); print(self.name); print(" "); print_u64(self.n as u64); print("\n"); }
}

// a trait the program implements, called through dyn here
pub trait Shape { fn area(&self) -> u32; fn name(&self) -> &'static str; }
pub fn report(s: &dyn Shape) -> u32 {
    print(s.name()); print(" "); print_u64(s.area() as u64); print("\n");
    s.area()
}

pub enum Op { Add(u32), Mul(u32), Neg }
pub fn run(ops: &[Op], n: usize, mut x: i64) -> i64 {
    let mut i = 0;
    while i < n {
        x = match ops[i] { Op::Add(k) => x + k as i64, Op::Mul(k) => x * k as i64, Op::Neg => 0 - x };
        i += 1;
    }
    x
}

pub const GREETING: &str = "hello from minicore";

// a bounds check in this crate: its Location is this file's
pub fn pick(xs: &[u32], i: usize) -> u32 { xs[i] }

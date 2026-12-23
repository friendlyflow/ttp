// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M1: bodies from another crate (minicore's THIR store): generic functions
// instantiated here, a closure of minicore called here, methods, a drop, a
// trait object of a type here called there, a match there, a const of
// minicore.
#![feature(no_core)]
#![allow(internal_features, unused_features, dead_code)]
#![no_core]
#![no_main]
extern crate minicore;
use minicore::*;

struct Sq(u32);
impl Shape for Sq { fn area(&self) -> u32 { self.0 * self.0 } fn name(&self) -> &'static str { "square" } }

#[unsafe(no_mangle)]
pub extern "C" fn main(_argc: i32, _argv: *const *const u8) -> i32 {
    print(GREETING); print("\n");
    let base = 5;
    let a = apply(|n| n * base, 4);
    let add3 = adder(3);
    let b = apply(add3, 10);
    let mut c0 = 0;
    let mut next = counter(&mut c0);
    next(); next();
    let c = next();
    print_u64(a as u64); print(" "); print_u64(b as u64); print(" "); print_u64(c as u64); print("\n");
    let xs = [3u32, 9, 4, 7];
    let m = largest(&xs, 4);
    let ys = [0 - 2i64, 0 - 7, 0 - 1];
    let my = largest(&ys, 3);
    print_u64(m as u64); print(" "); print_i64(my); print("\n");
    let s = Sq(6);
    let r = report(&s);
    let ops = [Op::Add(4), Op::Mul(3), Op::Neg];
    let x = run(&ops, 3, 1);
    print_i64(x); print("\n");
    let mut t = Tally::new("t");
    t.add(2).add(5);
    let p = pick(&xs, 2);
    (a + b + c + m + r + p + t.n) as i32
}

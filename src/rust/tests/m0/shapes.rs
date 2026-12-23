// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M0: a struct, an enum with a tag and a match on it, methods, a loop.
#![feature(no_core, lang_items, rustc_attrs, intrinsics, unboxed_closures, decl_macro, auto_traits)]
#![allow(internal_features, unused_features, dead_code)]
#![no_core]
#![no_main]
#[path = "../mini/core.rs"] mod mini;
use mini::*;

struct Pair { a: u8, b: u32, c: u16 }

enum Shape { Circle(u32), Rect { w: u32, h: u32 }, Empty }

impl Shape {
    fn area(&self) -> u32 {
        match self {
            Shape::Circle(r) => 3 * *r * *r,
            Shape::Rect { w, h } => *w * *h,
            Shape::Empty => 0,
        }
    }
}

fn sum(p: &Pair) -> u32 { p.a as u32 + p.b + p.c as u32 }

#[unsafe(no_mangle)]
pub extern "C" fn main(_argc: i32, _argv: *const *const u8) -> i32 {
    let p = Pair { a: 1, b: 20, c: 300 };
    print("sum "); print_u64(sum(&p) as u64); print("\n");
    let shapes = [Shape::Circle(2), Shape::Rect { w: 3, h: 4 }, Shape::Empty];
    let mut total = 0;
    let mut i = 0;
    while i < 3 {
        let a = shapes[i].area();
        print("area "); print_u64(a as u64); print("\n");
        total += a;
        i += 1;
    }
    let small: u8 = 250;
    let wrapped = small.wrapping_add_m0(10);
    print("wrapped "); print_u64(wrapped as u64); print("\n");
    total as i32
}

trait WrapAdd { fn wrapping_add_m0(self, o: u8) -> u8; }
impl WrapAdd for u8 { fn wrapping_add_m0(self, o: u8) -> u8 { self + o } }

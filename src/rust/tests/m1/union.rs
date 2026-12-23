// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M1: unions: one field written, another read; a union in a struct.
#![feature(no_core, lang_items, rustc_attrs, intrinsics, unboxed_closures, decl_macro, auto_traits)]
#![allow(internal_features, unused_features, dead_code)]
#![no_core]
#![no_main]
#[path = "../mini/core.rs"] mod mini;
use mini::*;

struct Pair { lo: u16, hi: u16 }
impl Copy for Pair {}
impl Clone for Pair { fn clone(&self) -> Pair { *self } }

union Word { w: u32, p: Pair, b: [u8; 4] }

struct Tagged { kind: u8, v: Word }

fn sum(t: &Tagged) -> u32 {
    unsafe {
        match t.kind {
            0 => t.v.w,
            1 => (t.v.p.lo + t.v.p.hi) as u32,
            _ => t.v.b[0] as u32 + t.v.b[3] as u32,
        }
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn main(_argc: i32, _argv: *const *const u8) -> i32 {
    let mut x = Word { w: 0x0102_0304 };
    let lo = unsafe { x.p.lo };
    unsafe { x.p.hi = 7; }
    let w = unsafe { x.w };
    let a = Tagged { kind: 0, v: Word { w: 5 } };
    let b = Tagged { kind: 1, v: Word { p: Pair { lo: 3, hi: 4 } } };
    let c = Tagged { kind: 2, v: Word { w: 0x0a00_0009 } };
    let s = sum(&a) + sum(&b) + sum(&c);
    print_u64(lo as u64); print(" "); print_u64(w as u64); print(" "); print_u64(s as u64); print("\n");
    (s + (w >> 16)) as i32
}

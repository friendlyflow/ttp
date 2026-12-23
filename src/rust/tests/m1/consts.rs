// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M1: consts that rustc works out: numbers, an associated const of a
// generic, a const fn, a const text.
#![feature(no_core, lang_items, rustc_attrs, intrinsics, unboxed_closures, decl_macro, auto_traits)]
#![allow(internal_features, unused_features, dead_code)]
#![no_core]
#![no_main]
#[path = "../mini/core.rs"] mod mini;
use mini::*;

const BASE: u32 = 6 * 7;
const NEG: i64 = 0 - 5 - BASE as i64;
const NAME: &str = "consts";
const fn twice(n: u32) -> u32 { n * 2 }
const BIG: u32 = twice(BASE) + 1;

trait Sized2 { const BYTES: u32; }
struct A;
struct B;
impl Sized2 for A { const BYTES: u32 = 3; }
impl Sized2 for B { const BYTES: u32 = 11; }
fn bytes<T: Sized2>() -> u32 { T::BYTES * 2 }

#[unsafe(no_mangle)]
pub extern "C" fn main(_argc: i32, _argv: *const *const u8) -> i32 {
    print(NAME); print(" "); print_u64(BIG as u64); print(" "); print_i64(NEG); print("\n");
    (bytes::<A>() + bytes::<B>() + BASE) as i32
}

// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M0: a generic function, a trait's method, glibc's write; main's result
// is the exit status.
#![feature(no_core, lang_items, rustc_attrs, intrinsics, unboxed_closures, decl_macro, auto_traits)]
#![allow(internal_features, unused_features, dead_code)]
#![no_core]
#![no_main]
#[path = "../mini/core.rs"] mod mini;
use mini::*;

fn twice<T: Add<Output = T> + Copy>(x: T) -> T { x + x }

#[unsafe(no_mangle)]
pub extern "C" fn main(_argc: i32, _argv: *const *const u8) -> i32 {
    unsafe { write(1, "hello from rust\n" as *const str as *const u8, 16); }
    twice(21)
}

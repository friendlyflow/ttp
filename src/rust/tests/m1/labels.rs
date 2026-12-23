// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M1: a break out of an outer loop, a labeled block with a value, a drop
// on the way out of both.
#![feature(no_core, lang_items, rustc_attrs, intrinsics, unboxed_closures, decl_macro, auto_traits)]
#![allow(internal_features, unused_features, dead_code)]
#![no_core]
#![no_main]
#[path = "../mini/core.rs"] mod mini;
use mini::*;

struct Noisy(u32);
impl Drop for Noisy {
    fn drop(&mut self) { print("drop "); print_u64(self.0 as u64); print("\n"); }
}

fn find(xs: &[u32], want: u32) -> u32 {
    let mut at = 0;
    'outer: loop {
        let mut i = 0;
        loop {
            let _n = Noisy(i);
            if i == 3 { break 'outer; }
            if xs[i as usize] == want { at = i; break 'outer; }
            i += 1;
        }
    }
    at
}

fn pick(c: u32) -> u32 {
    let v = 'b: {
        let _n = Noisy(100 + c);
        if c == 0 { break 'b 7; }
        if c == 1 { break 'b 8; }
        9
    };
    v
}

#[unsafe(no_mangle)]
pub extern "C" fn main(_argc: i32, _argv: *const *const u8) -> i32 {
    let xs = [5, 6, 7, 8];
    let a = find(&xs, 7);
    let b = find(&xs, 1);
    let c = pick(0) + pick(1) + pick(2);
    print("at "); print_u64(a as u64); print(" "); print_u64(b as u64); print(" sum "); print_u64(c as u64); print("\n");
    (a * 10 + c) as i32
}

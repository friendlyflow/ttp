// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M1: continue of an outer loop (a goto to the end of its body), with a
// drop on the way, beside continue and break of the inner one.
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

// the rows of a grid with no zero before the first 9
fn rows(g: &[u32], w: u32, h: u32) -> u32 {
    let mut good = 0;
    let mut r = 0;
    'row: while r < h {
        let _n = Noisy(r);
        r += 1;
        let mut c = 0;
        while c < w {
            let v = g[((r - 1) * w + c) as usize];
            c += 1;
            if v == 5 { continue; }
            if v == 0 { continue 'row; }
            if v == 9 { break; }
        }
        good += 1;
    }
    good
}

#[unsafe(no_mangle)]
pub extern "C" fn main(_argc: i32, _argv: *const *const u8) -> i32 {
    let g = [1, 5, 2, 3,
             4, 0, 9, 1,
             9, 0, 0, 0,
             5, 5, 5, 0];
    let n = rows(&g, 4, 4);
    print("good "); print_u64(n as u64); print("\n");
    n as i32
}

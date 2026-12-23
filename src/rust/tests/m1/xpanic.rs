// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M1: a bounds check in another crate's body panics with its Location
// (minicore's file and line, from the THIR store's table).
#![feature(no_core)]
#![allow(internal_features, unused_features, dead_code)]
#![no_core]
#![no_main]
extern crate minicore;
use minicore::*;

#[unsafe(no_mangle)]
pub extern "C" fn main(_argc: i32, _argv: *const *const u8) -> i32 {
    let xs = [1u32, 2, 3];
    print("before\n");
    let v = pick(&xs, 5);
    print_u64(v as u64);
    0
}

// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: a promoted borrow of an associated const in another crate's generic
// function (tests/lib3/promolib.rs), for two types: the reference returned
// and read after other calls have written over the stack, the const's
// fields (RangeInclusive's bool and padding too) through it, and the
// const's method through its borrow.
extern crate promolib;
use promolib::{span, within, Big, Small};

#[inline(never)]
fn scribble(n: u64) -> u64 {
    let a: [u64; 64] = std::array::from_fn(|i| n.wrapping_mul(i as u64 + 1));
    a.iter().fold(0, |s, x| s ^ x)
}

fn main() {
    let s = span::<Small>();
    let b = span::<Big>();
    println!("scribble {}", scribble(0x5555_5555_5555_5555) ^ scribble(7));
    println!("small {:?} start {} end {} empty {} count {}", s, s.start(), s.end(), s.is_empty(), s.clone().count());
    println!("big {:?} start {} end {} empty {} count {}", b, b.start(), b.end(), b.is_empty(), b.clone().count());
    let mut it = s.clone();
    while it.next().is_some() {}
    println!("exhausted {:?} {}", it, it.is_empty());
    for x in [-7, -6, -5, 12, 13, 15, 16] {
        println!("{}: small {} big {}", x, within::<Small>(x), within::<Big>(x));
    }
    println!("again {:?} {:?}", span::<Small>(), span::<Big>());
}

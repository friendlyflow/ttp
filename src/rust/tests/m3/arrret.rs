// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: small arrays of aggregates made by array::map and returned (an sret
// result taken from the map's array, as aho-corasick's teddy builds its
// [Mask; 1] on x86_64): declared from a place, copied whole. (Builder
// needs no drop: an array that needs one passed by value is not yet.)
#[derive(Debug, Clone, Copy)]
struct Mask {
    lo: [u8; 16],
    hi: [u8; 16],
}

#[derive(Debug, Default)]
struct Builder {
    lo: [u8; 16],
    hi: [u8; 16],
    n: u8,
}

fn masks<const N: usize>(seed: u8) -> [Mask; N] {
    let mut bs: Vec<Builder> = (0..N).map(|_| Builder::default()).collect();
    for (i, b) in bs.iter_mut().enumerate() {
        for k in 0..16 {
            b.lo[k] = seed.wrapping_add(i as u8 * 16 + k as u8);
            b.hi[k] = seed.wrapping_mul(k as u8 + 1);
        }
        b.n = i as u8;
    }
    let arr: [Builder; N] = bs.try_into().unwrap();
    arr.map(|b| Mask { lo: b.lo, hi: b.hi })
}

fn pair(a: [u64; 2]) -> [[u64; 2]; 1] {
    let x = [a];
    let y = x;
    y
}

fn main() {
    let one: [Mask; 1] = masks(3);
    println!("one {:?} {:?}", &one[0].lo[..4], &one[0].hi[12..]);
    let two: [Mask; 2] = masks(200);
    println!("two {:?} {:?}", &two[0].lo[..3], &two[1].lo[13..]);
    let p = pair([7, 9]);
    println!("pair {:?}", p);
}

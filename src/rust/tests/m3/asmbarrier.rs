// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: asm! whose template is only a comment, a compiler barrier as zmij's
// (asm!("/*{0}*/", inout(reg) p)): no instruction, the operands keep their
// values; an input only, an inout of a pointer and of a u32, a split inout.
use std::arch::asm;

static DATA: [u64; 4] = [10, 20, 30, 40];

fn barrier_ptr(i: usize) -> u64 {
    let mut p = DATA.as_ptr();
    unsafe {
        asm!("/*{0}*/", inout(reg) p);
        *p.add(i)
    }
}

fn barrier_u32(x: u32) -> u32 {
    let mut v = x.wrapping_mul(3);
    unsafe {
        asm!("/* keep {0} */", inout(reg) v, options(nostack, preserves_flags));
    }
    v + 1
}

fn split(x: usize) -> usize {
    let y: usize;
    unsafe {
        asm!("/*{0}*/ /* and {1} */", inout(reg) x => y, in(reg) x + 1);
    }
    y * 2
}

fn main() {
    let s: u64 = (0..4).map(barrier_ptr).sum();
    println!("sum {}", s);
    println!("u32 {} {}", barrier_u32(7), barrier_u32(u32::MAX));
    println!("split {}", split(21));
}

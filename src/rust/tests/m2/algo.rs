// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: alloc's algorithms: sort_by_key, sort_unstable_by, binary_search,
// dedup, retain, Vec<Vec<T>>, BTreeMap's range and entry, BTreeSet,
// VecDeque's rotate, floats in format! ({:.3} {:e} {:+} widths), chars rev.
#![no_std]
#![no_main]

extern crate alloc;
use alloc::format;
use alloc::collections::{BTreeMap, BTreeSet, VecDeque};
use alloc::string::{String, ToString};
use alloc::vec::Vec;
use core::alloc::{GlobalAlloc, Layout};

unsafe extern "C" {
    fn write(fd: i32, buf: *const u8, n: usize) -> isize;
    fn exit(status: i32) -> !;
    fn malloc(n: usize) -> *mut u8;
    fn free(p: *mut u8);
}

struct Malloc;

unsafe impl GlobalAlloc for Malloc {
    unsafe fn alloc(&self, l: Layout) -> *mut u8 { unsafe { malloc(l.size()) } }
    unsafe fn dealloc(&self, p: *mut u8, _: Layout) { unsafe { free(p) } }
}

#[global_allocator]
static A: Malloc = Malloc;

fn put(s: &str) { unsafe { write(1, s.as_ptr(), s.len()); } }

#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    unsafe { exit(101) }
}

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let n = argc as i64;
    let mut v: Vec<i64> = (0..20).map(|i| (i * 7 + n * 3) % 11).collect();
    v.sort_by_key(|x| core::cmp::Reverse(*x));
    let mut u = v.clone();
    u.sort_unstable_by(|a, b| a.cmp(b));
    u.dedup();
    let found = u.binary_search(&4).unwrap_or(99);
    let miss = u.binary_search(&100).unwrap_err();
    v.retain(|x| x % 2 == 0);
    put(&format!("{:?}\n{:?} {} {}\n", v, u, found, miss));
    let grid: Vec<Vec<i64>> = (0..4).map(|r| (0..r + 2).map(|c| r * 10 + c + n).collect()).collect();
    let diag: i64 = grid.iter().enumerate().map(|(i, row)| row[i]).sum();
    put(&format!("{:?} {}\n", grid[3], diag));
    let mut m = BTreeMap::new();
    for w in "the cat and the dog and the bird".split(' ') {
        *m.entry(w).or_insert(0) += 1;
    }
    let r: Vec<String> = m.range("b".."e").map(|(k, c)| format!("{}={}", k, c)).collect();
    put(&format!("{} {:?}\n", r.join(","), m.get("the")));
    let s: BTreeSet<i64> = v.iter().map(|x| x * n).collect();
    put(&format!("{:?} {:?}\n", s, s.iter().next_back()));
    let mut d: VecDeque<i64> = (1..=6).collect();
    d.rotate_left(2);
    d.push_front(0);
    put(&format!("{:?}\n", d));
    let f = 2.0f64 / 3.0 * n as f64;
    put(&format!("{:.3} {:e} {:+} [{:>8.2}] [{:<7.1}] {}\n", f, 1234.5f64, 7, -f, f, 0.1f32 + 0.2));
    let rev: String = "stressed".chars().rev().collect();
    put(&rev);
    put("\n");
    (v.len() + u.len()) as i32
}

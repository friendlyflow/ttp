// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: iterators and closures further: iter::from_fn, successors, repeat,
// once, cycle, scan, inspect, partition, unzip, any/all, find_map, nth,
// last, min_by/max_by with partial_cmp, rev of chars, Option and Result
// collected (sum of Options, collect into Result<Vec, _>), a
// DoubleEndedIterator of our own, closures by ref, by mut ref and by
// move, impl Fn returned, compose, fn pointer tables, methods as fns.
#![no_std]
#![no_main]

extern crate alloc;
use alloc::format;
use alloc::boxed::Box;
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

use core::iter;
use core::cell::Cell;

struct Span { lo: i32, hi: i32 }
impl Iterator for Span {
    type Item = i32;
    fn next(&mut self) -> Option<i32> { if self.lo < self.hi { self.lo += 1; Some(self.lo - 1) } else { None } }
    fn size_hint(&self) -> (usize, Option<usize>) { let n = (self.hi - self.lo).max(0) as usize; (n, Some(n)) }
}
impl DoubleEndedIterator for Span {
    fn next_back(&mut self) -> Option<i32> { if self.lo < self.hi { self.hi -= 1; Some(self.hi) } else { None } }
}
impl ExactSizeIterator for Span {}

fn compose<A, B, C>(f: impl Fn(A) -> B, g: impl Fn(B) -> C) -> impl Fn(A) -> C { move |x| g(f(x)) }
fn counter() -> impl FnMut() -> u32 { let mut n = 0; move || { n += 1; n } }
fn twice(f: fn(i64) -> i64, x: i64) -> i64 { f(f(x)) }
fn dbl(x: i64) -> i64 { x * 2 }
fn neg(x: i64) -> i64 { -x }

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let mut st = 1u64;
    let fib: Vec<u64> = iter::from_fn(|| { let r = st; st = st * 3 % 101; Some(r) }).take(8).collect();
    let pw: Vec<u32> = iter::successors(Some(1u32), |&x| x.checked_mul(10)).collect();
    let rp: String = iter::repeat("ab").take(3).chain(iter::once("!")).collect();
    let cy: Vec<i32> = [1, 2, 3].iter().cycle().skip(2).take(7).copied().collect();
    put(&format!("{:?} {} {} {:?}\n", fib, pw.len(), rp, cy));
    let seen = Cell::new(0);
    let sc: Vec<i32> = (1..=6).scan(0, |acc, x| { *acc += x; if *acc > 12 { None } else { Some(*acc) } })
        .inspect(|_| seen.set(seen.get() + 1)).collect();
    let (ev, od): (Vec<i32>, Vec<i32>) = (1..10).partition(|x| x % 2 == 0);
    let (ks, vs): (Vec<char>, Vec<u32>) = "abc".chars().map(|c| (c, c as u32)).unzip();
    put(&format!("{:?} {} {:?} {:?} {:?} {:?}\n", sc, seen.get(), ev, od, ks, vs));
    let ws = ["x1", "yy", "z42", "7"];
    let fm = ws.iter().find_map(|w| w[1..].parse::<i32>().ok());
    put(&format!("{} {} {:?} {:?} {:?} {}\n", ws.iter().any(|w| w.len() == 3), ws.iter().all(|w| !w.is_empty()), fm,
        ws.iter().nth(2), ws.iter().last(), ws.iter().filter(|w| w.contains('y')).count()));
    let fl = [2.5f64, -1.0, 7.25, 0.0];
    let mn = fl.iter().copied().min_by(|a, b| a.partial_cmp(b).unwrap());
    let mx = fl.iter().copied().max_by(|a, b| a.total_cmp(b));
    let rv: String = "héllo wörld".chars().rev().collect();
    put(&format!("{:?} {:?} {} {}\n", mn, mx, rv, fl.iter().sum::<f64>()));
    let so: Option<i32> = [Some(1), Some(argc), Some(3)].into_iter().sum();
    let sn: Option<i32> = [Some(1), None].into_iter().sum();
    let rs: Result<Vec<i32>, String> = ["4", "5", "6"].iter().map(|s| s.parse::<i32>().map_err(|e| format!("{:?}", e))).collect();
    let re: Result<Vec<i32>, String> = ["4", "q"].iter().map(|s| s.parse::<i32>().map_err(|_| format!("bad {}", s))).collect();
    put(&format!("{:?} {:?} {:?} {:?}\n", so, sn, rs, re));
    let sp = Span { lo: 3, hi: 9 };
    let l = sp.len();
    let bk: Vec<i32> = Span { lo: 3, hi: 9 }.rev().step_by(2).collect();
    let mut sp2 = Span { lo: 0, hi: 5 };
    let ends = (sp2.next(), sp2.next_back(), sp2.next_back());
    let mid: Vec<i32> = sp2.collect();
    put(&format!("{} {:?} {:?} {:?}\n", l, bk, ends, mid));
    let k = argc * 3;
    let add_k = |x: i32| x + k;
    let mut log: Vec<String> = Vec::new();
    let mut rec = |s: &str| log.push(s.to_string());
    rec("a"); rec("b");
    let owned = String::from("moved");
    let take = move || owned.len();
    let f = compose(add_k, |x| x * 2);
    let g = compose(|s: &str| s.len(), |n| n as i32 - 1);
    let mut c = counter();
    let (c1, c2, c3) = (c(), c(), c());
    put(&format!("{} {} {:?} {} {} {} {}\n", add_k(1), f(4), log, take(), g("four"), c1 + c2, c3));
    let table: [(&str, fn(i64) -> i64); 3] = [("dbl", dbl), ("neg", neg), ("abs", i64::abs)];
    let outs: Vec<String> = table.iter().map(|(n, f)| format!("{}={}", n, twice(*f, -3))).collect();
    let lens: Vec<usize> = ["aa", "b", ""].iter().copied().map(str::len).collect();
    let up: Vec<String> = ["x", "yz"].iter().map(|s| s.to_uppercase()).collect();
    put(&format!("{} {:?} {:?}\n", outs.join(","), lens, up));
    k + l as i32
}

// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: alloc's trait objects and the rest: Box<dyn Trait> and boxed closures,
// BinaryHeap, BTreeSet, LinkedList, Vec's drain, retain, dedup, insert,
// iterator chains (zip, rev, flat_map, filter_map, take_while, step_by),
// str's parse, trim, char_indices and to_lowercase.
#![no_std]
#![no_main]

extern crate alloc;
use alloc::boxed::Box;
use alloc::collections::{BTreeSet, BinaryHeap, LinkedList};
use alloc::string::String;
use alloc::vec;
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

#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    unsafe { exit(101) }
}

fn put(s: &str) { unsafe { write(1, s.as_ptr(), s.len()); } }

fn num(mut n: u64) {
    let mut b = [0u8; 20];
    let mut i = b.len();
    loop {
        i -= 1;
        b[i] = b'0' + (n % 10) as u8;
        n /= 10;
        if n == 0 { break; }
    }
    put(unsafe { core::str::from_utf8_unchecked(&b[i..]) });
}

fn line(name: &str, n: u64) { put(name); put(" "); num(n); put("\n"); }


trait Shape { fn area(&self) -> u64; fn name(&self) -> &str { "shape" } }
struct Sq(u64);
struct Rect { w: u64, h: u64 }
impl Shape for Sq { fn area(&self) -> u64 { self.0 * self.0 } fn name(&self) -> &str { "sq" } }
impl Shape for Rect { fn area(&self) -> u64 { self.w * self.h } }

fn adder(n: u64) -> Box<dyn Fn(u64) -> u64> { Box::new(move |x| x + n) }

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let k = argc as u64;
    // trait objects on the heap
    let shapes: Vec<Box<dyn Shape>> = vec![Box::new(Sq(3 * k)), Box::new(Rect { w: 2, h: 5 * k }), Box::new(Sq(1))];
    line("area", shapes.iter().map(|s| s.area()).sum());
    let names: String = shapes.iter().map(|s| s.name()).collect::<Vec<_>>().join("-");
    put(&names); put("\n");
    let fs: Vec<Box<dyn Fn(u64) -> u64>> = vec![adder(1), adder(10 * k), Box::new(|x| x * 3)];
    line("fns", fs.iter().fold(2, |acc, f| f(acc)));
    let mut counter = 0u64;
    let mut inc: Box<dyn FnMut() -> u64> = Box::new(|| { counter += 7; counter });
    inc(); inc();
    line("fnmut", inc());
    drop(inc);
    // BinaryHeap, BTreeSet, LinkedList
    let mut h = BinaryHeap::new();
    for i in [5u64, 1, 8, 3, 9, 2] { h.push(i * k); }
    let mut o = 0;
    while let Some(v) = h.pop() { o = o * 10 + v % 10; }
    line("heap", o);
    let set: BTreeSet<u64> = [4u64, 1, 4, 9, 1, 7].iter().map(|x| x * k).collect();
    line("set", set.iter().fold(0, |a, x| a * 10 + x) + set.contains(&9) as u64 * 100000);
    let mut l: LinkedList<u64> = LinkedList::new();
    l.push_back(2); l.push_front(1); l.push_back(3 * k);
    line("list", l.iter().rev().fold(0, |a, x| a * 10 + x));
    // Vec's drain, retain, dedup, insert
    let mut v: Vec<u64> = (1..=12).map(|i| i * k).collect();
    let d: Vec<u64> = v.drain(2..5).collect();
    v.retain(|x| x % 2 == 0);
    v.insert(1, 99);
    let mut w = vec![1u64, 1, 2, 2, 2, 3, 1, 1];
    w.dedup();
    line("vec", d.iter().sum::<u64>() * 1000 + v.len() as u64 * 100 + v[1] % 100);
    line("dedup", w.iter().fold(0, |a, x| a * 10 + x));
    // iterator chains
    let a = [1u64, 2, 3, 4, 5, 6];
    let z: u64 = a.iter().zip(a.iter().rev()).map(|(x, y)| x * y).sum();
    let fm: Vec<u64> = a.iter().flat_map(|&x| core::iter::repeat(x).take((x % 3) as usize)).collect();
    let fl: u64 = a.iter().filter_map(|&x| if x % 2 == 1 { Some(x * 10) } else { None }).sum();
    let tw = a.iter().take_while(|&&x| x < 4).count() as u64;
    let sb: u64 = (0..20).step_by(3 * k as usize).sum();
    line("zip", z);
    line("flat", fm.iter().fold(0, |a, x| a * 10 + x));
    line("chain", fl * 1000 + tw * 100 + sb);
    // str
    let t = "  42, 7,x, 300 ";
    let mut sum = 0u64;
    let mut bad = 0u64;
    for p in t.split(',') {
        match p.trim().parse::<u64>() { Ok(n) => sum += n, Err(_) => bad += 1 }
    }
    line("parse", sum * 10 + bad);
    let ci: usize = "aBcDé".char_indices().map(|(i, c)| if c.is_uppercase() { i } else { 0 }).sum();
    line("ci", ci as u64);
    let low = "HeLLo WoRLD".to_lowercase();
    put(&low); put("\n");
    (sum % 256) as i32
}

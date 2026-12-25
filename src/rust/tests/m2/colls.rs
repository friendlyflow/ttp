// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: collections further: BinaryHeap's into_sorted_vec, peek_mut and
// from a Vec; VecDeque as a ring (push_front/back, make_contiguous,
// range, retain, binary search); LinkedList's split_off, append and
// iter().rev(); BTreeMap's first/last_key_value, pop_first, retain,
// split_off, range_mut, values_mut, entry().and_modify().or_insert;
// BTreeSet's union, intersection, difference, symmetric_difference,
// is_subset; a word count sorted by count; a Box<dyn Fn> command table
// in a BTreeMap<String, ..>.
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

use alloc::collections::{BinaryHeap, BTreeMap, BTreeSet, LinkedList, VecDeque};
use alloc::collections::binary_heap::PeekMut;

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let mut h = BinaryHeap::from(alloc::vec![4, 9, 1, 7, 3 * argc]);
    if let Some(mut top) = h.peek_mut() { *top -= 8; }
    { let top = h.peek_mut().unwrap(); if *top > 5 { PeekMut::pop(top); } }
    h.push(11);
    put(&format!("{:?} {}\n", h.clone().into_sorted_vec(), h.len()));
    let mut d: VecDeque<i32> = VecDeque::with_capacity(4);
    for i in 0..6 { if i % 2 == 0 { d.push_back(i * argc) } else { d.push_front(i) } }
    d.rotate_right(2);
    let r: Vec<i32> = d.range(1..4).copied().collect();
    d.retain(|&x| x != 3);
    let mc = d.make_contiguous().to_vec();
    let mut sd: VecDeque<i32> = mc.iter().copied().collect();
    sd.make_contiguous().sort();
    put(&format!("{:?} {:?} {:?} {:?} {:?}\n", r, mc, sd, sd.binary_search(&4), (d.front(), d.back())));
    let mut l: LinkedList<&str> = ["a", "b", "c", "d", "e"].into_iter().collect();
    let mut tail = l.split_off(3);
    tail.push_front("x");
    l.append(&mut tail);
    let rv: Vec<&str> = l.iter().rev().copied().collect();
    let pb = l.pop_back();
    put(&format!("{:?} {:?} {} {:?}\n", l, rv, tail.is_empty(), pb));
    let mut m: BTreeMap<i32, String> = (1..=8).map(|i| (i * 10, format!("v{}", i))).collect();
    let fk = m.first_key_value().map(|(k, v)| (*k, v.clone()));
    let lk = m.last_key_value().map(|(k, _)| *k);
    let pf = m.pop_first();
    m.retain(|k, _| k % 20 != 0);
    let hi = m.split_off(&50);
    for (_, v) in m.range_mut(..40) { v.push('!'); }
    let mut hi2 = hi.clone();
    for v in hi2.values_mut() { *v = v.to_uppercase(); }
    put(&format!("{:?} {:?} {:?} {:?} {:?} {:?}\n", fk, lk, pf, m, hi, hi2));
    let text = "the cat and the dog and the bird saw a cat";
    let mut wc: BTreeMap<&str, u32> = BTreeMap::new();
    for w in text.split(' ') { wc.entry(w).and_modify(|c| *c += 1).or_insert(1); }
    let mut byc: Vec<(&str, u32)> = wc.into_iter().collect();
    byc.sort_by(|a, b| b.1.cmp(&a.1).then(a.0.cmp(b.0)));
    put(&format!("{:?}\n", &byc[..4]));
    let a: BTreeSet<i32> = (1..10).filter(|x| x % 2 == 1).collect();
    let b: BTreeSet<i32> = (1..10).filter(|x| x % 3 == 0).collect();
    let u: Vec<_> = a.union(&b).collect();
    let i: Vec<_> = a.intersection(&b).collect();
    let df: Vec<_> = a.difference(&b).collect();
    let sy: Vec<_> = a.symmetric_difference(&b).collect();
    let sub = [3, 9].into_iter().collect::<BTreeSet<_>>().is_subset(&b);
    put(&format!("{:?} {:?} {:?} {:?} {} {:?}\n", u, i, df, sy, sub, a.range(4..).next()));
    let mut cmds: BTreeMap<String, Box<dyn Fn(i64, i64) -> i64>> = BTreeMap::new();
    let k = argc as i64;
    cmds.insert("add".to_string(), Box::new(|a, b| a + b));
    cmds.insert("mul".to_string(), Box::new(move |a, b| a * b * k));
    cmds.insert("pow".to_string(), Box::new(|a, b| a.pow(b as u32)));
    let prog = [("add", 2, 3), ("pow", 2, 10), ("mul", 6, 7), ("nope", 0, 0)];
    let outs: Vec<Option<i64>> = prog.iter().map(|(c, a, b)| cmds.get(*c).map(|f| f(*a, *b))).collect();
    put(&format!("{:?} {:?}\n", outs, cmds.keys().collect::<Vec<_>>()));
    h.len() as i32 + byc[0].1 as i32
}

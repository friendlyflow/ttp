// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: alloc's collections: Rc and Weak, Arc, BTreeMap, VecDeque, a Vec of
// Boxes dropped in order, sort.
#![no_std]
#![no_main]

extern crate alloc;
use alloc::boxed::Box;
use alloc::collections::{BTreeMap, VecDeque};
use alloc::rc::Rc;
use alloc::sync::Arc;
use alloc::vec::Vec;
use core::alloc::{GlobalAlloc, Layout};
use core::cell::Cell;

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

struct Loud<'a> { id: u64, log: &'a Cell<u64> }

impl Drop for Loud<'_> {
    fn drop(&mut self) { self.log.set(self.log.get() * 10 + self.id); }
}

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let k = argc as u64;
    // Rc, Weak
    let a = Rc::new(Cell::new(5 * k));
    let b = Rc::clone(&a);
    let w = Rc::downgrade(&a);
    b.set(b.get() + 2);
    line("rc", a.get() * 10 + Rc::strong_count(&a) as u64);
    drop(a);
    drop(b);
    line("weak", w.upgrade().is_none() as u64);
    // Arc
    let x = Arc::new([1u64, 2, 3]);
    let y = x.clone();
    line("arc", y.iter().sum::<u64>() + Arc::strong_count(&x) as u64 * 100);
    // BTreeMap
    let mut m = BTreeMap::new();
    for i in [7u64, 3, 9, 1, 5, 3] { *m.entry(i * k).or_insert(0u64) += i; }
    let mut keys = 0;
    for (key, v) in &m { keys = keys * 10 + key; line("map", *v); }
    line("keys", keys);
    m.remove(&9);
    line("len", m.len() as u64 * 100 + *m.first_key_value().unwrap().0 + *m.last_key_value().unwrap().0 * 10);
    // VecDeque
    let mut d: VecDeque<u64> = VecDeque::new();
    for i in 0..10 { if i % 2 == 0 { d.push_back(i); } else { d.push_front(i); } }
    d.rotate_left(3);
    let mut s = 0;
    while let Some(v) = d.pop_front() { s = s * 3 + v; }
    line("deque", s);
    // drops in order, sort
    let log = Cell::new(0);
    {
        let mut v: Vec<Box<Loud>> = Vec::new();
        for id in [3, 1, 2] { v.push(Box::new(Loud { id, log: &log })); }
        v.sort_by_key(|l| l.id);
    }
    line("drops", log.get());
    let mut u: Vec<u64> = (0..50).map(|i| (i * 37 + 11) % 50).collect();
    u.sort_unstable();
    u.dedup();
    line("sorted", u.len() as u64 * 1000 + u[0] + u[49]);
    0
}

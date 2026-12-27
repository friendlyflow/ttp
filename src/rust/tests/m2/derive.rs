// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: derives and user types: Debug (also {:#?}), Clone, PartialEq, Ord
// and Default derived on structs and enums with data, sorted and used as
// BTreeMap keys; an Option<Box<Node>> list; a custom Iterator; mem::take,
// replace and swap; FnMut closures in a Vec; Ordering's then_with.
#![no_std]
#![no_main]

extern crate alloc;
use alloc::format;
use alloc::boxed::Box;
use alloc::collections::BTreeMap;
use core::cmp::Ordering;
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

#[derive(Debug, Clone, PartialEq, Eq, PartialOrd, Ord, Default)]
struct Ver { major: u16, minor: u16, tag: Option<String> }

#[derive(Debug, Clone, PartialEq, Eq, PartialOrd, Ord)]
enum Tok { Num(i64), Word(String), Pair(u8, char), End }

struct List { head: Option<Box<Cell>> }
struct Cell { v: i32, next: Option<Box<Cell>> }
impl List {
    fn push(&mut self, v: i32) { let old = self.head.take(); self.head = Some(Box::new(Cell { v, next: old })); }
    fn pop(&mut self) -> Option<i32> { self.head.take().map(|c| { self.head = c.next; c.v }) }
    fn rev(&mut self) {
        let mut prev: Option<Box<Cell>> = None;
        let mut cur = self.head.take();
        while let Some(mut c) = cur { cur = c.next.take(); c.next = prev; prev = Some(c); }
        self.head = prev;
    }
}

struct Fib { a: u64, b: u64 }
impl Iterator for Fib {
    type Item = u64;
    fn next(&mut self) -> Option<u64> { let r = self.a; self.a = self.b; self.b += r; Some(r) }
}

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let mut vs = alloc::vec![
        Ver { major: 1, minor: 2, tag: None },
        Ver { major: 0, minor: 9, tag: Some(String::from("rc")) },
        Ver { major: 1, minor: 2, tag: Some(String::from("a")) },
        Ver::default(),
    ];
    vs.sort();
    let c = vs[1].clone();
    put(&format!("{:?} {} {}\n", vs, c == vs[1], vs[0] < vs[3]));
    put(&format!("{:#?}\n", vs[2]));
    let mut toks = alloc::vec![Tok::Word(String::from("b")), Tok::End, Tok::Num(-3), Tok::Pair(2, 'x'), Tok::Num(argc as i64), Tok::Word(String::from("a"))];
    toks.sort_by(|x, y| y.cmp(x));
    put(&format!("{:?}\n", toks));
    let mut m: BTreeMap<Tok, usize> = BTreeMap::new();
    for (i, t) in toks.iter().enumerate() { m.insert(t.clone(), i); }
    put(&format!("{:?}\n", m.get(&Tok::Num(-3))));
    let mut l = List { head: None };
    for i in 1..=5 { l.push(i * argc); }
    l.rev();
    let a = l.pop(); let b = l.pop();
    let mut rest = 0; while let Some(x) = l.pop() { rest = rest * 10 + x; }
    put(&format!("{:?} {:?} {}\n", a, b, rest));
    let f: Vec<u64> = Fib { a: 0, b: 1 }.skip(5).step_by(2).take(5).collect();
    let big = Fib { a: 0, b: 1 }.take_while(|&x| x < 1000).filter(|x| x % 2 == 0).max();
    put(&format!("{:?} {:?}\n", f, big));
    let mut s1 = String::from("left"); let mut s2 = String::from("right");
    core::mem::swap(&mut s1, &mut s2);
    let old = core::mem::replace(&mut s1, String::from("new"));
    let taken = core::mem::take(&mut s2);
    put(&format!("{} {} {} [{}]\n", s1, old, taken, s2));
    let mut count = 0;
    {
        let mut fs: Vec<Box<dyn FnMut() -> i32 + '_>> = Vec::new();
        fs.push(Box::new(|| { count += 1; count }));
        let mut k = 10;
        fs.push(Box::new(move || { k += argc; k }));
        let mut out = Vec::new();
        for _ in 0..3 { for g in fs.iter_mut() { out.push(g()); } }
        put(&format!("{:?}\n", out));
    }
    let mut words = alloc::vec!["bb", "a", "ccc", "dd", "e"];
    words.sort_by(|x, y| y.len().cmp(&x.len()).then_with(|| x.cmp(y)));
    let o = 3.cmp(&5).then(Ordering::Greater).reverse();
    put(&format!("{:?} {:?} {}\n", words, o, count));
    count + rest
}

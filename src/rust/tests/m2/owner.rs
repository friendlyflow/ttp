// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
//
// M2: ownership shapes: a tree of Rc<RefCell<Node>> children with Weak
// parents (walk up and down, drop order seen by a Drop counter in a
// static AtomicUsize), structs holding references with lifetimes (a
// parser over &'a str returning &'a str slices), generic traits with
// associated types over references, Cow-like enum, sort_by_cached_key,
// iter().rev().enumerate(), mem::replace in a state machine.
#![no_std]
#![no_main]

extern crate alloc;
use alloc::format;
use alloc::rc::{Rc, Weak};
use alloc::string::String;
use alloc::vec::Vec;
use core::alloc::{GlobalAlloc, Layout};
use core::cell::RefCell;
use core::sync::atomic::{AtomicUsize, Ordering};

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

static DROPS: AtomicUsize = AtomicUsize::new(0);

struct Node { name: String, parent: RefCell<Weak<Node>>, kids: RefCell<Vec<Rc<Node>>> }
impl Drop for Node { fn drop(&mut self) { DROPS.fetch_add(self.name.len(), Ordering::Relaxed); } }
fn node(name: &str) -> Rc<Node> { Rc::new(Node { name: String::from(name), parent: RefCell::new(Weak::new()), kids: RefCell::new(Vec::new()) }) }
fn adopt(p: &Rc<Node>, c: Rc<Node>) { *c.parent.borrow_mut() = Rc::downgrade(p); p.kids.borrow_mut().push(c); }
fn path(n: &Rc<Node>) -> String {
    let mut parts = Vec::new();
    let mut cur = Some(n.clone());
    while let Some(x) = cur { parts.push(x.name.clone()); cur = x.parent.borrow().upgrade(); }
    parts.reverse();
    parts.join("/")
}
fn count(n: &Rc<Node>) -> usize { 1 + n.kids.borrow().iter().map(count).sum::<usize>() }

struct Words<'a> { s: &'a str }
impl<'a> Iterator for Words<'a> {
    type Item = &'a str;
    fn next(&mut self) -> Option<&'a str> {
        let t = self.s.trim_start();
        if t.is_empty() { return None; }
        let end = t.find(|c: char| c.is_whitespace()).unwrap_or(t.len());
        let (w, rest) = t.split_at(end);
        self.s = rest;
        Some(w)
    }
}
fn longest<'a>(a: &'a str, b: &'a str) -> &'a str { if b.len() > a.len() { b } else { a } }

trait Container { type Item; fn items(&self) -> Vec<&Self::Item>; fn first(&self) -> Option<&Self::Item> { self.items().into_iter().next() } }
struct Shelf { books: Vec<(String, u32)> }
impl Container for Shelf { type Item = (String, u32); fn items(&self) -> Vec<&(String, u32)> { self.books.iter().filter(|b| b.1 > 0).collect() } }

enum Text<'a> { Borrowed(&'a str), Owned(String) }
impl<'a> Text<'a> {
    fn as_str(&self) -> &str { match self { Text::Borrowed(s) => s, Text::Owned(s) => s.as_str() } }
    fn to_mut(&mut self) -> &mut String {
        if let Text::Borrowed(s) = *self { *self = Text::Owned(String::from(s)); }
        match self { Text::Owned(s) => s, Text::Borrowed(_) => unreachable!() }
    }
}
fn shout<'a>(s: &'a str) -> Text<'a> { if s.ends_with('!') { let mut t = Text::Borrowed(s); t.to_mut().push('!'); t } else { Text::Borrowed(s) } }

enum State { Idle, Run(u32), Done(String) }
fn step(s: &mut State) -> u32 {
    let old = core::mem::replace(s, State::Idle);
    let (next, out) = match old {
        State::Idle => (State::Run(1), 0),
        State::Run(k) if k >= 3 => (State::Done(format!("ran {}", k)), k),
        State::Run(k) => (State::Run(k + 1), k),
        State::Done(m) => (State::Done(m), 99),
    };
    *s = next;
    out
}

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let n = argc as usize;
    let paths;
    {
        let root = node("root");
        let usr = node("usr");
        let bin = node("bin");
        adopt(&usr, bin.clone());
        adopt(&usr, node("lib"));
        adopt(&root, usr.clone());
        adopt(&root, node("etc"));
        paths = format!("{} {} {} {} {}", path(&bin), count(&root), Rc::strong_count(&usr), Rc::weak_count(&usr), DROPS.load(Ordering::Relaxed));
        drop(usr);
        let still = bin.parent.borrow().upgrade().map(|p| p.name.clone());
        put(&format!("{} {:?}\n", paths, still));
    }
    put(&format!("drops {}\n", DROPS.load(Ordering::Relaxed)));
    let text = String::from("  the quick  brown\tfox jumps over the lazy dog ");
    let ws: Vec<&str> = Words { s: &text }.collect();
    let long = ws.iter().fold("", |a, b| longest(a, b));
    let mut by_len = ws.clone();
    by_len.sort_by_cached_key(|w| (core::cmp::Reverse(w.len()), *w));
    put(&format!("{:?} {} {:?}\n", ws, long, &by_len[..4]));
    let sh = Shelf { books: alloc::vec![(String::from("a"), 0), (String::from("bb"), 2 * n as u32), (String::from("c"), 1)] };
    put(&format!("{:?} {:?}\n", sh.first(), sh.items().len()));
    let t1 = shout("hey!");
    let t2 = shout("calm");
    let back: Vec<(usize, char)> = "abc".chars().rev().enumerate().collect();
    put(&format!("{} {} {:?} {}\n", t1.as_str(), t2.as_str(), back, matches!(t1, Text::Owned(_))));
    let mut st = State::Idle;
    let outs: Vec<u32> = (0..6).map(|_| step(&mut st)).collect();
    let fin = if let State::Done(m) = &st { m.clone() } else { String::new() };
    put(&format!("{:?} {}\n", outs, fin));
    (DROPS.load(Ordering::Relaxed) + ws.len() + outs.iter().sum::<u32>() as usize) as i32
}

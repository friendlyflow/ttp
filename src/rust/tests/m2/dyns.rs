// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: trait objects further: upcasting &dyn Sub to &dyn Super, dyn Any's
// downcast_ref, Box<dyn FnOnce>, Box<dyn Iterator>, Rc<dyn Trait>, Rc<str>
// and Arc<[T]> (unsized in a counted box), associated types and consts.
#![no_std]
#![no_main]

extern crate alloc;
use alloc::format;
use alloc::boxed::Box;
use alloc::rc::Rc;
use alloc::sync::Arc;
use core::any::Any;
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

trait Named { fn name(&self) -> String; }
trait Animal: Named { fn legs(&self) -> u32; fn describe(&self) -> String { format!("{} has {} legs", self.name(), self.legs()) } }
struct Dog; struct Bird(u32);
impl Named for Dog { fn name(&self) -> String { String::from("dog") } }
impl Named for Bird { fn name(&self) -> String { format!("bird{}", self.0) } }
impl Animal for Dog { fn legs(&self) -> u32 { 4 } }
impl Animal for Bird { fn legs(&self) -> u32 { 2 } }

fn label(n: &dyn Named) -> String { format!("<{}>", n.name()) }

trait Shape { type Unit; const SIDES: u32; fn unit(&self) -> Self::Unit; }
struct Tri; struct Quad;
impl Shape for Tri { type Unit = u8; const SIDES: u32 = 3; fn unit(&self) -> u8 { 7 } }
impl Shape for Quad { type Unit = String; const SIDES: u32 = 4; fn unit(&self) -> String { String::from("m") } }
fn sides<S: Shape>(_: &S) -> u32 { S::SIDES * 10 }

fn evens(n: u32) -> Box<dyn Iterator<Item = u32>> { Box::new((0..n).filter(|x| x % 2 == 0)) }

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let zoo: Vec<Box<dyn Animal>> = alloc::vec![Box::new(Dog), Box::new(Bird(argc as u32))];
    let mut out = Vec::new();
    for a in zoo.iter() {
        let n: &dyn Named = a.as_ref();
        out.push(format!("{} {}", a.describe(), label(n)));
    }
    put(&format!("{}\n", out.join("; ")));
    let things: Vec<Box<dyn Any>> = alloc::vec![Box::new(5u32), Box::new(String::from("five")), Box::new(Dog)];
    let mut found = Vec::new();
    for t in things.iter() {
        if let Some(x) = t.downcast_ref::<u32>() { found.push(format!("u32 {}", x)); }
        else if let Some(s) = t.downcast_ref::<String>() { found.push(format!("str {}", s)); }
        else { found.push(String::from("other")); }
    }
    put(&format!("{:?}\n", found));
    let s = String::from("moved");
    let once: Box<dyn FnOnce(i32) -> String> = Box::new(move |k| format!("{}{}", s, k));
    put(&format!("{}\n", once(argc)));
    let total: u32 = evens(10).chain(evens(5)).sum();
    let shared: Rc<dyn Named> = Rc::new(Bird(9));
    let s2 = shared.clone();
    let rs: Rc<str> = Rc::from("shared str");
    let ar: Arc<[u32]> = Arc::from(alloc::vec![1, 2, 3, argc as u32]);
    let ar2 = Arc::clone(&ar);
    put(&format!("{} {} {} {} {:?} {}\n", total, s2.name(), Rc::strong_count(&shared), &rs[..6], ar2, ar.iter().sum::<u32>()));
    put(&format!("{} {} {} {}\n", sides(&Tri), sides(&Quad), Tri.unit(), Quad.unit()));
    (total as i32) + argc
}

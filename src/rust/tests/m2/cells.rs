// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: shared ownership and trait objects: Rc<RefCell<..>> shared by two
// owners, Cell, Weak upgrade after a drop, Vec<Box<dyn Trait>> with a
// default method, borrow_mut through a clone.
#![no_std]
#![no_main]

extern crate alloc;
use alloc::format;
use alloc::rc::{Rc, Weak};
use alloc::boxed::Box;
use core::cell::{Cell, RefCell};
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

trait Shape {
    fn area(&self) -> u32;
    fn name(&self) -> String { format!("shape{}", self.area()) }
}
struct Sq(u32);
struct Rect { w: u32, h: u32 }
impl Shape for Sq { fn area(&self) -> u32 { self.0 * self.0 } }
impl Shape for Rect {
    fn area(&self) -> u32 { self.w * self.h }
    fn name(&self) -> String { format!("rect{}x{}", self.w, self.h) }
}

struct Node { val: i32, kids: Vec<Rc<RefCell<Node>>> }

fn sum(n: &Rc<RefCell<Node>>) -> i32 {
    let b = n.borrow();
    b.val + b.kids.iter().map(sum).sum::<i32>()
}

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let shared = Rc::new(RefCell::new(Vec::<i32>::new()));
    let a = Rc::clone(&shared);
    let b = shared.clone();
    a.borrow_mut().push(argc * 3);
    b.borrow_mut().push(argc * 4);
    shared.borrow_mut().extend([5, 6]);
    put(&format!("{:?} {}\n", shared.borrow(), Rc::strong_count(&shared)));
    let c = Cell::new(argc);
    c.set(c.get() + 10);
    let w: Weak<RefCell<Vec<i32>>> = Rc::downgrade(&shared);
    drop(a); drop(b);
    let up = w.upgrade().map(|r| r.borrow().len()).unwrap_or(99);
    drop(shared);
    let gone = w.upgrade().is_none();
    put(&format!("{} {} {}\n", c.get(), up, gone));
    let shapes: Vec<Box<dyn Shape>> = alloc::vec![Box::new(Sq(3)), Box::new(Rect { w: 2, h: 5 }), Box::new(Sq(argc as u32))];
    let names: Vec<String> = shapes.iter().map(|s| s.name()).collect();
    let total: u32 = shapes.iter().map(|s| s.area()).sum();
    put(&format!("{} {}\n", names.join(" "), total));
    let leaf = |v| Rc::new(RefCell::new(Node { val: v, kids: Vec::new() }));
    let root = Rc::new(RefCell::new(Node { val: 1, kids: alloc::vec![leaf(2), leaf(3)] }));
    let k = root.borrow().kids[0].clone();
    k.borrow_mut().kids.push(leaf(10 * argc));
    k.borrow_mut().val += 100;
    let t = sum(&root);
    put(&format!("{}\n", t));
    t
}

// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: drop order: a struct's fields in declaration order, a Vec's
// elements front to back, tuples, shadowed bindings at the scope's end
// (in reverse), temporaries at the end of their statement, a value moved
// into a function and dropped there, mem::drop and mem::forget,
// ManuallyDrop, Option::take and replace, drops on break and continue
// out of loops, a loop that reassigns (the old value dropped first),
// conditional moves (a live flag), Box<dyn Trait> and Rc's last owner.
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

use core::cell::RefCell;
use core::mem::ManuallyDrop;
use alloc::rc::Rc;

struct Log(RefCell<String>);
static mut LOG: Option<Log> = None;
fn log(s: &str) { unsafe { (*core::ptr::addr_of!(LOG)).as_ref().unwrap().0.borrow_mut().push_str(s); } }
fn take_log() -> String { unsafe { core::mem::take(&mut *(*core::ptr::addr_of!(LOG)).as_ref().unwrap().0.borrow_mut()) } }

struct D(&'static str);
impl Drop for D { fn drop(&mut self) { log(self.0); log(" "); } }
struct Pair { _a: D, _b: D }
trait T { fn n(&self) -> u8; }
impl T for D { fn n(&self) -> u8 { self.0.len() as u8 } }

fn eat(_d: D) { log("eat "); }
fn mk(s: &'static str) -> D { D(s) }

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    unsafe { *core::ptr::addr_of_mut!(LOG) = Some(Log(RefCell::new(String::new()))); }
    { let _p = Pair { _a: D("a"), _b: D("b") }; let _v = alloc::vec![D("v1"), D("v2")]; let _t = (D("t1"), D("t2")); }
    put(&format!("1: {}\n", take_log()));
    { let x = D("x1"); let x = D("x2"); let _ = &x; log("| "); mk("tmp").n(); log("| "); eat(D("e")); }
    put(&format!("2: {}\n", take_log()));
    { let a = D("m1"); let b = D("m2"); let c = D("m3"); drop(b); core::mem::forget(c); let _md = ManuallyDrop::new(D("md")); log("end "); let _ = a; }
    put(&format!("3: {}\n", take_log()));
    { let mut o = Some(D("o1")); let t = o.take(); log("took "); let old = o.replace(D("o2")); log(if old.is_none() { "none " } else { "some " }); drop(t); }
    put(&format!("4: {}\n", take_log()));
    for i in 0..4 {
        let _l = D(["l0", "l1", "l2", "l3"][i]);
        if i == 1 { continue; }
        if i == 2 { break; }
        log("body ");
    }
    put(&format!("5: {}\n", take_log()));
    { let mut r = D("r0"); for s in ["r1", "r2"] { r = D(s); log("set "); } let _ = &r; }
    put(&format!("6: {}\n", take_log()));
    {
        let c = D("c");
        if argc > 5 { eat(c); } else { log("kept "); }
        let d = D("d");
        if argc == 1 { eat(d); } else { log("kept "); }
        log("end ");
    }
    put(&format!("7: {}\n", take_log()));
    {
        let b: Box<dyn T> = Box::new(D("box"));
        let n = b.n();
        let r1 = Rc::new(D("rc"));
        let r2 = Rc::clone(&r1);
        drop(r1); log("r1 ");
        let w = Rc::downgrade(&r2);
        drop(r2); log(if w.upgrade().is_none() { "gone " } else { "alive " });
        log(&format!("{} ", n));
    }
    put(&format!("8: {}\n", take_log()));
    argc
}

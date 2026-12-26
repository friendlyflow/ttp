// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: alloc's format! and String: format! of numbers, Debug of a Vec and a
// struct, String's push, insert, split, replace, chars, to_uppercase, a
// Vec<String> sorted.
#![no_std]
#![no_main]

extern crate alloc;
use alloc::format;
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

#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    unsafe { exit(101) }
}

fn put(s: &str) { unsafe { write(1, s.as_ptr(), s.len()); } }

#[derive(Debug)]
struct Pt { x: i32, y: i32 }

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let s = format!("{} {:x} {:>6.2} {:?}\n", argc * -7, 255 * argc, 3.14159f64, Pt { x: argc, y: -2 });
    put(&s);
    let v: Vec<u32> = (1..=5).map(|i| i * i).collect();
    put(&format!("{:?} {}\n", v, v.len()));
    let mut t = String::from("hello");
    t.push_str(", world");
    t.insert(0, '>');
    let u = t.replace("o", "0").to_uppercase();
    put(&u);
    put("\n");
    let mut words: Vec<String> = "pear fig apple kiwi banana".split(' ').map(|w| w.to_string()).collect();
    words.sort();
    put(&words.join(","));
    put("\n");
    let n = t.chars().filter(|c| c.is_alphabetic()).count();
    put(&(n * 2).to_string());
    put("\n");
    (s.len() + u.len()) as i32
}

// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: alloc from its THIR: a global allocator on malloc and free, a Vec
// that grows, a Box, a String.
#![no_std]
#![no_main]

extern crate alloc;
use alloc::boxed::Box;
use alloc::string::String;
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

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let mut v: Vec<u32> = Vec::new();
    for i in 0..100 { v.push(i * argc as u32); }
    let b = Box::new(v.iter().sum::<u32>());
    let mut s = String::new();
    s.push_str("vec ");
    s.push('o');
    s.push_str("k\n");
    put(&s);
    (*b % 256) as i32
}

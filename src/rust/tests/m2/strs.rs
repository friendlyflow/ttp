// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: str and String: split_whitespace, trim, parse, find/rfind, lines,
// char_indices, bytes, repeat, to_lowercase, starts_with, strip_prefix;
// iterator adaptors over them: zip, chain, rev, step_by, take_while, skip,
// flat_map, windows, chunks, peekable, fold, max_by_key, position.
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

fn adder(k: i32) -> Box<dyn Fn(i32) -> i32> { Box::new(move |x| x + k) }

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let text = "  alpha 12 beta -7\ngamma 30  \n delta x9 ";
    let words: Vec<&str> = text.split_whitespace().collect();
    let nums: Vec<i32> = words.iter().filter_map(|w| w.parse().ok()).collect();
    let total: i32 = nums.iter().sum::<i32>() * argc;
    put(&format!("{} {:?} {}\n", words.len(), nums, total));
    for (i, l) in text.lines().enumerate() {
        put(&format!("{}:[{}] ", i, l.trim()));
    }
    put("\n");
    let s = String::from("Hello, Wörld! Hello?");
    put(&format!("{:?} {:?} {} {}\n", s.find("llo"), s.rfind("Hello"), s.to_lowercase(), s.len()));
    let ci: Vec<(usize, char)> = s.char_indices().filter(|(_, c)| !c.is_ascii()).collect();
    let bsum: u32 = s.bytes().map(|b| b as u32).sum();
    put(&format!("{:?} {} {}\n", ci, bsum, "ab".repeat(3)));
    let rest = s.strip_prefix("Hello, ").unwrap_or("none");
    put(&format!("{} {}\n", rest, s.starts_with("Hell")));
    let a = [1, 2, 3, 4, 5, 6, 7, 8];
    let z: Vec<i32> = a.iter().zip(a.iter().rev()).map(|(x, y)| x * y).collect();
    let c: Vec<i32> = a.iter().copied().step_by(3).chain(a.iter().copied().skip(6)).collect();
    let tw: Vec<i32> = a.iter().copied().take_while(|x| x * x < 20).collect();
    let fm: Vec<i32> = a.iter().take(3).flat_map(|&x| [x, x * 10]).collect();
    put(&format!("{:?} {:?} {:?} {:?}\n", z, c, tw, fm));
    let w: Vec<i32> = a.windows(3).map(|w| w.iter().sum()).collect();
    let ch: Vec<usize> = a.chunks(3).map(|c| c.len()).collect();
    let mut pk = a.iter().peekable();
    let mut runs = 0;
    while let Some(x) = pk.next() {
        if let Some(&&n) = pk.peek() { if n == x + 1 { runs += 1; } }
    }
    put(&format!("{:?} {:?} {}\n", w, ch, runs));
    let names = ["kiwi", "banana", "fig", "cherry"];
    let longest = names.iter().max_by_key(|n| n.len()).unwrap();
    let pos = names.iter().position(|&n| n == "fig");
    let joined = names.iter().fold(String::new(), |mut acc, n| { if !acc.is_empty() { acc.push('+'); } acc.push_str(&n[..2]); acc });
    put(&format!("{} {:?} {}\n", longest, pos, joined));
    let f = adder(argc * 5);
    let g: Vec<Box<dyn Fn(i32) -> i32>> = alloc::vec![adder(1), f, Box::new(|x| x * x)];
    let r: i32 = g.iter().map(|h| h(7)).sum();
    put(&format!("{}\n", r));
    r
}

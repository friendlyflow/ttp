// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: format! further: width and precision from arguments ({:>w$}
// {:.*} {:1$}), named and inline arguments, {:#010x} {:o} {:X} {:#b}
// {:e} {:E} of ints and floats, Debug of tuples, nested Option/Result,
// {:#?} of a Vec of structs and a BTreeMap, escapes in Debug of str and
// char, f32/f64 edge values (NaN, inf, -0.0, subnormal, MAX), a Display
// that honours the formatter's width (f.pad) and its alternate flag.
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

use alloc::collections::BTreeMap;
use core::fmt;

#[derive(Debug)]
struct P { name: &'static str, at: (i8, i8), tag: Option<char> }
struct Money(i64);
impl fmt::Display for Money {
    fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
        let s = if f.alternate() { format!("EUR {}.{:02}", self.0 / 100, self.0 % 100) } else { format!("{}.{:02}", self.0 / 100, self.0 % 100) };
        f.pad(&s)
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let w = 6 + argc as usize;
    let pr = 2 + argc as usize;
    let pi = 3.14159265f64;
    let name = "ff";
    put(&format!("[{:>w$}] [{:<1$}] [{:^w$.pr$}] [{:.*}] [{name}:{name:>5}] [{pi:+.2}]\n", "ab", 5, pi, 3, 2.0f64 / 3.0, w = w, pr = pr));
    let n = 3054i32 * argc;
    put(&format!("{:#010x} {:o} {:X} {:#b} {:e} {:E} {:x}\n", n, n, n, 37u8, 1234567u32, 0.00042f64, -1i8));
    put(&format!("{:e} {:.3e} {:e} {:?} {:?}\n", 1500.0f32, 123456.0f64, 0.0f64, 1e21f64, 1e-7f64));
    let nan = f64::NAN; let inf = f32::INFINITY;
    put(&format!("{} {} {} {:?} {} {:?} {:?} {}\n", nan, -inf, -0.0f64, -0.0f32, f64::MAX, f64::MIN_POSITIVE, 5e-324f64, f32::EPSILON));
    put(&format!("{:?} {:?} {:?}\n", (1, "two", 3.0f32), Some(Ok::<(i32, char), ()>((4, 'x'))), [None, Some(Err::<u8, &str>("no"))]));
    put(&format!("{:?} {:?} {:?} {:?}\n", "tab\there \"q\" back\\ nl\n", '\'', '\u{7f}', "é\u{200b}😀"));
    let ps = alloc::vec![P { name: "a", at: (1, -2), tag: Some('z') }, P { name: "b", at: (0, 0), tag: None }];
    put(&format!("{:#?}\n", ps));
    let mut m = BTreeMap::new();
    m.insert("k2", alloc::vec![1, 2]); m.insert("k1", alloc::vec![]);
    put(&format!("{:#?} {:?}\n", m, m));
    let c = Money(-1234 * argc as i64 + 2468);
    put(&format!("[{}] [{:>10}] [{:<#14}] [{:*^12}]\n", c, c, c, Money(5)));
    put(&format!("{:5}|{:<5}|{:^5}|{:>5}|{:05}|{:+05}|{:<05}\n", 42, 42, 42, 42, -42, 42, 7));
    put(&format!("{:?} {:?} {:10.3?} {:#?}\n", 1.0f64, 0.1f32 + 0.2f32, 2.5f64, (1,)));
    n
}

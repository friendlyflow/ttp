// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
//
// M2: text and formatting: Display impls with width, fill and alignment
// ({:>8} {:<5} {:^7} {:*^9} {:08.2} {:+}), core::fmt::Write into a String
// with write!, Debug of strings with escapes and of chars, UTF-8: chars
// of several bytes, char_indices, len_utf8, char::from_u32, to_digit,
// is_alphanumeric, encode_utf8; a generic trait with a default method and
// blanket impl, Iterator::sum and product, sort of &str, String::retain.
#![no_std]
#![no_main]

extern crate alloc;
use alloc::format;
use alloc::string::{String, ToString};
use alloc::vec::Vec;
use core::alloc::{GlobalAlloc, Layout};
use core::fmt::{self, Write};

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

struct Money { cents: i64 }
impl fmt::Display for Money {
    fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
        let s = format!("${}.{:02}", self.cents / 100, self.cents % 100);
        f.pad(&s)
    }
}
struct Pt(i32, i32);
impl fmt::Display for Pt {
    fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
        if f.alternate() { write!(f, "Pt[{} {}]", self.0, self.1) } else { write!(f, "({}, {})", self.0, self.1) }
    }
}
impl fmt::Debug for Pt {
    fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
        f.debug_tuple("Pt").field(&self.0).field(&self.1).finish()
    }
}

trait Describe { fn tag(&self) -> String; fn shout(&self) -> String { let mut t = self.tag(); t.make_ascii_uppercase(); t } }
impl<T: fmt::Display> Describe for T { fn tag(&self) -> String { format!("<{}>", self) } }

#[derive(Clone, Copy, Debug, PartialEq)]
struct Frac(i64, i64);
impl core::iter::Sum for Frac {
    fn sum<I: Iterator<Item = Frac>>(it: I) -> Frac { it.fold(Frac(0, 1), |a, b| Frac(a.0 * b.1 + b.0 * a.1, a.1 * b.1)) }
}
impl<'a> core::iter::Product<&'a Frac> for Frac {
    fn product<I: Iterator<Item = &'a Frac>>(it: I) -> Frac { it.fold(Frac(1, 1), |a, b| Frac(a.0 * b.0, a.1 * b.1)) }
}

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let n = argc as i64;
    let m = Money { cents: 12345 * n + 6 };
    put(&format!("[{:>10}] [{:<10}] [{:^11}] [{:*^12}] [{}]\n", m, m, m, m, Money { cents: 5 }));
    put(&format!("[{:08.2}] [{:+}] [{:>6}] [{:<4}|] [{:^5}] [{:#x}] [{:#010b}] [{:e}]\n", 3.14159 * n as f64, 7 * n, -12, 'x', true, 255, 5, 1234.5));
    let p = Pt(3, -4);
    put(&format!("{} {:#} {:?} {:#?}\n", p, p, p, Pt(1, 2)));
    let mut s = String::new();
    write!(s, "{}-{}", 1, "a").unwrap();
    writeln!(s, " {:?}", [1u8, 2]).unwrap();
    for i in 0..3 { write!(&mut s, "{}", i * n).unwrap(); }
    put(&s);
    put(&format!("{:?} {:?} {:?} {:?}\n", "tab\there \"q\" \\ \n", 'é', '\'', "ünï €"));
    let w = "héllo, wörld € 𝄞!";
    let lens: Vec<usize> = w.chars().map(|c| c.len_utf8()).collect();
    let idx: Vec<(usize, char)> = w.char_indices().filter(|(_, c)| !c.is_ascii()).collect();
    put(&format!("{} {} {:?} {:?}\n", w.len(), w.chars().count(), lens, idx));
    let up: String = w.chars().rev().filter(|c| c.is_alphanumeric()).collect();
    let digs: Vec<Option<u32>> = ['7', 'f', 'z', '٣'].iter().map(|c| c.to_digit(16)).collect();
    let mut buf = [0u8; 4];
    let enc = '€'.encode_utf8(&mut buf).len();
    put(&format!("{} {:?} {} {:?} {:?}\n", up, digs, enc, char::from_u32(0x1F600 + n as u32), char::from_u32(0xD800)));
    put(&format!("{} {} {}\n", 42.tag(), "hi".shout(), m.shout()));
    let fr = [Frac(1, 2), Frac(1, 3), Frac(1, 6 * n)];
    let total: Frac = fr.iter().copied().sum();
    let prod: Frac = fr.iter().product();
    let isum: i64 = (1..=10).map(|x| x * n).sum();
    let ip: u64 = (1..=15u64).product();
    put(&format!("{:?} {:?} {} {}\n", total, prod, isum, ip));
    let mut words: Vec<&str> = "pear apple fig banana apple cherry".split(' ').collect();
    words.sort();
    words.dedup();
    let mut t = String::from("a1b2c3d4");
    t.retain(|c| c.is_ascii_digit());
    let caps: Vec<String> = words.iter().map(|w| { let mut c = w.chars(); match c.next() { Some(f) => f.to_uppercase().collect::<String>() + c.as_str(), None => String::new() } }).collect();
    put(&format!("{:?} {} {:?} {}\n", words, t, caps, words.join("+").to_string().replace("an", "AN")));
    (total.0 + total.1 + t.len() as i64) as i32
}

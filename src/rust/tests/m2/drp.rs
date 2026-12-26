// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: what Vec::extend and collect stood on, each a number of its own:
// drops of a captured Drop value (SetLenOnDrop) through for_each and fold,
// split and memchr (a [x; 8] of a u8 variable), collect of Strings, closures
// that return a String, find and rfind.
#![no_std]
#![feature(slice_internals)]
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
fn panic(p: &core::panic::PanicInfo) -> ! {
    if let Some(l) = p.location() { put(l.file()); put(":"); let mut n = l.line(); let mut b = [0u8; 10]; let mut i = 10; loop { i -= 1; b[i] = b'0' + (n % 10) as u8; n /= 10; if n == 0 { break; } } put(unsafe { core::str::from_utf8_unchecked(&b[i..]) }); put("\n"); }
    unsafe { exit(101) }
}

fn put(s: &str) { unsafe { write(1, s.as_ptr(), s.len()); } }

struct Guard<'a> { n: u64, out: &'a mut u64 }
impl Drop for Guard<'_> { fn drop(&mut self) { *self.out = self.n; } }
fn take(g: Guard<'_>) -> u64 { g.n }
fn each<F: FnMut(u64)>(n: u64, mut f: F) { for i in 0..n { f(i); } }
fn fold1<F: FnMut(u64)>(n: u64, f: F) { let mut f = f; for i in 0..n { f(i); } }
struct G2<'a> { n: core::cell::Cell<u64>, out: &'a core::cell::Cell<u64> }
impl Drop for G2<'_> { fn drop(&mut self) { self.out.set(self.n.get()); } }
fn inner<F: FnMut(u64)>(mut f: F) { f(5); }
fn outer<F: FnMut(u64)>(f: F) { let mut f = f; inner(move |x| f(x)); }
fn direct<F: FnMut(u64)>(mut f: F) { f(6); }
// the text's bytes 8-aligned (a literal's own alignment is the compiler's)
#[repr(align(8))]
struct Al([u8; 32]);
struct SetLen<'a> { len: &'a mut u64, local: u64 }
impl SetLen<'_> { fn inc(&mut self) { self.local += 1; } }
impl Drop for SetLen<'_> { fn drop(&mut self) { *self.len = self.local; } }
fn ext1(v: &mut u64, n: u64) { let mut l = SetLen { local: *v, len: v }; (1..=n).for_each(move |_e| { l.inc(); }); }
fn ext2(v: &mut u64, n: u64) { let mut l = SetLen { local: *v, len: v }; (1..=n).map(|i| i * i).for_each(move |_e| { l.inc(); }); }
fn ext3(v: &mut u64, n: u64) { let mut l = SetLen { local: *v, len: v }; (1..n + 1).for_each(move |_e| { l.inc(); }); }
#[inline(never)]
fn rep8b(x: u8) -> u64 { u64::from_ne_bytes([x, x, x, x, x, x, x, x]) }
#[inline(never)]
fn rep8c(x: u8) -> u64 { let a = [x; 8]; u64::from_ne_bytes(a) }
#[inline(never)]
fn rep4(x: u16) -> u64 { let a = [x; 4]; unsafe { core::mem::transmute::<[u16; 4], u64>(a) } }
#[inline(never)]
fn rep8d(x: u8) -> u64 { let a = [x; 8]; (a[0] as u64 + a[1] as u64 + a[7] as u64) % 61 }
#[inline(never)]
fn rep8(x: u8) -> u64 { u64::from_ne_bytes([x; 8]) }
fn callf<F: FnMut(&str) -> alloc::string::String>(mut f: F) -> usize { f("abcde").len() }
#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let mut a = 0u64; let mut b = 0u64; let mut c = 0u64; let mut d = 0u64;
    { let g = Guard { n: 7, out: &mut a }; take(g); }
    { let mut g = Guard { n: 0, out: &mut b }; each(3, move |i| { g.n += i + 1; }); }
    { let mut g = Guard { n: 0, out: &mut c }; fold1(4, move |i| { g.n += i + 1; }); }
    { let mut v: alloc::vec::Vec<u64> = alloc::vec::Vec::new(); v.extend((1..=argc as u64 * 5).map(|i| i * i)); d = v.len() as u64; }
    let e = core::cell::Cell::new(0u64); let f = core::cell::Cell::new(0u64);
    { let g = G2 { n: core::cell::Cell::new(0), out: &e }; outer(move |x| g.n.set(x)); }
    { let g = G2 { n: core::cell::Cell::new(0), out: &f }; direct(move |x| g.n.set(x)); }
    let n = argc as u64;
    let h = (1..=3 * n).count() as u64;
    let i = (1..=3 * n).map(|i| i * i).next().unwrap_or(9);
    let j = "a b".split(' ').next().is_some() as u64;
    let k = (1..4 * n).map(|i| i + 1).size_hint().0 as u64;
    let l = (1..=4 * n).size_hint().0 as u64;
    let (mut m1, mut m2, mut m3) = (0u64, 0u64, 0u64);
    ext1(&mut m1, 5 * n); ext2(&mut m2, 5 * n); ext3(&mut m3, 5 * n);
    let t = "pear fig apple";
    let s1 = t.split(' ').count() as u64;
    let s2 = t.split(' ').map(|w| w.len()).sum::<usize>() as u64;
    let v3: alloc::vec::Vec<&str> = t.split(' ').collect();
    let s3 = v3.len() as u64 * 10 + v3[1].len() as u64;
    let s4 = "fig".to_string().len() as u64;
    let v5: alloc::vec::Vec<alloc::string::String> = t.split(' ').map(|w| w.to_string()).collect();
    let s5 = v5[0].len() as u64 * 10 + v5[2].len() as u64;
    let w: &str = if argc > 0 { "abcd" } else { "x" };
    let s6 = alloc::string::ToString::to_string(&w).len() as u64;
    let s7 = t.split(' ').map(|w| alloc::string::String::from(w)).nth(1).unwrap().len() as u64;
    let s8 = t.split(' ').map(|w| w.to_string()).nth(1).unwrap().len() as u64;
    let cl = |w: &str| alloc::string::String::from(w);
    let p1 = cl("abc").len() as u64;
    let p2 = Some("abcd").map(|w| alloc::string::String::from(w)).unwrap().len() as u64;
    let p3 = callf(|w: &str| alloc::string::String::from(w)) as u64;
    let p4 = Some("ab").map(alloc::string::String::from).unwrap().len() as u64;
    let lt = "pear fig apple kiwi banana";
    let q1 = lt.find(' ').unwrap() as u64;
    let q2 = lt.rfind(' ').unwrap() as u64;
    let q3 = lt.split(' ').count() as u64;
    let q4 = lt.split(' ').next().unwrap().len() as u64;
    let mut al = Al([0; 32]);
    al.0[..lt.len()].copy_from_slice(lt.as_bytes());
    let ao = al.0.as_ptr().align_offset(8) as u64;
    let rx = u64::from_ne_bytes([b' '; 8]);
    let u0 = unsafe { *(al.0.as_ptr().add(ao as usize) as *const u64) };
    let cz = ((u0 ^ rx).wrapping_sub(u64::from_ne_bytes([1; 8])) & !(u0 ^ rx) & u64::from_ne_bytes([0x80; 8]) != 0) as u64;
    let r1 = (rx >> 56) as u64 % 64;
    let m1 = core::slice::memchr::memchr(b' ', lt.as_bytes()).unwrap() as u64;
    let m2 = core::slice::memchr::memchr(b' ', &lt.as_bytes()[..14]).unwrap() as u64;
    let y = u0 ^ rx;
    let c1 = (y.wrapping_sub(0x0101010101010101) & !y & 0x8080808080808080u64 != 0) as u64;
    let c2 = (y & 0x8080808080808080u64 == 0) as u64;
    let c3 = ((0x8080808080808080u64 >> 60) % 64) as u64;
    let c4 = ((y.wrapping_sub(0x0101010101010101) >> 32) % 64) as u64;
    let rr = rep8(b' ');
    let d1 = (rr == rx) as u64;
    let d2 = (rr % 61) as u64;
    let d3 = (rx % 61) as u64;
    let e1 = (rep8b(b' ') % 61) as u64;
    let e2 = (rep8c(b' ') % 61) as u64;
    let e3 = (rep4(0x2020) % 61) as u64;
    let e4 = rep8d(b' ');
    let r = [e1, e2, e3, e4, d1, d2, d3, c1, c2, c3, c4, m1, m2, ao, cz, r1, (u0 & 0xff) as u64 % 64, q1, q2, q3, q4, p1, p2, p3, p4, s6, s7, s8, a, b, c, d, e.get(), f.get(), h, i, j, k, l, m1, m2, m3, s1, s2, s3 % 10, s3 / 10, s4, s5 % 10, s5 / 10];
    let mut s = alloc::string::String::new();
    for x in r { s.push((b'0' + x as u8) as char); s.push(' '); }
    put(&s); put("\n");
    0
}

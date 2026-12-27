// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: string algorithms: KMP search over bytes, run-length encoding and
// decoding, a Caesar shift over chars, palindromes ignoring case and
// punctuation, splitn/rsplitn/split_terminator/matches/match_indices,
// trim_matches and trim_start_matches, String's retain, drain, insert_str,
// truncate, pop, remove, replacen, from_utf8 (both outcomes) and
// from_utf8_lossy, eq_ignore_ascii_case, cmp of strs, char::is_whitespace
// over Unicode spaces, to_digit/from_digit with radixes, i64::from_str_radix.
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

fn kmp(h: &[u8], n: &[u8]) -> Vec<usize> {
    let mut f = alloc::vec![0usize; n.len()];
    let mut k = 0;
    for i in 1..n.len() {
        while k > 0 && n[i] != n[k] { k = f[k - 1]; }
        if n[i] == n[k] { k += 1; }
        f[i] = k;
    }
    let (mut out, mut q) = (Vec::new(), 0);
    for (i, &c) in h.iter().enumerate() {
        while q > 0 && c != n[q] { q = f[q - 1]; }
        if c == n[q] { q += 1; }
        if q == n.len() { out.push(i + 1 - q); q = f[q - 1]; }
    }
    out
}
fn rle(s: &str) -> String {
    let mut out = String::new();
    let mut it = s.chars().peekable();
    while let Some(c) = it.next() {
        let mut n = 1;
        while it.peek() == Some(&c) { it.next(); n += 1; }
        if n > 1 { out += &n.to_string(); }
        out.push(c);
    }
    out
}
fn unrle(s: &str) -> String {
    let (mut out, mut n) = (String::new(), 0u32);
    for c in s.chars() {
        match c.to_digit(10) { Some(d) => n = n * 10 + d, None => { for _ in 0..n.max(1) { out.push(c); } n = 0; } }
    }
    out
}
fn caesar(s: &str, k: u8) -> String {
    s.chars().map(|c| match c {
        'a'..='z' => ((c as u8 - b'a' + k) % 26 + b'a') as char,
        'A'..='Z' => ((c as u8 - b'A' + k) % 26 + b'A') as char,
        _ => c,
    }).collect()
}
fn palin(s: &str) -> bool {
    let v: Vec<char> = s.chars().filter(|c| c.is_alphanumeric()).flat_map(|c| c.to_lowercase()).collect();
    v.iter().eq(v.iter().rev())
}

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    put(&format!("{:?} {:?}\n", kmp(b"abababcabababab", b"abab"), kmp(b"aaaa", b"b")));
    let r = rle("aaabccddddde");
    put(&format!("{} {} {}\n", r, unrle(&r), unrle("3x2yz") == "xxxyyz"));
    let c = caesar("Hello, World! xyz", 3 * argc as u8);
    put(&format!("{} {} {} {}\n", c, caesar(&c, 23), palin("A man, a plan, a canal: Panama"), palin("Ünü x")));
    let s = "k1=v1;k2=v2;;k3=v3;";
    let sn: Vec<&str> = s.splitn(3, ';').collect();
    let rn: Vec<&str> = s.rsplitn(2, '=').collect();
    let st: Vec<&str> = s.split_terminator(';').collect();
    let mi: Vec<(usize, &str)> = s.match_indices("=v").collect();
    put(&format!("{:?} {:?} {:?} {} {:?}\n", sn, rn, st, s.matches('k').count(), mi));
    put(&format!("[{}] [{}] [{}]\n", "xxhixx".trim_matches('x'), "0012300".trim_start_matches('0'), "  \u{3000}wide\u{a0} ".trim()));
    let mut t = String::from("Hello, wonderful world");
    t.retain(|c| c != 'o');
    let dr: String = t.drain(..5).collect();
    t.insert_str(0, ">>");
    t.truncate(12);
    let p = t.pop();
    let rm = t.remove(2);
    put(&format!("{} [{}] {:?} {} {}\n", dr, t, p, rm, "a-b-c-d".replacen('-', "+", 2)));
    let good = String::from_utf8(alloc::vec![0xe2, 0x82, 0xac, b'!']);
    let bad = String::from_utf8(alloc::vec![b'a', 0xff, b'b']);
    let lossy = String::from_utf8_lossy(&[b'o', b'k', 0xc3, b'x']);
    put(&format!("{:?} {} {}\n", good, bad.is_err(), lossy));
    put(&format!("{} {:?} {:?} {}\n", "HeLLo".eq_ignore_ascii_case("hello"), "apple".cmp("apricot"), "b".partial_cmp("B"), "Zeta" < "alpha"));
    let ws: Vec<bool> = [' ', '\t', '\u{2003}', '\u{3000}', 'x', '\u{85}'].iter().map(|c| c.is_whitespace()).collect();
    put(&format!("{:?} {:?} {:?} {:?}\n", ws, 'f'.to_digit(16), 'z'.to_digit(36), char::from_digit(11, 16)));
    put(&format!("{:?} {:?} {:?} {:?}\n", i64::from_str_radix("-ff", 16), u8::from_str_radix("101", 2), i32::from_str_radix("zz", 36), u8::from_str_radix("300", 10).is_err()));
    r.len() as i32
}

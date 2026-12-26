// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// core: slices and their iterators, adapters and folds, from core's THIR.
#![no_std]
#![no_main]

unsafe extern "C" {
    fn write(fd: i32, buf: *const u8, n: usize) -> isize;
    fn exit(status: i32) -> !;
}

#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    unsafe { exit(101) }
}

fn put(s: &[u8]) { unsafe { write(1, s.as_ptr(), s.len()); } }
fn num(mut n: u64) {
    // no indexing: a bounds check's panic message is a const in memory (q7)
    let mut b = [0u8; 20];
    let mut i = b.len();
    loop {
        i -= 1;
        if let Some(d) = b.get_mut(i) { *d = b'0' + (n % 10) as u8; }
        n /= 10;
        if n == 0 { break; }
    }
    if let Some(t) = b.get(i..) { put(t); }
}

#[unsafe(no_mangle)]
pub extern "C" fn main(_argc: i32, _argv: *const *const u8) -> i32 {
    let xs = [3u32, 1, 4, 1, 5, 9, 2, 6];
    let s: u32 = xs.iter().sum();
    let m = xs.iter().copied().max().unwrap_or(0);
    let p = xs.iter().position(|&x| x == 9).unwrap_or(99) as u64;
    let k = xs.iter().enumerate().filter(|(i, _)| i % 3 == 0).map(|(_, x)| *x).fold(0, |a, x| a * 10 + x) as u64;
    let evens = xs.iter().filter(|x| **x % 2 == 0).count() as u64;
    let dot: u32 = xs.iter().zip(xs.iter().rev()).map(|(a, b)| a * b).sum();
    let mut ys = [0u32; 8];
    for (y, x) in ys.iter_mut().zip(xs.iter()) { *y = *x * 2; }
    let first = xs.first().copied().unwrap_or(0) + ys.last().copied().unwrap_or(0);
    let w = xs.iter().zip(xs.iter().skip(1)).filter(|(a, b)| a < b).count() as u64;
    num(s as u64); put(b" "); num(m as u64); put(b" "); num(p); put(b" "); num(evens); put(b" ");
    num(dot as u64); put(b" "); num(first as u64); put(b" "); num(w); put(b" "); num(k); put(b"\n");
    (s + m) as i32
}

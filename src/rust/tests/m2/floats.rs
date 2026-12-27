// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: floats without std: str::parse::<f64> and ::<f32> (core's dec2flt:
// exponents, signs, inf, nan, errors), Newton's square root, exp and ln
// by series, pi by a series, casts between i64/u64/f32/f64 (rounding to
// nearest even, saturation), clamp, min/max with NaN, to_bits/from_bits,
// copysign, signum, abs, total_cmp sorts (% of floats and mul_add are
// libm's: not here), and a Kahan sum against a naive one.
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

fn sqrt(x: f64) -> f64 { if x <= 0.0 { return 0.0; } let mut g = x; for _ in 0..60 { g = 0.5 * (g + x / g); } g }
fn exp(x: f64) -> f64 { let (mut t, mut s) = (1.0, 1.0); for n in 1..40 { t *= x / n as f64; s += t; } s }
fn ln(x: f64) -> f64 { let y = (x - 1.0) / (x + 1.0); let (mut t, mut s) = (y, 0.0); for n in 0..200 { s += t / (2 * n + 1) as f64; t *= y * y; } 2.0 * s }
fn pi() -> f64 { (0..200000).map(|k| { let k = k as f64; (if (k as i64) % 2 == 0 { 4.0 } else { -4.0 }) / (2.0 * k + 1.0) }).sum() }

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let ins = ["3.25", "-0.5e3", "1e-5", "inf", "-NaN", "12abc", "", ".5", "6.02214076e23", "1e400", "4.9e-324", "+7"];
    let ps: Vec<String> = ins.iter().map(|s| match s.parse::<f64>() { Ok(v) => format!("{:?}", v), Err(_) => "err".to_string() }).collect();
    let pf: Vec<Option<f32>> = ["0.1", "3.4e38", "1e39", "-0"].iter().map(|s| s.parse::<f32>().ok()).collect();
    put(&format!("{}\n{:?}\n", ps.join(" "), pf));
    let k = argc as f64;
    put(&format!("{:.12} {:.12} {:.10} {:.10} {:.5}\n", sqrt(2.0 * k), sqrt(1e-6), exp(k), ln(10.0), pi()));
    let fl = [2.5f64, 3.5, -2.5, 1e19, -1e19, 1.5e10, f64::NAN, f64::INFINITY, -0.9];
    let asi: Vec<i64> = fl.iter().map(|&x| x as i64).collect();
    let asu: Vec<u64> = fl.iter().map(|&x| x as u64).collect();
    let asi8: Vec<i8> = fl.iter().map(|&x| x as i8).collect();
    put(&format!("{:?}\n{:?}\n{:?}\n", asi, asu, asi8));
    let big = [9007199254740993i64, -9007199254740993, i64::MAX, 16777217];
    let tf: Vec<String> = big.iter().map(|&x| format!("{} {}", x as f64, x as f32)).collect();
    put(&format!("{:?} {} {}\n", tf, u64::MAX as f64, (u64::MAX as f32) as u64));
    put(&format!("{} {} {:?} {:?} {:?}\n", 7.5f64.clamp(0.0, 5.0), (-1.0f32).clamp(-0.5, 0.5), f64::NAN.max(1.0), 2.0f64.min(f64::NAN), f64::NAN.clamp(0.0, 1.0)));
    let b = (0.1f64 * k).to_bits();
    put(&format!("{:#018x} {} {} {} {} {}\n", b, f64::from_bits(b + 1) - 0.1, 3.0f64.copysign(-0.0), (-0.0f64).signum(), (-7.25f32).abs(), f64::NAN.signum().is_nan()));
    let mut v = [3.0f64, -0.0, f64::NAN, 0.0, -f64::INFINITY, 1e-300, -1e-300];
    v.sort_by(f64::total_cmp);
    put(&format!("{:?}\n", v));
    let xs: Vec<f64> = (0..10000).map(|i| if i % 2 == 0 { 1e8 } else { 1e-8 * (i % 7) as f64 }).collect();
    let naive: f64 = xs.iter().sum();
    let (mut s, mut c) = (0.0f64, 0.0f64);
    for &x in &xs { let y = x - c; let t = s + y; c = (t - s) - y; s = t; }
    put(&format!("{} {} {}\n", naive, s, naive == s));
    (sqrt(100.0 * k) as i32) + ps.len() as i32
}

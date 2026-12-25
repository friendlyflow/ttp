// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
//
// M2: const generics and arrays: a Matrix<const R, const C> with mul and
// transpose, impl<const N: usize> for [T; N], array::map, from_fn, zip,
// arrays of arrays, sort of arrays of tuples; integer helpers: rem_euclid,
// div_euclid, abs_diff, isqrt, ilog2, ilog10, checked_div, pow overflow
// checks, u128 and i128 Display and Debug; f32 and f64 Debug (shortest
// round-trip), f32 arithmetic, to_bits/from_bits, total_cmp.
#![no_std]
#![no_main]

extern crate alloc;
use alloc::format;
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

#[derive(Debug, Clone, Copy, PartialEq)]
struct M<const R: usize, const C: usize>([[i64; C]; R]);
impl<const R: usize, const C: usize> M<R, C> {
    fn t(&self) -> M<C, R> { M(core::array::from_fn(|i| core::array::from_fn(|j| self.0[j][i]))) }
    fn mul<const K: usize>(&self, o: &M<C, K>) -> M<R, K> {
        let mut out = [[0i64; K]; R];
        for i in 0..R { for j in 0..K { for k in 0..C { out[i][j] += self.0[i][k] * o.0[k][j]; } } }
        M(out)
    }
    fn trace(&self) -> i64 where [(); R]: { (0..R.min(C)).map(|i| self.0[i][i]).sum() }
}

trait Total { fn total(&self) -> i64; }
impl<const N: usize> Total for [i32; N] { fn total(&self) -> i64 { self.iter().map(|&x| x as i64).sum::<i64>() * N as i64 } }

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let n = argc as i64;
    let a = M([[1, 2, 3], [4, 5, 6 * n]]);
    let b = a.t();
    let c = a.mul(&b);
    put(&format!("{:?} {:?} {} {}\n", b, c, c.trace(), a == M([[1, 2, 3], [4, 5, 6]])));
    let sq = [1, 2, 3, 4].map(|x: i32| x * x);
    let idx: [usize; 5] = core::array::from_fn(|i| i * 2);
    let z: Vec<(i32, usize)> = sq.iter().copied().zip(idx).collect();
    let mut tup = [(3, 'c'), (1, 'z'), (3, 'a'), (2, 'b')];
    tup.sort();
    put(&format!("{:?} {:?} {:?} {:?} {} {}\n", sq, idx, z, tup, sq.total(), [5i32; 3].total()));
    let r = [(-7i32).rem_euclid(3), (-7i32).div_euclid(3), 7i32.rem_euclid(-3), (-7i32) % 3, (-7i32) / 3];
    put(&format!("{:?} {} {} {} {} {}\n", r, 3u32.abs_diff(10), (-5i64).abs_diff(7), 99u64.isqrt(), 1000u32.ilog2(), 12345u64.ilog10()));
    put(&format!("{:?} {:?} {:?} {:?} {:?}\n", 7i32.checked_div(0), i32::MIN.checked_div(-1), 3u8.checked_pow(5), 2i64.checked_pow(62), 10u32.checked_next_power_of_two()));
    let big: u128 = 340282366920938463463374607431768211455 - n as u128;
    let neg: i128 = -170141183460469231731687303715884105728 + n as i128;
    put(&format!("{} {} {:?} {:x} {}\n", big, neg, big / 3, big >> 64, big.count_ones()));
    let fs = [0.1f64 + 0.2, 1.0 / 3.0, 1e21, 1e-7, 2.5e-308, -0.0, 100.0, 123456789.0];
    let gs = [0.1f32 + 0.2, 1.0 / 3.0, 16777217.0, 3.4e38, 1e-40];
    put(&format!("{:?}\n{:?}\n", fs, gs));
    let x = 1.5f32 * n as f32 + 0.25;
    let bits = x.to_bits();
    let mut ord = [2.0f64, f64::NAN, -1.0, f64::INFINITY, -0.0, 0.0];
    ord.sort_by(|a, b| a.total_cmp(b));
    put(&format!("{} {:#x} {} {:?} {}\n", x, bits, f32::from_bits(bits + 1) > x, ord, (x as f64) * 2.0 + 1.0));
    (c.trace() + sq.total() + r[0] as i64) as i32
}

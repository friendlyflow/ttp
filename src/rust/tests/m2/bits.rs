// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: bits and bytes: a BitSet over Vec<u64>, count_ones, trailing_zeros,
// leading_ones, swap_bytes, reverse_bits, to_be/le_bytes and from_*_bytes,
// wrapping_shl/shr, sign extension and truncation casts between all
// integer widths, u8 as char, char as u32, a CRC-32 table made at run
// time, FNV-1a, xorshift64*, bit tricks (x & -x, popcount by hand).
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

struct BitSet { w: Vec<u64> }
impl BitSet {
    fn new(n: usize) -> Self { BitSet { w: alloc::vec![0; (n + 63) / 64] } }
    fn set(&mut self, i: usize) { self.w[i / 64] |= 1 << (i % 64); }
    fn clear(&mut self, i: usize) { self.w[i / 64] &= !(1u64 << (i % 64)); }
    fn has(&self, i: usize) -> bool { self.w[i / 64] >> (i % 64) & 1 == 1 }
    fn count(&self) -> u32 { self.w.iter().map(|w| w.count_ones()).sum() }
    fn iter(&self) -> impl Iterator<Item = usize> + '_ {
        self.w.iter().enumerate().flat_map(|(k, &w)| {
            let mut x = w;
            core::iter::from_fn(move || if x == 0 { None } else { let t = x.trailing_zeros() as usize; x &= x - 1; Some(k * 64 + t) })
        })
    }
}

fn crc_table() -> [u32; 256] {
    let mut t = [0u32; 256];
    for i in 0..256 {
        let mut c = i as u32;
        for _ in 0..8 { c = if c & 1 != 0 { 0xEDB8_8320 ^ (c >> 1) } else { c >> 1 }; }
        t[i] = c;
    }
    t
}
fn crc32(t: &[u32; 256], d: &[u8]) -> u32 {
    !d.iter().fold(!0u32, |c, &b| t[((c ^ b as u32) & 0xff) as usize] ^ (c >> 8))
}
fn fnv1a(d: &[u8]) -> u64 { d.iter().fold(0xcbf2_9ce4_8422_2325u64, |h, &b| (h ^ b as u64).wrapping_mul(0x100_0000_01b3)) }
struct Rng(u64);
impl Rng { fn next(&mut self) -> u64 { let mut x = self.0; x ^= x >> 12; x ^= x << 25; x ^= x >> 27; self.0 = x; x.wrapping_mul(0x2545_F491_4F6C_DD1D) } }
fn pop(mut x: u32) -> u32 { let mut n = 0; while x != 0 { x &= x - 1; n += 1; } n }

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let mut bs = BitSet::new(200);
    for i in (0..200).step_by(7) { bs.set(i); }
    bs.clear(14); bs.set(199); bs.set(63); bs.set(64);
    let v: Vec<usize> = bs.iter().filter(|&i| i > 120).collect();
    put(&format!("{} {} {} {:?}\n", bs.count(), bs.has(21), bs.has(14), v));
    let x: u32 = 0x1234_5678 * argc as u32;
    put(&format!("{:#x} {:#x} {:#x} {} {} {} {}\n", x.swap_bytes(), x.reverse_bits(), x.rotate_left(12), x.leading_zeros(), x.trailing_zeros(), (!x).leading_ones(), pop(x)));
    let be = 0xA1B2_C3D4_E5F6_0718u64.to_be_bytes();
    let le = (-2i32).to_le_bytes();
    put(&format!("{:?} {:?} {:#x} {} {}\n", be, le, u32::from_be_bytes([be[0], be[1], be[2], be[3]]), i16::from_le_bytes([0xfe, 0xff]), u64::from_ne_bytes(be).to_be() == 0xA1B2_C3D4_E5F6_0718));
    let s = 33u32 * argc as u32;
    put(&format!("{} {} {} {}\n", 1u32.wrapping_shl(s), 0x8000_0000u32.wrapping_shr(s), (-16i32).wrapping_shr(s), 5u8.wrapping_shl(9)));
    let n: i64 = -1234567 * argc as i64;
    put(&format!("{} {} {} {} {} {} {}\n", n as i8, n as u8, n as i16, n as u16, n as i32, n as u32, n as u64));
    let b: u8 = 0xC8;
    put(&format!("{} {} {} {} {} {}\n", b as i8, b as i8 as i32, b as i8 as u32, b as i64, (b as i8) as i128, -(b as i8 as i128) as u128));
    let w: u16 = 0xFFFE;
    put(&format!("{} {} {} {}\n", w as i16 as i64, w as u64, (w as i16 >> 1) as u16, (w >> 1) as i16));
    put(&format!("{} {} {:?} {:?}\n", 65u8 as char, 'é' as u32, char::from_u32(0x1F600), char::from_u32(0xD800)));
    let t = crc_table();
    put(&format!("{:08x} {:08x} {:016x}\n", crc32(&t, b"The quick brown fox"), crc32(&t, b""), fnv1a(b"ff")));
    let mut r = Rng(0x9E37_79B9_7F4A_7C15 ^ argc as u64);
    let rs: Vec<u64> = (0..3).map(|_| r.next() % 1000).collect();
    let lo = |x: i32| x & x.wrapping_neg();
    put(&format!("{:?} {} {} {} {}\n", rs, lo(40), lo(-8), i32::MIN.wrapping_abs(), (i32::MIN as i64).abs()));
    (x >> 28) as i32
}

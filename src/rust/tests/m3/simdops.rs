// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: SIMD intrinsics as x86_64's core_arch uses them (memchr's and
// aho-corasick's SSE2): shifts by a splat, or/and/xor reductions, lane
// casts, saturating add and sub, unsigned and signed.
#![feature(core_intrinsics, repr_simd)]
#![allow(internal_features)]
use std::hint::black_box;
use std::intrinsics::simd::*;

#[repr(simd)]
#[derive(Clone, Copy)]
struct U8x16([u8; 16]);
#[repr(simd)]
#[derive(Clone, Copy)]
struct I8x16([i8; 16]);
#[repr(simd)]
#[derive(Clone, Copy)]
struct U16x8([u16; 8]);
#[repr(simd)]
#[derive(Clone, Copy)]
struct I16x8([i16; 8]);
#[repr(simd)]
#[derive(Clone, Copy)]
struct U32x8([u32; 8]);
#[repr(simd)]
#[derive(Clone, Copy)]
struct U64x2([u64; 2]);

macro_rules! arr {
    ($($t:ident $a:ty),*) => { $(impl $t { fn a(self) -> $a { unsafe { std::mem::transmute(self) } } })* };
}
arr!(U8x16 [u8; 16], I8x16 [i8; 16], U16x8 [u16; 8], I16x8 [i16; 8], U32x8 [u32; 8], U64x2 [u64; 2]);

fn main() {
    let a = black_box(U8x16([0, 1, 2, 3, 100, 200, 250, 255, 7, 8, 9, 10, 128, 129, 64, 32]));
    let b = black_box(U8x16([1, 1, 5, 1, 50, 100, 10, 255, 0, 9, 9, 20, 1, 200, 64, 33]));
    unsafe {
        let s: U8x16 = simd_saturating_sub(a, b);
        let t: U8x16 = simd_saturating_add(a, b);
        println!("subs_epu8 {:?}", s.a());
        println!("adds_epu8 {:?}", t.a());
        let ia = black_box(I8x16([0, 1, -2, 3, 100, -100, 120, -128, 7, -8, 9, 10, 127, -127, 64, -32]));
        let ib = black_box(I8x16([1, -1, 5, 1, 50, 100, -10, 1, 0, 9, -9, 20, -1, 2, 64, 33]));
        let is: I8x16 = simd_saturating_sub(ia, ib);
        let it: I8x16 = simd_saturating_add(ia, ib);
        println!("subs_epi8 {:?}", is.a());
        println!("adds_epi8 {:?}", it.a());
        let w = black_box(U16x8([1, 2, 0x8001, 0xffff, 300, 4096, 7, 0x1234]));
        let sh: U16x8 = simd_shr(w, U16x8([4; 8]));
        let sl: U16x8 = simd_shl(w, U16x8([3; 8]));
        println!("srli_epi16 {:?}", sh.a());
        println!("slli_epi16 {:?}", sl.a());
        let iw = black_box(I16x8([-1, 2, -32768, 32767, -300, 4096, -7, 0x1234]));
        let ish: I16x8 = simd_shr(iw, I16x8([2; 8]));
        println!("srai_epi16 {:?}", ish.a());
        let q = black_box(U64x2([0xdead_beef_0000_0001, 1 << 63]));
        let qs: U64x2 = simd_shr(q, U64x2([40; 2]));
        println!("srli_epi64 {:?}", qs.a());
        let wide: U32x8 = simd_cast(w);
        println!("cast u16 to u32 {:?}", wide.a());
        let narrow: U8x16 = simd_cast([1u16, 255, 256, 257, 0xffff, 0x1234, 0, 9].into_simd16());
        println!("cast u16 to u8 {:?}", narrow.a());
        println!("reduce_or {} {}", simd_reduce_or::<_, u8>(a), simd_reduce_or::<_, u8>(U8x16([0; 16])));
        println!("reduce_and {} {}", simd_reduce_and::<_, u8>(a), simd_reduce_and::<_, u8>(U8x16([255; 16])));
        println!("reduce_xor {}", simd_reduce_xor::<_, u8>(b));
    }
}

trait Into16 {
    fn into_simd16(self) -> U16x16;
}
#[repr(simd)]
#[derive(Clone, Copy)]
struct U16x16([u16; 16]);
impl Into16 for [u16; 8] {
    fn into_simd16(self) -> U16x16 {
        let mut o = [0u16; 16];
        o[..8].copy_from_slice(&self);
        o[8..].copy_from_slice(&self);
        U16x16(o)
    }
}

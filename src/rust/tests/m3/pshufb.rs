// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: the byte shuffle pshufb (core_arch's _mm_shuffle_epi8 and
// _mm256_shuffle_epi8, llvm's pshufb128 and pshufb: aho-corasick's teddy
// on x86_64), called directly (cpuid finds no SSSE3 or AVX2 in ff yet); on
// the other targets the same shuffle by hand, for the same output
fn table(seed: u8) -> [u8; 32] {
    std::array::from_fn(|i| seed.wrapping_mul(7).wrapping_add(i as u8 * 3))
}

fn idx() -> [u8; 32] {
    // high bit set (zero), the low nibble, bits 4-6 that pshufb ignores
    std::array::from_fn(|i| match i % 5 {
        0 => 0x80 | i as u8,
        1 => (31 - i) as u8,
        2 => 0x70 | (i as u8 & 15),
        3 => i as u8 & 15,
        _ => 0xff,
    })
}

fn by_hand(a: &[u8; 32], b: &[u8; 32], lanes: usize) -> [u8; 32] {
    let mut o = [0u8; 32];
    for i in 0..16 * lanes {
        o[i] = if b[i] & 0x80 != 0 { 0 } else { a[(i & !15) + (b[i] & 15) as usize] };
    }
    o
}

#[cfg(target_arch = "x86_64")]
mod x {
    use std::arch::x86_64::*;

    #[target_feature(enable = "ssse3")]
    pub fn shuf128(a: &[u8; 32], b: &[u8; 32]) -> [u8; 32] {
        let mut o = [0u8; 32];
        unsafe {
            let va = _mm_loadu_si128(a.as_ptr() as *const __m128i);
            let vb = _mm_loadu_si128(b.as_ptr() as *const __m128i);
            _mm_storeu_si128(o.as_mut_ptr() as *mut __m128i, _mm_shuffle_epi8(va, vb));
        }
        o
    }

    #[target_feature(enable = "avx2")]
    pub fn shuf256(a: &[u8; 32], b: &[u8; 32]) -> [u8; 32] {
        let mut o = [0u8; 32];
        unsafe {
            let va = _mm256_loadu_si256(a.as_ptr() as *const __m256i);
            let vb = _mm256_loadu_si256(b.as_ptr() as *const __m256i);
            _mm256_storeu_si256(o.as_mut_ptr() as *mut __m256i, _mm256_shuffle_epi8(va, vb));
        }
        o
    }
}

fn main() {
    let b = idx();
    for seed in [1u8, 99, 200] {
        let a = table(seed);
        #[cfg(target_arch = "x86_64")]
        let (s1, s2) = unsafe { (x::shuf128(&a, &b), x::shuf256(&a, &b)) };
        #[cfg(not(target_arch = "x86_64"))]
        let (s1, s2) = (by_hand(&a, &b, 1), by_hand(&a, &b, 2));
        println!("128 {:?}", &s1[..16]);
        println!("256 {:?}", s2);
        println!("hand {}", s1 == by_hand(&a, &b, 1) && s2 == by_hand(&a, &b, 2));
    }
}

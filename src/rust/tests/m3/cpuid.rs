// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: cpuid and xgetbv on x86_64 (core_arch's __cpuid, __cpuid_count and
// _xgetbv, std_detect's is_x86_feature_detected: memchr's and
// aho-corasick's choice of SSSE3 and AVX2): the vendor, the feature bits
// of leaves 1 and 7 (sub-leaf 0) and XCR0's SSE and AVX state, read only
// where OSXSAVE says xgetbv is there. Its expect is the CPU's the tests run
// on (qemu-x86_64's); the other targets print one line.
#[cfg(target_arch = "x86_64")]
fn main() {
    use std::arch::x86_64::{__cpuid, __cpuid_count, _xgetbv};
    let l0 = unsafe { __cpuid(0) };
    let mut v = Vec::new();
    for r in [l0.ebx, l0.edx, l0.ecx] {
        v.extend_from_slice(&r.to_le_bytes());
    }
    println!("vendor {}", String::from_utf8_lossy(&v));
    let max = l0.eax;
    let l1 = unsafe { __cpuid(1) };
    let bit = |r: u32, b: u32| (r >> b) & 1;
    println!("leaf 1: sse3 {} ssse3 {} sse4.1 {} sse4.2 {} osxsave {} avx {}", bit(l1.ecx, 0), bit(l1.ecx, 9), bit(l1.ecx, 19), bit(l1.ecx, 20), bit(l1.ecx, 27), bit(l1.ecx, 28));
    println!("leaf 1: sse {} sse2 {}", bit(l1.edx, 25), bit(l1.edx, 26));
    if max >= 7 {
        let l7 = unsafe { __cpuid_count(7, 0) };
        println!("leaf 7.0: bmi1 {} avx2 {} bmi2 {}", bit(l7.ebx, 3), bit(l7.ebx, 5), bit(l7.ebx, 8));
    } else {
        println!("leaf 7.0: none (max leaf {})", max);
    }
    if bit(l1.ecx, 27) == 1 {
        let x = unsafe { _xgetbv(0) };
        println!("xcr0: sse {} avx {}", (x >> 1) & 1, (x >> 2) & 1);
    } else {
        println!("xcr0: no osxsave");
    }
    println!(
        "detected: ssse3 {} sse4.2 {} avx {} avx2 {}",
        is_x86_feature_detected!("ssse3"),
        is_x86_feature_detected!("sse4.2"),
        is_x86_feature_detected!("avx"),
        is_x86_feature_detected!("avx2")
    );
}

#[cfg(not(target_arch = "x86_64"))]
fn main() {
    println!("no cpuid: not x86_64");
}

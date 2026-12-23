// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// core: Option and Result, their closures, from core's THIR store.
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

fn half(n: u32) -> Option<u32> { if n % 2 == 0 { Some(n / 2) } else { None } }
fn parse(c: u8) -> Result<u32, u8> { if c >= b'0' && c <= b'9' { Ok((c - b'0') as u32) } else { Err(c) } }

#[unsafe(no_mangle)]
pub extern "C" fn main(_argc: i32, _argv: *const *const u8) -> i32 {
    let a = half(10).map(|v| v + 1).unwrap_or(0);
    let b = half(7).unwrap_or(40);
    let c = half(12).and_then(half).filter(|v| *v > 1).is_some() as u32;
    let d = parse(b'7').unwrap_or(0) + parse(b'x').unwrap_or_else(|e| e as u32);
    let e = parse(b'3').ok().or(Some(9)).unwrap_or(1);
    unsafe { write(1, b"opt\n".as_ptr(), 4); }
    (a + b + c + d + e) as i32
}

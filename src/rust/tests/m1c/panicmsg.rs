// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// core::fmt from core's THIR: write! of numbers, strs and Debug, and a
// bounds check's panic, its message printed by the panic handler.
#![no_std]
#![no_main]

use core::fmt::Write;

unsafe extern "C" {
    fn write(fd: i32, buf: *const u8, n: usize) -> isize;
    fn exit(status: i32) -> !;
}

struct Out;

impl Write for Out {
    fn write_str(&mut self, s: &str) -> core::fmt::Result {
        unsafe { write(1, s.as_ptr(), s.len()); }
        Ok(())
    }
}

#[derive(Debug)]
struct Pt {
    x: i32,
    y: i32,
}

#[panic_handler]
fn panic(info: &core::panic::PanicInfo) -> ! {
    let _ = write!(Out, "panicked: {}\n", info.message());
    unsafe { exit(101) }
}

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let xs = [3u32, 1, 4, 1, 5, 9, 2, 6];
    let i = argc as usize + 3;
    let _ = write!(Out, "{} {} {:x} {:5}|{:<4}|{:08.3}\n", xs[i], -42i64, 48879u32, "ab", 7u8, 2u16);
    let _ = write!(Out, "{:?} {:?} {:?}\n", Pt { x: 1, y: -2 }, Some(3u8), "q\"t");
    let j = argc as usize + 20;
    let _ = write!(Out, "{}\n", xs[j]);
    0
}

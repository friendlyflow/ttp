// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: enums and their layouts: explicit discriminants and as casts,
// repr(u8) and repr(i32) enums, niches (size_of Option<&T>, Option<Box<T>>,
// Option<NonZeroU32>, Option<char>, Option<bool>, nested Options),
// mem::discriminant, transpose of Result<Option> and Option<Result>, a
// state machine of enums with data moved through self by value, matches
// over tuples of enums with ranges, guards and bindings.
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

use core::mem::{size_of, discriminant};
use core::num::NonZeroU32;

#[derive(Debug, Clone, Copy, PartialEq, PartialOrd)]
#[repr(u8)]
enum Op { Nop = 0, Push = 10, Pop, Jmp = 200, Halt }

#[derive(Debug, Clone, Copy)]
#[repr(i32)]
enum Sign { Neg = -1, Zero = 0, Pos = 1 }

#[derive(Debug)]
enum St { Idle, Run { left: u32, log: Vec<u32> }, Done(String), Fail(u8) }
impl St {
    fn step(self, k: u32) -> St {
        match self {
            St::Idle if k == 0 => St::Fail(1),
            St::Idle => St::Run { left: k, log: Vec::new() },
            St::Run { left: 0, log } => St::Done(format!("{:?}", log)),
            St::Run { left, mut log } => { log.push(left * k); St::Run { left: left - 1, log } }
            d @ (St::Done(_) | St::Fail(_)) => d,
        }
    }
}

fn op_of(b: u8) -> Option<Op> {
    Some(match b { 0 => Op::Nop, 10 => Op::Push, 11 => Op::Pop, 200 => Op::Jmp, 201 => Op::Halt, _ => return None })
}
fn sign(x: i64) -> Sign { if x < 0 { Sign::Neg } else if x == 0 { Sign::Zero } else { Sign::Pos } }
fn kind(p: (Option<i32>, Result<u8, char>)) -> &'static str {
    match p {
        (Some(i32::MIN..=-1), Ok(_)) => "neg ok",
        (Some(n @ 0..=9), Ok(b)) if n as u8 == b => "digit same",
        (Some(_), Ok(200..)) => "big",
        (None, Err('a'..='z')) => "none lower",
        (None, Err(c)) if c.is_ascii_digit() => "none digit",
        (_, Err(_)) => "err",
        _ => "other",
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    put(&format!("{} {} {} {} {}\n", Op::Pop as u8, Op::Halt as u8, Op::Jmp as u8 as i8, Sign::Neg as i32, sign(-5 * argc as i64) as i64));
    let ops: Vec<Option<Op>> = [0u8, 11, 12, 201].iter().map(|&b| op_of(b)).collect();
    put(&format!("{:?} {} {:?}\n", ops, Op::Push < Op::Jmp, [sign(0), sign(9)]));
    put(&format!("{} {} {} {} {} {} {} {}\n", size_of::<Option<&u64>>(), size_of::<Option<Box<u8>>>(), size_of::<Option<NonZeroU32>>(),
        size_of::<Option<char>>(), size_of::<Option<bool>>(), size_of::<Option<Option<bool>>>(), size_of::<Op>(), size_of::<Option<Op>>()));
    let nz: Vec<Option<NonZeroU32>> = [0u32, 7].iter().map(|&x| NonZeroU32::new(x * argc as u32)).collect();
    let oo: [Option<Option<bool>>; 3] = [None, Some(None), Some(Some(argc == 1))];
    let oc: Option<char> = char::from_u32(0x41 + argc as u32);
    put(&format!("{:?} {:?} {:?} {}\n", nz, oo, oc, nz[1].map_or(0, |n| n.get()) + 1));
    let d1 = discriminant(&St::Fail(3)) == discriminant(&St::Fail(9));
    let d2 = discriminant(&St::Idle) == discriminant(&St::Done(String::new()));
    let ro: Result<Option<i32>, u8> = Ok(Some(5));
    let or: Option<Result<i32, u8>> = Some(Err(4));
    put(&format!("{} {} {:?} {:?}\n", d1, d2, ro.transpose(), or.transpose()));
    let mut s = St::Idle;
    let mut trace = Vec::new();
    for k in [3u32, 2, 2, 2, 2, 9] {
        s = s.step(k);
        trace.push(match &s { St::Idle => 'i', St::Run { .. } => 'r', St::Done(_) => 'd', St::Fail(_) => 'f' });
    }
    put(&format!("{:?} {:?} {:?}\n", trace, s, St::Idle.step(0)));
    let cases = [(Some(-3), Ok(1)), (Some(4), Ok(4)), (Some(50), Ok(250)), (None, Err('q')), (None, Err('7')), (Some(1), Err('Z')), (Some(5), Ok(6))];
    let ks: Vec<&str> = cases.iter().map(|&c| kind(c)).collect();
    put(&format!("{:?}\n", ks));
    trace.len() as i32
}

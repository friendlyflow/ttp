// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M1: consts and statics held in memory (q7 c): typed allocations (texts,
// a table of structs, floats, function pointers, a &dyn), bytes ones (an
// enum with data), a static and a static mut, an alias into an array.
#![feature(no_core, lang_items, rustc_attrs, intrinsics, unboxed_closures, decl_macro, auto_traits)]
#![allow(internal_features, unused_features, dead_code, static_mut_refs)]
#![no_core]
#![no_main]
#[path = "../mini/core.rs"] mod mini;
use mini::*;

// arrays are Copy: their impl, here (mini has none)
impl<T: Copy, const N: usize> Copy for [T; N] {}

// statics are Sync: the language item, here
#[lang = "sync"] pub unsafe auto trait Sync {}

struct Unit { name: &'static str, factor: u32 }
const UNITS: &[Unit] = &[Unit { name: "kilo", factor: 1000 }, Unit { name: "mega", factor: 1_000_000 }];
enum Step { Add(u32), Neg }
const STEPS: [Step; 3] = [Step::Add(4), Step::Neg, Step::Add(30)];
static mut COUNTER: u32 = 5;
static TABLE: [u8; 300] = {
    let mut t = [0u8; 300];
    let mut i = 0;
    while i < 300 { t[i] = (i * 7) as u8; i += 1; }
    t
};
static PICK: &Unit = &UNITS[1];
struct Pt { x: f64, y: f32 }
impl Copy for Pt {}
impl Copy for f64 {}
impl Copy for f32 {}
impl Neg for f32 { type Output = f32; fn neg(self) -> f32 { -self } }
const P: Pt = Pt { x: 1.5, y: -2.25 };
const HALF: f64 = 0.5;
fn dbl(n: u32) -> u32 { n * 2 }
fn inc(n: u32) -> u32 { n + 1 }
const OPS: [fn(u32) -> u32; 2] = [dbl, inc];
enum Maybe<'a> { Yes(&'a u32), No }
const SOME: Maybe<'static> = Maybe::Yes(&7);
trait Speak { fn n(&self) -> u32; }
struct Dog(u32);
impl Speak for Dog { fn n(&self) -> u32 { self.0 * 3 } }
const D: &dyn Speak = &Dog(9);
const LONG: &str = "abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmn";
const BYTES: &[u8] = b"a\0b";

fn line(s: &str, n: u64) { print(s); print(" "); print_u64(n); print("\n"); }

fn run(steps: &[Step; 3], mut v: i64) -> i64 {
    let mut i = 0;
    while i < 3 {
        match steps[i] {
            Step::Add(k) => v = v + k as i64,
            Step::Neg => v = 0 - v,
        }
        i += 1;
    }
    v
}

#[unsafe(no_mangle)]
pub extern "C" fn main(_argc: i32, _argv: *const *const u8) -> i32 {
    print(UNITS[0].name); print(" "); print_u64(UNITS[0].factor as u64); print("\n");
    print(UNITS[1].name); print(" "); print_u64(UNITS[1].factor as u64); print("\n");
    let s = STEPS;
    print_i64(run(&s, 10)); print("\n");
    print_i64(run(&STEPS, 1)); print("\n");
    unsafe { COUNTER += 1; }
    line("counter", unsafe { COUNTER } as u64);
    line("table", TABLE[299] as u64 + TABLE[1] as u64);
    print(PICK.name); print("\n");
    let p = P;
    let h = HALF;
    line("pt x", unsafe { *(&p.x as *const f64 as *const u64) });
    line("pt y", unsafe { *(&p.y as *const f32 as *const u32) } as u64);
    line("half", unsafe { *(&h as *const f64 as *const u64) });
    line("ops", (OPS[0](5) + OPS[1](5)) as u64);
    match SOME { Maybe::Yes(r) => line("some", *r as u64), Maybe::No => line("none", 0) }
    line("dyn", D.n() as u64);
    line("long", len(LONG) as u64);
    line("bytes", BYTES[0] as u64 + BYTES[1] as u64 + BYTES[2] as u64);
    unsafe { COUNTER as i32 }
}

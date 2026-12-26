// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
//
// M2: numbers, operators and errors: Add/Mul/Neg/Index/AddAssign on a user
// type, From/Into and TryFrom, ? over Result with a custom error and
// Option's combinators, slice patterns, labeled breaks, while let, u128 and
// i128, checked/wrapping/saturating/overflowing ops, float casts (saturating
// and NaN), leading_zeros/pow/rotate, impl Trait and closures that return
// closures, generic structs with bounds, PhantomData.
#![no_std]
#![no_main]

extern crate alloc;
use alloc::format;
use alloc::boxed::Box;
use alloc::string::String;
use alloc::vec::Vec;
use core::alloc::{GlobalAlloc, Layout};
use core::convert::TryFrom;
use core::marker::PhantomData;
use core::ops::{Add, AddAssign, Index, Mul, Neg};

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
struct V2 { x: i64, y: i64 }
impl Add for V2 { type Output = V2; fn add(self, o: V2) -> V2 { V2 { x: self.x + o.x, y: self.y + o.y } } }
impl Mul<i64> for V2 { type Output = V2; fn mul(self, k: i64) -> V2 { V2 { x: self.x * k, y: self.y * k } } }
impl Neg for V2 { type Output = V2; fn neg(self) -> V2 { V2 { x: -self.x, y: -self.y } } }
impl AddAssign for V2 { fn add_assign(&mut self, o: V2) { self.x += o.x; self.y += o.y; } }

struct Poly(Vec<i32>);
impl Index<usize> for Poly { type Output = i32; fn index(&self, i: usize) -> &i32 { &self.0[i] } }

#[derive(Debug)]
struct Even(u32);
impl TryFrom<u32> for Even {
    type Error = String;
    fn try_from(v: u32) -> Result<Even, String> { if v % 2 == 0 { Ok(Even(v)) } else { Err(format!("{} is odd", v)) } }
}
struct Celsius(f64);
impl From<i32> for Celsius { fn from(v: i32) -> Celsius { Celsius(v as f64 * 1.5) } }

#[derive(Debug)]
enum E { Parse(String), Range(i64), Empty }
fn parse_one(s: &str) -> Result<i64, E> {
    let v: i64 = s.trim().parse().map_err(|_| E::Parse(String::from(s)))?;
    if !(0..=1000).contains(&v) { return Err(E::Range(v)); }
    Ok(v)
}
fn sum_all(s: &str) -> Result<i64, E> {
    if s.is_empty() { return Err(E::Empty); }
    let mut t = 0;
    for p in s.split(',') { t += parse_one(p)?; }
    Ok(t)
}
fn first_even(v: &[u32]) -> Option<u32> {
    let x = v.iter().copied().find(|x| x % 2 == 0)?;
    Some(x * 3)
}

fn shape(v: &[i32]) -> String {
    match v {
        [] => String::from("none"),
        [a] => format!("one {}", a),
        [a, b] => format!("two {} {}", a, b),
        [first, .., last] if first == last => format!("ring {}", first),
        [first, rest @ ..] => format!("first {} then {}", first, rest.len()),
    }
}

fn adder(k: i32) -> impl Fn(i32) -> i32 { move |x| x + k }
fn twice(f: impl Fn(i32) -> i32) -> impl Fn(i32) -> i32 { move |x| f(f(x)) }
fn compose(f: Box<dyn Fn(i32) -> i32>, g: Box<dyn Fn(i32) -> i32>) -> Box<dyn Fn(i32) -> i32> { Box::new(move |x| g(f(x))) }

struct Meters<T> { v: f64, _u: PhantomData<T> }
struct Km;
impl<T> Meters<T> { fn new(v: f64) -> Self { Meters { v, _u: PhantomData } } }

struct Stack<T: Copy + Add<Output = T> + Default> { items: Vec<T> }
impl<T: Copy + Add<Output = T> + Default> Stack<T> {
    fn total(&self) -> T { self.items.iter().fold(T::default(), |a, b| a + *b) }
}

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let n = argc as i64; // 1
    let mut a = V2 { x: 3 * n, y: -4 };
    let b = V2 { x: 1, y: 2 } * 5;
    a += -b;
    put(&format!("{:?} {:?} {}\n", a, a + b, a == V2 { x: -2, y: -14 }));
    let p = Poly(alloc::vec![4, 5, 6]);
    put(&format!("{} {}\n", p[0] + p[2], Celsius::from(7).0));
    let e: Vec<String> = [4u32, 7].iter().map(|v| match Even::try_from(*v) { Ok(e) => format!("{:?}", e), Err(s) => s }).collect();
    let i: i64 = 300i32.into();
    let u8s: Result<u8, _> = u8::try_from(300i32);
    put(&format!("{:?} {} {}\n", e, i, u8s.is_err()));
    put(&format!("{:?} {:?} {:?} {:?}\n", sum_all("1, 2,3"), sum_all("1,x"), sum_all("5,2000"), sum_all("")));
    put(&format!("{:?} {:?}\n", first_even(&[1, 3, 8, 10]), first_even(&[1, 3])));
    let o: Option<i32> = Some(4);
    let r: Result<i32, &str> = o.filter(|x| *x > 2).map(|x| x * 2).ok_or("none");
    let z: Option<i32> = None;
    put(&format!("{:?} {} {:?} {}\n", r, z.unwrap_or_else(|| -1), o.and_then(|x| if x > 5 { Some(x) } else { None }), o.map_or(0, |x| x + 1)));
    put(&format!("{} | {} | {} | {} | {}\n", shape(&[]), shape(&[7]), shape(&[1, 2]), shape(&[3, 9, 3]), shape(&[1, 2, 3, 4])));
    let mut found = (0, 0);
    'outer: for i in 1..10 {
        for j in 1..10 {
            if i * j == 42 { found = (i, j); break 'outer; }
            if j > i { continue 'outer; }
        }
    }
    let mut st = alloc::vec![1, 2, 3];
    let mut popped = 0;
    while let Some(t) = st.pop() { popped = popped * 10 + t; }
    let lv = 'blk: { if n > 0 { break 'blk 11; } 22 };
    put(&format!("{:?} {} {}\n", found, popped, lv));
    let big: u128 = (u64::MAX as u128) * 3 + n as u128;
    let neg: i128 = -(big as i128) / 7;
    put(&format!("{} {} {:x} {}\n", big, neg, big, big % 1_000_000_007));
    let m = 250u8;
    put(&format!("{:?} {:?} {} {} {:?} {}\n", m.checked_add(10), m.checked_sub(10), m.wrapping_add(10), m.saturating_add(10), m.overflowing_add(10), (-128i8).wrapping_neg()));
    let fl = [1e20f64, -1e20, f64::NAN, 3.99, -3.99];
    let ci: Vec<i32> = fl.iter().map(|f| *f as i32).collect();
    let cu: Vec<u8> = fl.iter().map(|f| *f as u8).collect();
    put(&format!("{:?} {:?} {}\n", ci, cu, (2.5f32 as f64 * n as f64)));
    let w = 0x00f0u32 + n as u32;
    put(&format!("{} {} {} {} {} {:#x}\n", w.leading_zeros(), w.trailing_zeros(), w.count_ones(), 3u64.pow(20), (n as i32).pow(5) - 2i32.pow(10), w.rotate_left(28)));
    let f = twice(adder(5));
    let g = compose(Box::new(adder(1)), Box::new(move |x| x * 3));
    put(&format!("{} {}\n", f(n as i32), g(n as i32)));
    let d: Meters<Km> = Meters::new(2.5);
    let s = Stack { items: alloc::vec![1.5f64, 2.25, n as f64] };
    let si = Stack { items: alloc::vec![7u16, 8, 9] };
    put(&format!("{} {} {} {}\n", d.v * 2.0, s.total(), si.total(), core::mem::size_of::<Meters<Km>>()));
    (a.y + p[1] as i64 + i / 100) as i32 + 20
}

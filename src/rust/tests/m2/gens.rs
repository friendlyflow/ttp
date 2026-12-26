// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: generic code: blanket impls over a Display bound, generic methods
// and where clauses, an Add impl generic over T: Add<Output = T>, static
// trait methods (T::make()), associated consts per type, PhantomData ids,
// IntoIterator generic functions, generic enums with methods, dyn and
// generic dispatch of the same trait side by side.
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

use core::fmt::{self, Display};
use core::marker::PhantomData;
use core::ops::Add;

trait Shout { fn shout(&self) -> String; }
impl<T: Display + ?Sized> Shout for T {
    fn shout(&self) -> String { format!("{}!", self).to_uppercase() }
}

#[derive(Debug, Clone, Copy, PartialEq)]
struct V2<T> { x: T, y: T }
impl<T: Add<Output = T>> Add for V2<T> {
    type Output = V2<T>;
    fn add(self, o: V2<T>) -> V2<T> { V2 { x: self.x + o.x, y: self.y + o.y } }
}
impl<T: Display> Display for V2<T> {
    fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result { write!(f, "<{}, {}>", self.x, self.y) }
}

trait Shape { const SIDES: u32; fn make(k: u32) -> Self; fn area(&self) -> u64; fn name(&self) -> &'static str { "shape" } }
struct Sq(u32);
struct Tri(u32, u32);
impl Shape for Sq { const SIDES: u32 = 4; fn make(k: u32) -> Self { Sq(k) } fn area(&self) -> u64 { (self.0 * self.0) as u64 } fn name(&self) -> &'static str { "sq" } }
impl Shape for Tri { const SIDES: u32 = 3; fn make(k: u32) -> Self { Tri(k, k + 1) } fn area(&self) -> u64 { (self.0 * self.1 / 2) as u64 } }

fn build<S: Shape>(ks: &[u32]) -> (u32, u64, &'static str) {
    let v: Vec<S> = ks.iter().map(|&k| S::make(k)).collect();
    (S::SIDES * v.len() as u32, v.iter().map(|s| s.area()).sum(), v[0].name())
}

struct Id<T> { n: u32, _t: PhantomData<T> }
impl<T> Id<T> { fn new(n: u32) -> Self { Id { n, _t: PhantomData } } }
impl<T> Clone for Id<T> { fn clone(&self) -> Self { Id::new(self.n) } }
struct User; struct Order;
fn owner_of(o: &Id<Order>, table: &[(u32, u32)]) -> Option<Id<User>> {
    table.iter().find(|(a, _)| *a == o.n).map(|&(_, u)| Id::new(u))
}

fn total<I>(it: I) -> i64 where I: IntoIterator, I::Item: Into<i64> {
    it.into_iter().map(|x| x.into()).sum()
}
fn largest<T: PartialOrd + Copy>(xs: &[T]) -> Option<T> {
    let mut it = xs.iter();
    let mut m = *it.next()?;
    for &x in it { if x > m { m = x; } }
    Some(m)
}

#[derive(Debug)]
enum Tree<T> { Leaf(T), Node(Box<Tree<T>>, Box<Tree<T>>) }
impl<T: Copy + Add<Output = T>> Tree<T> {
    fn sum(&self) -> T { match self { Tree::Leaf(v) => *v, Tree::Node(a, b) => a.sum() + b.sum() } }
    fn depth(&self) -> usize { match self { Tree::Leaf(_) => 1, Tree::Node(a, b) => 1 + a.depth().max(b.depth()) } }
    fn map<U, F: Fn(T) -> U + Copy>(&self, f: F) -> Tree<U> {
        match self { Tree::Leaf(v) => Tree::Leaf(f(*v)), Tree::Node(a, b) => Tree::Node(Box::new(a.map(f)), Box::new(b.map(f))) }
    }
}

fn areas_dyn(v: &[&dyn Area]) -> u64 { v.iter().map(|s| s.a()).sum() }
fn areas_gen<A: Area>(v: &[A]) -> u64 { v.iter().map(Area::a).sum() }
trait Area { fn a(&self) -> u64; }
impl Area for Sq { fn a(&self) -> u64 { self.area() } }
impl Area for Tri { fn a(&self) -> u64 { self.area() * 10 } }

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    put(&format!("{} {} {}\n", "hey".shout(), 42.shout(), V2 { x: 1.5, y: -2.0 }.shout()));
    let a = V2 { x: 3, y: 4 } + V2 { x: argc * 10, y: -1 };
    let b = V2 { x: 0.25f64, y: 1.0 } + V2 { x: 0.5, y: 2.5 };
    put(&format!("{} {:?} {} {}\n", a, a, b, a == V2 { x: 13, y: 3 }));
    let (s1, a1, n1) = build::<Sq>(&[2, 3, 5]);
    let (s2, a2, n2) = build::<Tri>(&[4, 6]);
    put(&format!("{} {} {} {} {} {}\n", s1, a1, n1, s2, a2, n2));
    let o = Id::<Order>::new(7);
    let t = [(5, 50), (7, 70), (9, 90)];
    let u = owner_of(&o.clone(), &t).map(|u| u.n);
    put(&format!("{:?} {:?}\n", u, owner_of(&Id::new(8), &t).map(|u| u.n)));
    put(&format!("{} {} {}\n", total([1u8, 2, 3]), total(alloc::vec![-5i32, 10]), total(Some(7u16))));
    put(&format!("{:?} {:?} {:?} {:?}\n", largest(&[3, 9, 2]), largest(&[1.5, -0.5]), largest::<char>(&[]), largest(&['q', 'z', 'a'])));
    let tr = Tree::Node(Box::new(Tree::Leaf(3)), Box::new(Tree::Node(Box::new(Tree::Leaf(4)), Box::new(Tree::Leaf(argc * 5)))));
    let tf = tr.map(|v| v as f64 * 0.5);
    put(&format!("{} {} {} {:?}\n", tr.sum(), tr.depth(), tf.sum(), tf));
    let d: [&dyn Area; 3] = [&Sq(3), &Tri(2, 5), &Sq(1)];
    put(&format!("{} {}\n", areas_dyn(&d), areas_gen(&[Tri(3, 4), Tri(1, 1)])));
    a.x
}

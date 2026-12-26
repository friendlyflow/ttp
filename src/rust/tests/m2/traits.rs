// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: traits further: supertraits whose default methods call required
// ones, a trait with a generic method called on a concrete type and on
// a generic, Box<dyn Iterator> chains built at run time, PartialEq
// between trait objects through Any, operator traits on references
// (&a + &b) and with a different right side (Mul<f64>), Sum and Product
// impls for a user type, FromIterator and Extend of our own, Iterator
// with a default overridden (count), Deref to an inner Vec, AsRef<str>
// and Borrow in generic functions, ToString through Display.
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

use core::any::Any;
use core::fmt;
use core::iter::{FromIterator, Product, Sum};
use core::ops::{Add, Deref, Mul};

trait Named { fn name(&self) -> String; }
trait Greeter: Named { fn hello(&self) -> String { format!("hello {}", self.name()) } fn loud(&self) -> String { self.hello().to_uppercase() } }
struct En; struct Nl(&'static str);
impl Named for En { fn name(&self) -> String { "en".into() } }
impl Greeter for En {}
impl Named for Nl { fn name(&self) -> String { self.0.into() } }
impl Greeter for Nl { fn hello(&self) -> String { format!("hallo {}", self.name()) } }

trait Visit { fn each<F: FnMut(u32)>(&self, f: F); fn total(&self) -> u32 { let mut t = 0; self.each(|x| t += x); t } }
struct Seq(u32);
impl Visit for Seq { fn each<F: FnMut(u32)>(&self, mut f: F) { for i in 1..=self.0 { f(i) } } }
fn biggest<V: Visit>(v: &V) -> u32 { let mut m = 0; v.each(|x| m = m.max(x * x % 7)); m }

fn pipeline(steps: &[&str]) -> Box<dyn Iterator<Item = i64>> {
    let mut it: Box<dyn Iterator<Item = i64>> = Box::new(1..=20);
    for s in steps {
        it = match *s {
            "even" => Box::new(it.filter(|x| x % 2 == 0)),
            "sq" => Box::new(it.map(|x| x * x)),
            "rev" => { let v: Vec<i64> = it.collect(); Box::new(v.into_iter().rev()) }
            "top3" => Box::new(it.take(3)),
            _ => it,
        };
    }
    it
}

trait Shape: Any { fn area(&self) -> f64; fn as_any(&self) -> &dyn Any; fn same(&self, o: &dyn Shape) -> bool; }
#[derive(PartialEq)] struct Sq(f64);
#[derive(PartialEq)] struct Ci(f64);
impl Shape for Sq { fn area(&self) -> f64 { self.0 * self.0 } fn as_any(&self) -> &dyn Any { self } fn same(&self, o: &dyn Shape) -> bool { o.as_any().downcast_ref::<Sq>() == Some(self) } }
impl Shape for Ci { fn area(&self) -> f64 { 3.0 * self.0 * self.0 } fn as_any(&self) -> &dyn Any { self } fn same(&self, o: &dyn Shape) -> bool { o.as_any().downcast_ref::<Ci>() == Some(self) } }

#[derive(Debug, Clone, Copy, PartialEq)]
struct M(i64);
impl Add for &M { type Output = M; fn add(self, o: &M) -> M { M(self.0 + o.0) } }
impl Mul<f64> for M { type Output = f64; fn mul(self, k: f64) -> f64 { self.0 as f64 * k } }
impl Sum for M { fn sum<I: Iterator<Item = M>>(it: I) -> M { M(it.map(|m| m.0).sum()) } }
impl<'a> Product<&'a M> for M { fn product<I: Iterator<Item = &'a M>>(it: I) -> M { M(it.map(|m| m.0).product()) } }
impl fmt::Display for M { fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result { write!(f, "M{}", self.0) } }

#[derive(Debug, Default)]
struct Bag(Vec<char>);
impl FromIterator<char> for Bag { fn from_iter<I: IntoIterator<Item = char>>(it: I) -> Self { let mut v: Vec<char> = it.into_iter().collect(); v.sort(); Bag(v) } }
impl Extend<char> for Bag { fn extend<I: IntoIterator<Item = char>>(&mut self, it: I) { for c in it { if !self.0.contains(&c) { self.0.push(c); } } } }
impl Deref for Bag { type Target = Vec<char>; fn deref(&self) -> &Vec<char> { &self.0 } }

struct Ten(u8);
impl Iterator for Ten { type Item = u8; fn next(&mut self) -> Option<u8> { if self.0 < 10 { self.0 += 1; Some(self.0) } else { None } } fn count(self) -> usize { 10 - self.0 as usize } }

fn shout<S: AsRef<str>>(s: S) -> usize { s.as_ref().len() }
fn find<K: core::borrow::Borrow<str>>(ks: &[K], k: &str) -> bool { ks.iter().any(|x| x.borrow() == k) }

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let gs: Vec<Box<dyn Greeter>> = alloc::vec![Box::new(En), Box::new(Nl("wereld"))];
    let hs: Vec<String> = gs.iter().map(|g| format!("{}/{}", g.hello(), g.loud())).collect();
    put(&format!("{:?}\n", hs));
    let s = Seq(5 + argc as u32);
    put(&format!("{} {}\n", s.total(), biggest(&s)));
    let ps: Vec<Vec<i64>> = [&["even", "sq"][..], &["sq", "rev", "top3"], &["rev", "even", "top3", "sq"], &[]].iter().map(|st| pipeline(st).collect()).collect();
    put(&format!("{:?} {:?} {:?} {}\n", ps[0], ps[1], ps[2], ps[3].len()));
    let sh: [&dyn Shape; 4] = [&Sq(2.0), &Ci(1.0), &Sq(2.0), &Sq(3.0)];
    put(&format!("{} {} {} {} {}\n", sh[0].same(sh[2]), sh[0].same(sh[1]), sh[0].same(sh[3]), sh[1].same(sh[1]), sh.iter().map(|s| s.area()).sum::<f64>()));
    let a = M(4); let b = M(-9 * argc as i64);
    let ms = [M(1), M(2), M(3), M(4)];
    let sm: M = ms.iter().copied().sum();
    let pr: M = ms.iter().product();
    put(&format!("{:?} {} {} {} {} {}\n", &a + &b, a * 0.5, sm, pr, a.to_string(), [a, b].iter().map(|m| m.to_string()).collect::<Vec<_>>().join("|")));
    let mut bag: Bag = "hello".chars().collect();
    bag.extend("world".chars());
    put(&format!("{:?} {} {:?}\n", bag, bag.len(), bag.first()));
    put(&format!("{} {} {}\n", Ten(3).count(), Ten(3).map(|x| x as u32).sum::<u32>(), Ten(0).filter(|x| x % 3 == 0).count()));
    let owned: Vec<String> = alloc::vec!["ab".into(), "cd".into()];
    put(&format!("{} {} {} {}\n", shout("four"), shout(String::from("sixsix")), find(&owned, "cd"), find(&["x", "y"], "z")));
    sm.0 as i32
}

// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: big arguments (past 16 bytes, which a Rust call passes by address):
// moved, copied, dropped (counted) and changed by the callee, through each
// kind of call: a function, a fn pointer, a generic instance, a method by
// value, a dyn method, closures (Fn, FnMut, FnOnce, a Box<dyn FnOnce>),
// a constructor as a function, an array, a tuple, an enum, 4 KB, and an
// extern "C" function, which takes its struct by value.
use std::sync::atomic::{AtomicUsize, Ordering::SeqCst};

static DROPS: AtomicUsize = AtomicUsize::new(0);

struct D(u32);

impl Drop for D {
    fn drop(&mut self) {
        DROPS.fetch_add(1, SeqCst);
        println!("  drop D{}", self.0);
    }
}

struct Big {
    a: [u64; 6],
    d: D,
}

#[derive(Clone, Copy)]
struct Cp {
    a: [u64; 8],
}

#[derive(Clone, Copy)]
struct Huge {
    a: [u64; 512],
}

#[repr(C)]
#[derive(Clone, Copy)]
struct CBig {
    a: u64,
    b: u64,
    c: u64,
    d: u64,
}

fn big(n: u32) -> Big {
    Big { a: [n as u64, 2, 3, 4, 5, 6], d: D(n) }
}

fn sum(b: &Big) -> u64 {
    b.a.iter().sum()
}

// moved in, changed, dropped at the end
fn take(mut b: Big) -> u64 {
    b.a[0] += 100;
    sum(&b)
}

// moved in, moved out again
fn pass(mut b: Big) -> Big {
    b.a[1] = 20;
    b
}

// copied in, changed: the caller's stays
fn change(mut c: Cp) -> u64 {
    c.a[0] = 1000;
    c.a.iter().sum()
}

// the same place twice: the callee's change of one is not the other's
fn two(mut x: Cp, y: Cp) -> u64 {
    x.a[1] = 500;
    x.a[1] + y.a[1]
}

fn huge(mut h: Huge) -> u64 {
    h.a[511] += 1;
    h.a[0] + h.a[511]
}

fn arr(mut a: [u32; 8]) -> u32 {
    a[7] = 70;
    a.iter().sum()
}

fn tup(t: (u64, u64, u64, u64)) -> u64 {
    t.0 + t.3
}

fn opt(o: Option<Big>) -> u64 {
    match o {
        Some(b) => take(b),
        None => 0,
    }
}

fn generic<T>(x: T, f: impl Fn(&T) -> u64) -> u64 {
    f(&x)
}

impl Big {
    fn by_value(mut self, k: u64) -> u64 {
        self.a[2] = k;
        sum(&self)
    }
}

trait Eat {
    fn eat(&self, b: Big) -> u64;
}

struct Eater(u64);

impl Eat for Eater {
    fn eat(&self, mut b: Big) -> u64 {
        b.a[3] = self.0;
        sum(&b)
    }
}

struct Wrap(Big);

extern "C" fn cfun(mut c: CBig) -> u64 {
    c.a += 1;
    c.a + c.b + c.c + c.d
}

fn drops() -> usize {
    DROPS.load(SeqCst)
}

fn main() {
    println!("function");
    let b = big(1);
    println!("take {}", take(b));
    println!("drops {}", drops());
    let b2 = pass(big(2));
    println!("pass {} {}", b2.a[1], sum(&b2));
    drop(b2);
    println!("drops {}", drops());

    println!("copies");
    let c = Cp { a: [1, 2, 3, 4, 5, 6, 7, 8] };
    println!("change {} kept {}", change(c), c.a[0]);
    println!("two {} kept {}", two(c, c), c.a[1]);

    println!("fn pointer");
    let f: fn(Big) -> u64 = take;
    println!("ptr {}", f(big(3)));
    let g: fn(Cp) -> u64 = change;
    println!("ptr copy {} kept {}", g(c), c.a[0]);

    println!("generic");
    println!("generic {}", generic(big(4), |b| sum(b)));
    println!("generic copy {}", generic(c, |c| c.a[7]));

    println!("method");
    println!("by value {}", big(5).by_value(9));
    let e: &dyn Eat = &Eater(40);
    println!("dyn {}", e.eat(big(6)));

    println!("closures");
    let k = 7;
    let cl = |mut b: Big, c: Cp| {
        b.a[5] = k;
        sum(&b) + c.a[2]
    };
    println!("Fn {}", cl(big(7), c));
    let mut total = 0;
    let mut clm = |b: Big| total += sum(&b);
    clm(big(8));
    clm(big(9));
    println!("FnMut {}", total);
    let owned = big(10);
    let once = move |extra: Cp| sum(&owned) + extra.a[0];
    println!("FnOnce {}", once(c));
    println!("drops {}", drops());
    let boxed: Box<dyn FnOnce(Big) -> u64> = Box::new(move |b: Big| take(b) + c.a[3]);
    println!("Box dyn FnOnce {}", boxed(big(11)));
    let carried = big(12);
    let boxed2: Box<dyn FnOnce(Cp) -> u64> = Box::new(move |x: Cp| sum(&carried) + x.a[4]);
    println!("Box dyn FnOnce owning {}", boxed2(c));
    println!("drops {}", drops());

    println!("constructor");
    let ws: Vec<Wrap> = vec![big(13), big(14)].into_iter().map(Wrap).collect();
    println!("wraps {} {}", ws.len(), sum(&ws[1].0));
    drop(ws);
    println!("drops {}", drops());

    println!("others");
    let a = [1u32, 2, 3, 4, 5, 6, 7, 8];
    println!("arr {} kept {}", arr(a), a[7]);
    println!("tup {}", tup((1, 2, 3, 4)));
    println!("opt {} {}", opt(Some(big(15))), opt(None));
    let mut h = Huge { a: [0; 512] };
    h.a[0] = 3;
    h.a[511] = 4;
    println!("huge {} kept {}", huge(h), h.a[511]);
    let hp: fn(Huge) -> u64 = huge;
    println!("huge ptr {}", hp(Huge { a: [1; 512] }));

    println!("extern C");
    let cb = CBig { a: 1, b: 2, c: 3, d: 4 };
    println!("cfun {} kept {}", cfun(cb), cb.a);
    let cp: extern "C" fn(CBig) -> u64 = cfun;
    println!("cfun ptr {}", cp(cb));
    println!("drops {}", drops());
}

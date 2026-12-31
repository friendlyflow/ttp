// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: parts moved out and their places assigned again, each drop counted
// and printed, so that a drop too many and a drop too few both show:
// a struct's and a tuple's field, an enum's payload, a move on one branch
// only (a drop flag), a move in a loop, a Box of a Box, mem::replace of a
// Vec element, an Option<Box> taken and set again.
use std::cell::Cell;
use std::mem;

thread_local! {
    static LIVE: Cell<i32> = const { Cell::new(0) };
}

struct D(u32);
impl D {
    fn new(n: u32) -> D {
        LIVE.with(|l| l.set(l.get() + 1));
        D(n)
    }
}
impl Drop for D {
    fn drop(&mut self) {
        LIVE.with(|l| l.set(l.get() - 1));
        println!("  drop D{}", self.0);
    }
}

fn live() -> i32 {
    LIVE.with(|l| l.get())
}

struct Pair {
    a: D,
    b: D,
}

enum E {
    One(D),
    Two(D, D),
    No,
}

fn take(d: D) -> u32 {
    d.0
}

fn bump(d: D) -> D {
    let n = d.0;
    drop(d);
    D::new(n + 100)
}

fn boxed(b: Box<D>, c: bool) {
    if pick(c) {
        let d = *b;
        println!(" param took {}", d.0);
    }
}

fn pick(c: bool) -> bool {
    std::hint::black_box(c)
}

fn main() {
    println!("struct field moved, whole assigned");
    {
        let mut p = Pair { a: D::new(1), b: D::new(2) };
        let a = p.a;
        println!(" took a {}", take(a));
        p = Pair { a: D::new(3), b: D::new(4) };
        println!(" p {} {} live {}", p.a.0, p.b.0, live());
    }
    println!("tuple field moved, whole assigned");
    {
        let mut t = (D::new(5), D::new(6));
        let b = t.1;
        println!(" took b {}", take(b));
        t = (D::new(7), D::new(8));
        println!(" t {} {} live {}", t.0.0, t.1.0, live());
    }
    println!("struct field moved, field assigned");
    {
        let mut p = Pair { a: D::new(9), b: D::new(10) };
        p.a = bump(p.a);
        println!(" p {} {} live {}", p.a.0, p.b.0, live());
    }
    println!("enum payload moved, whole assigned");
    {
        let mut e = E::Two(D::new(11), D::new(12));
        if let E::Two(x, _) = &e {
            println!(" first {}", x.0);
        }
        if let E::Two(x, y) = e {
            println!(" took {} {}", take(x), y.0);
        }
        e = E::One(D::new(13));
        if let E::One(x) = &e {
            println!(" now {} live {}", x.0, live());
        }
        e = E::No;
        println!(" no {} live {}", matches!(e, E::No), live());
    }
    println!("moved on one branch, assigned after");
    for c in [true, false] {
        let mut p = Pair { a: D::new(20), b: D::new(21) };
        if pick(c) {
            println!(" took {}", take(p.a));
            p.a = D::new(22);
        }
        println!(" {} p {} {} live {}", c, p.a.0, p.b.0, live());
    }
    for c in [true, false] {
        let mut x = D::new(23);
        if pick(c) {
            println!(" took {}", take(x));
        }
        x = D::new(24);
        println!(" {} x {} live {}", c, x.0, live());
    }
    for c in [true, false] {
        let b = Box::new(D::new(25));
        if pick(c) {
            println!(" took {}", take(*b));
        }
        println!(" {} box live {}", c, live());
    }
    for c in [true, false] {
        boxed(Box::new(D::new(26)), c);
        println!(" {} param live {}", c, live());
    }
    println!("moved in a loop");
    {
        let mut p = Pair { a: D::new(30), b: D::new(31) };
        for i in 0..3 {
            p.a = bump(p.a);
            println!(" {} p.a {} live {}", i, p.a.0, live());
        }
        let mut b = Box::new(D::new(32));
        for i in 0..2 {
            b = Box::new(bump(*b));
            println!(" {} b {} live {}", i, b.0, live());
        }
    }
    println!("box of a box");
    {
        let mut bb = Box::new(Box::new(D::new(40)));
        let inner = *bb;
        println!(" inner {}", inner.0);
        bb = Box::new(Box::new(D::new(41)));
        println!(" bb {} live {}", bb.0, live());
        let mut cc = Box::new(Box::new(D::new(42)));
        **cc = bump(**cc);
        println!(" cc {} live {}", cc.0, live());
        *cc = Box::new(bump(**cc));
        println!(" cc {} live {}", cc.0, live());
        drop(inner);
    }
    println!("vec element replaced");
    {
        let mut v = vec![D::new(50), D::new(51), D::new(52)];
        let old = mem::replace(&mut v[1], D::new(53));
        println!(" old {} live {}", old.0, live());
        v[2] = D::new(54);
        println!(" v {} {} {} live {}", v[0].0, v[1].0, v[2].0, live());
        let t = mem::take(&mut v);
        println!(" taken {} left {} live {}", t.len(), v.len(), live());
    }
    println!("option box taken and set");
    {
        let mut o: Option<Box<D>> = Some(Box::new(D::new(60)));
        let t = o.take();
        println!(" took {} none {}", t.as_ref().map(|b| b.0).unwrap_or(0), o.is_none());
        o = Some(Box::new(D::new(61)));
        println!(" o {} live {}", o.as_ref().unwrap().0, live());
        o = t;
        println!(" o {} live {}", o.as_ref().unwrap().0, live());
        if let Some(b) = o.take() {
            o = Some(Box::new(bump(*b)));
        }
        println!(" o {} live {}", o.as_ref().unwrap().0, live());
    }
    println!("end live {}", live());
}

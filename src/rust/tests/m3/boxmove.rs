// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: a move out of a Box (*x.sub, *z), then the place assigned again: the
// old box is only freed, its moved contents are not dropped a second time,
// and the new value is dropped at the end (rg's grep-regex strip_from_match:
// x.sub = Box::new(strip(*x.sub)) freed a class's ranges while in use).
struct D(u32);
impl Drop for D {
    fn drop(&mut self) {
        println!("  drop D{}", self.0);
    }
}
struct S {
    sub: Box<D>,
    n: u32,
}
struct Big {
    sub: Box<[u64; 4]>,
    v: Vec<u32>,
}
fn f(d: D) -> D {
    D(d.0 + 10)
}
fn g(a: [u64; 4]) -> [u64; 4] {
    [a[0] + 1, a[1], a[2], a[3]]
}
fn keep(d: D) -> D {
    d
}
fn main() {
    let mut x = S { sub: Box::new(D(1)), n: 0 };
    x.sub = Box::new(f(*x.sub));
    println!("x.sub {} n {}", x.sub.0, x.n);
    let mut y = S { sub: Box::new(D(2)), n: 5 };
    y.sub = Box::new(keep(*y.sub));
    println!("y.sub {} n {}", y.sub.0, y.n);
    let mut b = Big { sub: Box::new([1, 2, 3, 4]), v: vec![7] };
    b.sub = Box::new(g(*b.sub));
    println!("b.sub {:?} v {:?}", b.sub, b.v);
    let mut z = Box::new(D(3));
    let inner = *z;
    z = Box::new(keep(inner));
    println!("z {}", z.0);
    println!("end");
}

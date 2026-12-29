// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: the drop order of fields that rustc reorders in memory: declared
// small, large, small (S, L, S), laid out large first, dropped in their
// declaration order, as rustc's: a struct whole, with a field moved out
// first (the rest's drop), with a field moved in a branch (its live flag),
// a tuple, an enum's variant, a closure's captures. The offsets show the
// reordering.
use std::mem::offset_of;

struct S(u8);
struct L(u64);

impl Drop for S {
    fn drop(&mut self) {
        println!("  drop S{}", self.0);
    }
}

impl Drop for L {
    fn drop(&mut self) {
        println!("  drop L{}", self.0);
    }
}

struct R {
    a: S,
    b: L,
    c: S,
}

enum E {
    V(S, L, S),
    #[allow(dead_code)]
    W(u8),
}

#[inline(never)]
fn flag(x: u32) -> bool {
    x % 2 == 1
}

fn branch(c: bool) {
    let r = R { a: S(7), b: L(8), c: S(9) };
    if c {
        let a = r.a;
        println!("  moved S{}", a.0);
    }
    println!("  branch({})'s end", c);
}

fn main() {
    println!("offsets a {} b {} c {}", offset_of!(R, a), offset_of!(R, b), offset_of!(R, c));
    println!("whole");
    {
        let _r = R { a: S(1), b: L(2), c: S(3) };
    }
    println!("a field moved out");
    {
        let r = R { a: S(4), b: L(5), c: S(6) };
        let b = r.b;
        println!("  moved L{}", b.0);
        println!("  the block's end");
    }
    println!("a field moved in a branch");
    branch(flag(1));
    branch(flag(2));
    println!("tuple");
    {
        let _t = (S(10), L(11), S(12));
    }
    println!("enum");
    {
        let _e = E::V(S(13), L(14), S(15));
    }
    println!("closure");
    {
        let x = S(16);
        let y = L(17);
        let z = S(18);
        // whole captures (not the fields x.0, y.0, z.0), laid out L first
        let c = move || {
            let (a, b, d) = (&x, &y, &z);
            println!("  in c {} {} {}", a.0, b.0, d.0);
        };
        c();
        println!("  the block's end");
    }
    println!("done");
}

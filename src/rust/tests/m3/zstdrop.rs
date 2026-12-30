// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: zero-sized values with a Drop (std's UnlockOnDrop of
// stack_overflow::thread_info: its missed drop kept SPIN_LOCK held, the
// next thread paused for ever). A ZST guard G<N> says when it is dropped,
// in each place one can be owned: a let, a statement's value, a parameter
// (a binding's, a _'s, drop's), a temporary, a struct's, tuple's or enum's
// field, a closure's capture, a move in a branch (its live flag), an
// assignment, a returned one, a field moved out, an array, a Vec, a Box.
// The order and the count are rustc's.
use std::sync::atomic::{AtomicU32, Ordering};

static DROPS: AtomicU32 = AtomicU32::new(0);

struct G<const N: u32>;

impl<const N: u32> Drop for G<N> {
    fn drop(&mut self) {
        DROPS.fetch_add(1, Ordering::Relaxed);
        println!("  drop G{}", N);
    }
}

impl<const N: u32> G<N> {
    fn hello(&self) {
        println!("  hello G{}", N);
    }
}

// not a ZST: beside the guards in a struct, their order
struct Loud(u32);

impl Drop for Loud {
    fn drop(&mut self) {
        DROPS.fetch_add(1, Ordering::Relaxed);
        println!("  drop Loud{}", self.0);
    }
}

struct W {
    a: Loud,
    g: G<10>,
    b: Loud,
}

struct W2 {
    g: G<18>,
    l: Loud,
}

fn make<const N: u32>() -> G<N> {
    println!("  make G{}", N);
    G
}

fn take<const N: u32>(g: G<N>) {
    g.hello();
    println!("  take's end");
}

fn take_wild(_: G<5>) {
    println!("  take_wild's end");
}

fn maybe(c: bool) {
    let g = G::<15>;
    if c {
        drop(g);
        println!("  moved");
    }
    println!("  maybe({})'s end", c);
}

#[inline(never)]
fn flag(x: u32) -> bool {
    x % 2 == 1
}

fn main() {
    println!("let");
    {
        let _g = G::<1>;
        println!("  in the block");
    }
    println!("statements");
    G::<2>;
    make::<3>();
    let _ = G::<4>;
    println!("parameters");
    take(G::<5>);
    take_wild(G::<5>);
    drop(G::<6>);
    println!("temporaries");
    G::<8>.hello();
    {
        let r = &G::<9>;
        r.hello();
        println!("  the block's end");
    }
    println!("fields");
    {
        let _w = W { a: Loud(1), g: G, b: Loud(2) };
        let _t = (Loud(11), G::<12>, Loud(13));
        let _o: Option<G<13>> = Some(G);
        let _n: Option<G<14>> = None;
        println!("  the block's end");
    }
    println!("closures");
    {
        let g = G::<16>;
        let c = move || {
            g.hello();
            println!("  in c");
        };
        c();
        drop(c);
        let k = 7u32;
        let h = G::<17>;
        let c2 = move || {
            h.hello();
            println!("  in c2, k {}", k);
        };
        c2();
        println!("  the block's end");
    }
    println!("live flags");
    maybe(flag(1));
    maybe(flag(2));
    println!("assignment");
    {
        let mut g = G::<19>;
        g.hello();
        g = G::<19>;
        g.hello();
        let mut m = G::<20>;
        if flag(3) {
            drop(m);
        }
        m = G::<20>;
        m.hello();
        println!("  the block's end");
    }
    println!("returned, moved out of a field");
    {
        let r = make::<21>();
        r.hello();
        let w = W2 { g: G, l: Loud(3) };
        let g = w.g;
        g.hello();
        println!("  the block's end");
    }
    println!("array, Vec, Box");
    {
        let _a = [G::<22>, G::<22>, G::<22>];
        let v = vec![G::<23>, G::<23>];
        println!("  v.len() {}", v.len());
        let b = Box::new(G::<24>);
        b.hello();
        println!("  the block's end");
    }
    println!("drops {}", DROPS.load(Ordering::Relaxed));
}

// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: borrows that rustc promotes to a static (a reference that outlives
// its function): a number, a text, an array, a tuple, a struct, an enum
// (&None, &Some(3)), a const by path, a nested borrow, an empty &mut [],
// in a return, a 'static parameter and a struct field, and a macro's
// borrows of one span (println!'s of constants, and of a const fn's call,
// &size_of::<P>(), a call in its promoted); the stack is
// overwritten between making and reading them. And two that are not
// promoted, a Cell and a Drop type, which live to their block's end.
use std::cell::Cell;

#[derive(Debug)]
struct P {
    x: u32,
    y: u64,
}

struct D(u32);

impl Drop for D {
    fn drop(&mut self) {
        println!("  drop D{}", self.0);
    }
}

struct Holder {
    names: &'static [&'static str],
    p: &'static P,
}

const ARR: [u16; 4] = [10, 20, 30, 40];

fn num() -> &'static u64 {
    &12345678901
}

fn text() -> &'static &'static str {
    &"promoted text"
}

fn arr() -> &'static [u32] {
    &[1, 2, 3, 4, 5]
}

fn tup() -> &'static (u8, &'static str, i64) {
    &(7, "seven", -7)
}

fn strukt() -> &'static P {
    &P { x: 3, y: 4 }
}

fn none() -> &'static Option<String> {
    &None
}

fn some() -> &'static Option<u32> {
    &Some(3)
}

fn by_path() -> &'static [u16; 4] {
    &ARR
}

fn nested() -> &'static &'static [&'static [u8]; 3] {
    &&[&[1, 2], &[3], &[]]
}

fn empty_mut() -> &'static mut [u32] {
    &mut []
}

fn holder() -> Holder {
    Holder { names: &["alpha", "beta"], p: &P { x: 9, y: 10 } }
}

fn keep(x: &'static u32) -> &'static u32 {
    x
}

// a deep call that writes over the stack the functions above used
fn clobber(n: u32) -> u64 {
    let a = [n as u64; 64];
    if n == 0 { a.iter().sum() } else { clobber(n - 1) + a[3] }
}

fn main() {
    let (n, t, a, tp, s, no, so, bp, ne, em) = (num(), text(), arr(), tup(), strukt(), none(), some(), by_path(), nested(), empty_mut());
    let h = holder();
    let k = keep(&77);
    println!("clobber {}", clobber(20));
    println!("num {}", n);
    println!("text {}", t);
    println!("arr {:?}", a);
    println!("tup {:?}", tp);
    println!("struct {:?}", s);
    println!("none {:?} some {:?}", no, so);
    println!("by path {:?}", bp);
    println!("nested {:?}", ne);
    println!("empty mut {}", em.len());
    println!("holder {:?} {:?}", h.names, h.p);
    println!("keep {}", k);
    println!("one span {} {} {}", 1u64 << 3, 2 + 2, 5);
    println!("size {} {}", std::mem::size_of::<P>(), std::mem::align_of::<u64>());
    {
        let c = &Cell::new(5);
        c.set(c.get() + 1);
        let d = &D(1);
        println!("cell {} d {}", c.get(), d.0);
        println!("block end");
    }
    println!("same {}", std::ptr::eq(num(), num()));
}

// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: arrays that need a drop, by value: passed to a function and dropped
// there, returned, read by ptr::read, moved out of a Result by unwrap (as
// aho-corasick's Result<[Vec<PatternID>; 8], _>::unwrap), bound out of a
// local in a match and moved in a branch. Each D says when it is dropped:
// every one exactly once, in Rust's order.
use std::cell::RefCell;

thread_local! {
    static LOG: RefCell<Vec<String>> = RefCell::new(Vec::new());
}

fn log(s: String) {
    LOG.with(|l| l.borrow_mut().push(s));
}

struct D(u32, Vec<u32>);

impl Drop for D {
    fn drop(&mut self) {
        log(format!("drop {} {:?}", self.0, self.1));
    }
}

fn ds<const N: usize>(base: u32) -> [D; N] {
    std::array::from_fn(|i| D(base + i as u32, vec![base; i + 1]))
}

// by value: the callee owns the array and drops what it keeps
fn take(a: [D; 3]) -> u32 {
    let s = a.iter().map(|d| d.0 + d.1.len() as u32).sum();
    log(format!("take {}", s));
    s
}

// by value, one element moved out and returned, the others dropped here
fn first(a: [D; 2]) -> D {
    let [x, _y] = a;
    x
}

fn read2(a: &[D; 2]) -> [D; 2] {
    // the bitwise copy owns the D's; the original is forgotten
    unsafe { std::ptr::read(a) }
}

fn pick(r: Result<[Vec<u32>; 2], Vec<u32>>) -> [Vec<u32>; 2] {
    r.unwrap()
}

fn branch(c: bool) -> u32 {
    let a: [D; 2] = ds(70);
    if c {
        take3(a)
    } else {
        log("kept".to_string());
        0
    }
}

fn take3(a: [D; 2]) -> u32 {
    a[0].0 + a[1].0
}

fn main() {
    let t = take(ds(10));
    log(format!("took {}", t));

    let a: [D; 3] = ds(20);
    log(format!("made {} {} {}", a[0].0, a[1].0, a[2].0));
    drop(a);

    let f = first(ds(30));
    log(format!("first {}", f.0));
    drop(f);

    let orig: [D; 2] = ds(40);
    let copy = read2(&orig);
    std::mem::forget(orig);
    log(format!("read {} {}", copy[0].0, copy[1].1.len()));
    drop(copy);

    let ok: Result<[Vec<u32>; 2], Vec<u32>> = Ok([vec![1, 2], vec![3]]);
    let p = pick(ok);
    log(format!("picked {:?}", p));

    let m: Option<[D; 2]> = Some(ds(50));
    match m {
        Some(arr) => log(format!("some {}", arr[1].0)),
        None => log("none".to_string()),
    }

    log(format!("branch {}", branch(true)));
    log(format!("branch {}", branch(false)));

    LOG.with(|l| {
        for s in l.borrow().iter() {
            println!("{}", s);
        }
    });
}

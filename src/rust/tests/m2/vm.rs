// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: a small stack machine: an assembler from text to an enum of
// instructions (labels resolved in a BTreeMap, errors with their line),
// a VM over a Vec<i64> stack with calls and returns, a trait for its
// output (a Vec<String> sink and a counting one, by &mut dyn), errors
// through ? and From between two error types, recursion (fib through
// the VM's own calls), and a bank of accounts with a ledger of moves.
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

use alloc::collections::BTreeMap;

#[derive(Debug, Clone, Copy, PartialEq)]
enum In { Push(i64), Add, Sub, Mul, Lt, Dup, Swap, Drop, Jz(usize), Jmp(usize), Call(usize), Ret, Out, Halt }

#[derive(Debug)]
enum AsmErr { Unknown(usize, String), NoLabel(usize, String), BadNum(usize) }
#[derive(Debug)]
enum VmErr { Underflow(usize), Steps, Asm(AsmErr) }
impl From<AsmErr> for VmErr { fn from(e: AsmErr) -> Self { VmErr::Asm(e) } }

fn asm(src: &str) -> Result<Vec<In>, AsmErr> {
    let mut labels = BTreeMap::new();
    let mut n = 0;
    for l in src.lines().map(str::trim).filter(|l| !l.is_empty()) {
        if let Some(name) = l.strip_suffix(':') { labels.insert(name, n); } else { n += 1; }
    }
    let mut out = Vec::new();
    for (i, l) in src.lines().map(str::trim).filter(|l| !l.is_empty() && !l.ends_with(':')).enumerate() {
        let mut w = l.split_whitespace();
        let op = w.next().unwrap();
        let mut target = || -> Result<usize, AsmErr> {
            let t = w.next().unwrap_or("");
            labels.get(t).copied().ok_or_else(|| AsmErr::NoLabel(i, t.to_string()))
        };
        out.push(match op {
            "push" => In::Push(l[5..].trim().parse().map_err(|_| AsmErr::BadNum(i))?),
            "add" => In::Add, "sub" => In::Sub, "mul" => In::Mul, "lt" => In::Lt,
            "dup" => In::Dup, "swap" => In::Swap, "drop" => In::Drop,
            "jz" => In::Jz(target()?), "jmp" => In::Jmp(target()?), "call" => In::Call(target()?),
            "ret" => In::Ret, "out" => In::Out, "halt" => In::Halt,
            _ => return Err(AsmErr::Unknown(i, op.to_string())),
        });
    }
    Ok(out)
}

trait Sink { fn put(&mut self, v: i64); }
struct Lines(Vec<String>);
impl Sink for Lines { fn put(&mut self, v: i64) { self.0.push(format!("{}", v)); } }
struct Count(u32, i64);
impl Sink for Count { fn put(&mut self, v: i64) { self.0 += 1; self.1 += v; } }

fn run(p: &[In], sink: &mut dyn Sink) -> Result<usize, VmErr> {
    let (mut st, mut calls, mut pc, mut steps) = (Vec::<i64>::new(), Vec::new(), 0usize, 0usize);
    macro_rules! pop { () => { st.pop().ok_or(VmErr::Underflow(pc))? } }
    loop {
        steps += 1;
        if steps > 100_000 { return Err(VmErr::Steps); }
        let i = p[pc];
        pc += 1;
        match i {
            In::Push(v) => st.push(v),
            In::Add => { let b = pop!(); let a = pop!(); st.push(a + b) }
            In::Sub => { let b = pop!(); let a = pop!(); st.push(a - b) }
            In::Mul => { let b = pop!(); let a = pop!(); st.push(a * b) }
            In::Lt => { let b = pop!(); let a = pop!(); st.push((a < b) as i64) }
            In::Dup => { let a = pop!(); st.push(a); st.push(a) }
            In::Swap => { let b = pop!(); let a = pop!(); st.push(b); st.push(a) }
            In::Drop => { pop!(); }
            In::Jz(t) => { if pop!() == 0 { pc = t } }
            In::Jmp(t) => pc = t,
            In::Call(t) => { calls.push(pc); pc = t }
            In::Ret => match calls.pop() { Some(r) => pc = r, None => return Ok(steps) },
            In::Out => { let v = pop!(); sink.put(v) }
            In::Halt => return Ok(steps),
        }
    }
}

const FIB: &str = "
    push 0
  loop:
    dup
    push 12
    lt
    jz end
    dup
    call fib
    out
    push 1
    add
    jmp loop
  end:
    halt
  fib:
    dup
    push 2
    lt
    jz rec
    ret
  rec:
    dup
    push 1
    sub
    call fib
    swap
    push 2
    sub
    call fib
    add
    ret
";

fn go(src: &str, sink: &mut dyn Sink) -> Result<usize, VmErr> { let p = asm(src)?; run(&p, sink) }

#[derive(Debug, Default)]
struct Bank { acc: BTreeMap<String, i64>, ledger: Vec<(String, String, i64)> }
impl Bank {
    fn open(&mut self, n: &str, v: i64) { self.acc.insert(n.to_string(), v); }
    fn mv(&mut self, a: &str, b: &str, v: i64) -> Result<(), String> {
        let fa = *self.acc.get(a).ok_or(format!("no {}", a))?;
        if !self.acc.contains_key(b) { return Err(format!("no {}", b)); }
        if fa < v { return Err(format!("{} short by {}", a, v - fa)); }
        *self.acc.get_mut(a).unwrap() -= v;
        *self.acc.entry(b.to_string()).or_default() += v;
        self.ledger.push((a.to_string(), b.to_string(), v));
        Ok(())
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let mut l = Lines(Vec::new());
    let s = go(FIB, &mut l);
    put(&format!("{:?} {}\n", s.map(|n| n > 1000), l.0.join(" ")));
    let mut c = Count(0, 0);
    let r = go("push 5\npush 7\nmul\ndup\nout\nout\nhalt", &mut c);
    put(&format!("{:?} {} {}\n", r, c.0, c.1 * argc as i64));
    for bad in ["push 1\nfrob", "jmp nowhere", "push x1", "add\nhalt", "l:\njmp l"] {
        put(&format!("{:?}\n", go(bad, &mut c)));
    }
    let mut b = Bank::default();
    b.open("ann", 100); b.open("bob", 20 * argc as i64);
    let rs = [b.mv("ann", "bob", 30), b.mv("bob", "ann", 60), b.mv("eve", "ann", 1), b.mv("bob", "zed", 1), b.mv("bob", "ann", 50)];
    put(&format!("{:?}\n{:?}\n", rs, b));
    c.0 as i32
}

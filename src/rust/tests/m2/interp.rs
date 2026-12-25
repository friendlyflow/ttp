// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
//
// M2: a small interpreter: a tokenizer over bytes with peekable, a
// recursive-descent parser to an enum tree of Boxes, an evaluator with an
// environment (BTreeMap<String, i64>) and errors through Result and ?,
// pattern matching with guards and bindings (@), recursion, a binary
// search tree of Option<Box<Node>> with insert and in-order traversal by
// an explicit stack, closures capturing by reference and by mutable
// reference, sort_by with a captured key table.
#![no_std]
#![no_main]

extern crate alloc;
use alloc::boxed::Box;
use alloc::collections::BTreeMap;
use alloc::format;
use alloc::string::String;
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

#[derive(Debug, Clone, PartialEq)]
enum Tok { Num(i64), Id(String), Op(u8), LP, RP, Let, Eq, Semi }

fn lex(s: &str) -> Result<Vec<Tok>, String> {
    let mut out = Vec::new();
    let mut it = s.bytes().peekable();
    while let Some(&c) = it.peek() {
        match c {
            b' ' | b'\n' => { it.next(); }
            b'0'..=b'9' => {
                let mut v = 0i64;
                while let Some(&d @ b'0'..=b'9') = it.peek() { v = v * 10 + (d - b'0') as i64; it.next(); }
                out.push(Tok::Num(v));
            }
            b'a'..=b'z' => {
                let mut id = String::new();
                while let Some(&d) = it.peek() { if d.is_ascii_alphanumeric() { id.push(d as char); it.next(); } else { break; } }
                out.push(if id == "let" { Tok::Let } else { Tok::Id(id) });
            }
            b'+' | b'-' | b'*' | b'/' | b'%' => { out.push(Tok::Op(c)); it.next(); }
            b'(' => { out.push(Tok::LP); it.next(); }
            b')' => { out.push(Tok::RP); it.next(); }
            b'=' => { out.push(Tok::Eq); it.next(); }
            b';' => { out.push(Tok::Semi); it.next(); }
            other => return Err(format!("bad byte {}", other)),
        }
    }
    Ok(out)
}

#[derive(Debug)]
enum Ex { Num(i64), Var(String), Neg(Box<Ex>), Bin(u8, Box<Ex>, Box<Ex>) }
enum St { Let(String, Ex), Print(Ex) }

struct P { t: Vec<Tok>, i: usize }
impl P {
    fn peek(&self) -> Option<&Tok> { self.t.get(self.i) }
    fn next(&mut self) -> Option<Tok> { let t = self.t.get(self.i).cloned(); self.i += 1; t }
    fn expect(&mut self, want: Tok) -> Result<(), String> {
        match self.next() { Some(ref t) if *t == want => Ok(()), t => Err(format!("want {:?} got {:?}", want, t)) }
    }
    fn atom(&mut self) -> Result<Ex, String> {
        match self.next() {
            Some(Tok::Num(v)) => Ok(Ex::Num(v)),
            Some(Tok::Id(s)) => Ok(Ex::Var(s)),
            Some(Tok::Op(b'-')) => Ok(Ex::Neg(Box::new(self.atom()?))),
            Some(Tok::LP) => { let e = self.expr()?; self.expect(Tok::RP)?; Ok(e) }
            t => Err(format!("unexpected {:?}", t)),
        }
    }
    fn term(&mut self) -> Result<Ex, String> {
        let mut l = self.atom()?;
        while let Some(&Tok::Op(o @ (b'*' | b'/' | b'%'))) = self.peek() { self.i += 1; let r = self.atom()?; l = Ex::Bin(o, Box::new(l), Box::new(r)); }
        Ok(l)
    }
    fn expr(&mut self) -> Result<Ex, String> {
        let mut l = self.term()?;
        while let Some(&Tok::Op(o @ (b'+' | b'-'))) = self.peek() { self.i += 1; let r = self.term()?; l = Ex::Bin(o, Box::new(l), Box::new(r)); }
        Ok(l)
    }
    fn stmt(&mut self) -> Result<St, String> {
        let s = if self.peek() == Some(&Tok::Let) {
            self.i += 1;
            let Some(Tok::Id(n)) = self.next() else { return Err(String::from("let needs a name")) };
            self.expect(Tok::Eq)?;
            St::Let(n, self.expr()?)
        } else { St::Print(self.expr()?) };
        self.expect(Tok::Semi)?;
        Ok(s)
    }
}

fn eval(e: &Ex, env: &BTreeMap<String, i64>) -> Result<i64, String> {
    Ok(match e {
        Ex::Num(v) => *v,
        Ex::Var(n) => *env.get(n).ok_or_else(|| format!("unbound {}", n))?,
        Ex::Neg(x) => -eval(x, env)?,
        Ex::Bin(o, a, b) => {
            let (x, y) = (eval(a, env)?, eval(b, env)?);
            match o {
                b'+' => x + y,
                b'-' => x - y,
                b'*' => x * y,
                b'/' | b'%' if y == 0 => return Err(String::from("division by zero")),
                b'/' => x / y,
                _ => x % y,
            }
        }
    })
}

fn depth(e: &Ex) -> usize {
    match e { Ex::Num(_) | Ex::Var(_) => 1, Ex::Neg(x) => 1 + depth(x), Ex::Bin(_, a, b) => 1 + depth(a).max(depth(b)) }
}

fn run(src: &str) -> Result<Vec<i64>, String> {
    let mut p = P { t: lex(src)?, i: 0 };
    let mut env = BTreeMap::new();
    let mut out = Vec::new();
    while p.peek().is_some() {
        match p.stmt()? {
            St::Let(n, e) => { let v = eval(&e, &env)?; env.insert(n, v); }
            St::Print(e) => { out.push(eval(&e, &env)?); out.push(depth(&e) as i64); }
        }
    }
    Ok(out)
}

struct Node { k: i32, l: Option<Box<Node>>, r: Option<Box<Node>> }
fn insert(t: &mut Option<Box<Node>>, k: i32) {
    match t {
        None => *t = Some(Box::new(Node { k, l: None, r: None })),
        Some(n) if k < n.k => insert(&mut n.l, k),
        Some(n) if k > n.k => insert(&mut n.r, k),
        Some(_) => {}
    }
}
fn inorder(t: &Option<Box<Node>>) -> Vec<i32> {
    let mut out = Vec::new();
    let mut st: Vec<&Node> = Vec::new();
    let mut cur = t.as_deref();
    while cur.is_some() || !st.is_empty() {
        while let Some(n) = cur { st.push(n); cur = n.l.as_deref(); }
        let n = st.pop().unwrap();
        out.push(n.k);
        cur = n.r.as_deref();
    }
    out
}

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let n = argc as i64;
    let progs = [
        "let x = 6 * 7; let y = x - (2 + 3) * 4; y; x % 5 + -y;",
        "let a = 100; a / (a - 100);",
        "let b = 1; b + c;",
        "1 + ;",
        "2 $ 3;",
        "let z = ((((1+2)*3)-4)/5); z * z * z;",
    ];
    for p in progs.iter() {
        match run(p) { Ok(v) => put(&format!("ok {:?}\n", v)), Err(e) => put(&format!("err {}\n", e)) }
    }
    let mut t = None;
    for k in [50, 30, 70, 20, 40, 60, 80, 30, 65, 10 * n as i32] { insert(&mut t, k); }
    let ord = inorder(&t);
    let mut count = 0;
    let mut bump = |x: i32| { if x % 20 == 0 { count += 1; } };
    for &k in ord.iter() { bump(k); }
    let key: BTreeMap<&str, i32> = [("low", 3), ("mid", 1), ("high", 2)].into_iter().collect();
    let mut names = alloc::vec!["high", "low", "mid", "mid", "low"];
    names.sort_by(|a, b| key[a].cmp(&key[b]).then(b.cmp(a)));
    let lim = 45;
    let small: Vec<i32> = ord.iter().filter(|&&k| k < lim).cloned().collect();
    put(&format!("{:?} {} {:?} {:?}\n", ord, count, names, small));
    (ord.len() as i32) + count + small.iter().sum::<i32>()
}

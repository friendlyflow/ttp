// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: a JSON reader and writer: a recursive enum Value (Null, Bool,
// Num(f64), Str(String), Arr(Vec<Value>), Obj(BTreeMap<String, Value>)),
// a parser over chars().peekable() with escapes (\n \" \ é) and
// errors at a position, a Display that writes it back (recursive, with
// separators), queries by a path of keys and indices, and a fold over
// the tree (count of numbers, sum, depth).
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
use core::fmt;
use core::iter::Peekable;
use core::str::Chars;

#[derive(Debug, Clone, PartialEq)]
enum V { Null, Bool(bool), Num(f64), Str(String), Arr(Vec<V>), Obj(BTreeMap<String, V>) }

struct P<'a> { it: Peekable<Chars<'a>>, pos: usize }
impl<'a> P<'a> {
    fn new(s: &'a str) -> Self { P { it: s.chars().peekable(), pos: 0 } }
    fn next(&mut self) -> Option<char> { self.pos += 1; self.it.next() }
    fn ws(&mut self) { while matches!(self.it.peek(), Some(c) if c.is_whitespace()) { self.next(); } }
    fn err<T>(&self, m: &str) -> Result<T, String> { Err(format!("{} at {}", m, self.pos)) }
    fn eat(&mut self, w: &str) -> Result<(), String> { for c in w.chars() { if self.next() != Some(c) { return self.err("bad word"); } } Ok(()) }
    fn value(&mut self) -> Result<V, String> {
        self.ws();
        match self.it.peek().copied() {
            None => self.err("end"),
            Some('n') => { self.eat("null")?; Ok(V::Null) }
            Some('t') => { self.eat("true")?; Ok(V::Bool(true)) }
            Some('f') => { self.eat("false")?; Ok(V::Bool(false)) }
            Some('"') => Ok(V::Str(self.string()?)),
            Some('[') => {
                self.next();
                let mut v = Vec::new();
                loop {
                    self.ws();
                    if self.it.peek() == Some(&']') { self.next(); break; }
                    v.push(self.value()?);
                    self.ws();
                    match self.next() { Some(',') => continue, Some(']') => break, _ => return self.err("expected , or ]") }
                }
                Ok(V::Arr(v))
            }
            Some('{') => {
                self.next();
                let mut m = BTreeMap::new();
                loop {
                    self.ws();
                    if self.it.peek() == Some(&'}') { self.next(); break; }
                    let k = self.string()?;
                    self.ws();
                    if self.next() != Some(':') { return self.err("expected :"); }
                    let v = self.value()?;
                    m.insert(k, v);
                    self.ws();
                    match self.next() { Some(',') => continue, Some('}') => break, _ => return self.err("expected , or }") }
                }
                Ok(V::Obj(m))
            }
            Some(c) if c == '-' || c.is_ascii_digit() => {
                let mut s = String::new();
                while let Some(&c) = self.it.peek() { if c.is_ascii_digit() || "+-.eE".contains(c) { s.push(c); self.next(); } else { break; } }
                s.parse::<i64>().map(|n| V::Num(n as f64)).or_else(|_| self.err("bad number"))
            }
            Some(_) => self.err("unexpected"),
        }
    }
    fn string(&mut self) -> Result<String, String> {
        if self.next() != Some('"') { return self.err("expected string"); }
        let mut s = String::new();
        loop {
            match self.next() {
                None => return self.err("open string"),
                Some('"') => return Ok(s),
                Some('\\') => match self.next() {
                    Some('n') => s.push('\n'), Some('t') => s.push('\t'), Some('"') => s.push('"'), Some('\\') => s.push('\\'),
                    Some('u') => {
                        let h: String = (0..4).filter_map(|_| self.next()).collect();
                        match u32::from_str_radix(&h, 16).ok().and_then(char::from_u32) { Some(c) => s.push(c), None => return self.err("bad escape") }
                    }
                    _ => return self.err("bad escape"),
                },
                Some(c) => s.push(c),
            }
        }
    }
}

impl fmt::Display for V {
    fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
        match self {
            V::Null => write!(f, "null"),
            V::Bool(b) => write!(f, "{}", b),
            V::Num(n) => write!(f, "{}", n),
            V::Str(s) => write!(f, "{:?}", s),
            V::Arr(v) => { write!(f, "[")?; for (i, x) in v.iter().enumerate() { if i > 0 { write!(f, ",")?; } write!(f, "{}", x)?; } write!(f, "]") }
            V::Obj(m) => { write!(f, "{{")?; for (i, (k, x)) in m.iter().enumerate() { if i > 0 { write!(f, ",")?; } write!(f, "{:?}:{}", k, x)?; } write!(f, "}}") }
        }
    }
}

enum Key<'a> { K(&'a str), I(usize) }
fn get<'v>(v: &'v V, path: &[Key]) -> Option<&'v V> {
    let Some((k, rest)) = path.split_first() else { return Some(v) };
    match (v, k) { (V::Obj(m), Key::K(s)) => get(m.get(*s)?, rest), (V::Arr(a), Key::I(i)) => get(a.get(*i)?, rest), _ => None }
}
fn fold(v: &V, d: usize, acc: &mut (u32, f64, usize)) {
    acc.2 = acc.2.max(d);
    match v { V::Num(n) => { acc.0 += 1; acc.1 += n; } V::Arr(a) => a.iter().for_each(|x| fold(x, d + 1, acc)), V::Obj(m) => m.values().for_each(|x| fold(x, d + 1, acc)), _ => {} }
}

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let src = r#" { "name": "ff \"tree\"\n", "ok": true, "n": [1, -20, 300, {"deep": [null, 7]}],
        "z": {}, "e": [], "caf\u00e9": "x\ty" } "#;
    let v = P::new(src).value();
    match &v {
        Ok(v) => {
            put(&format!("{}\n", v));
            let q1 = get(v, &[Key::K("n"), Key::I(3), Key::K("deep"), Key::I(1)]);
            let q2 = get(v, &[Key::K("n"), Key::I(9)]);
            let q3 = get(v, &[Key::K("café")]).map(|x| x.to_string());
            let mut acc = (0, 0.0, 0);
            fold(v, 0, &mut acc);
            put(&format!("{:?} {:?} {:?} {:?} {}\n", q1, q2, q3, acc, v.clone() == *v));
        }
        Err(e) => put(&format!("error {}\n", e)),
    }
    for bad in ["[1, 2", "{\"a\" 1}", "tru", "[1,]x", "\"\\q\"", "-", "{\"k\": [true, false, nul]}"] {
        put(&format!("{:?}\n", P::new(bad).value().map(|v| v.to_string())));
    }
    argc
}

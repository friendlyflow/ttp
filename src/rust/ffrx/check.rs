// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// check.rs: ffrx's check of the tree it writes, before it is written. A
// node ffrx got wrong stops ffrx with the Rust function's name and the
// node, not ttpc minutes later ("cannot compile: " with no name: F-44).
// It knows the shapes of the C layer's forms:
//
// - an infix operator has an operand on each side (a - or ! with nothing
//   before it is unary); a leaf after a cast to u8 / i8 / char * pointer is
//   a text, no operator
// - a call of one of the tree's own functions has as many arguments as the
//   function has parameters; an argument is an expression of siblings (a
//   postfix & address, * pointer, ++ or -- belongs to the item before it,
//   a cast to the item after it, a binary operator joins its two sides)
// - an array declared with values has no more of them than its length
//
// A function's parameters are its first declarations that have a type and
// no value: ffrx gives every local a value (its zero if nothing else). An
// asm function declares none: __ffrx_cpuid's 3 and __ffrx_xgetbv's 1 are
// the check's own; a call of any other asm function stops it.
// FFRX_BREAK=op|call|array|asm (a test of the check, never a check's: ff-check
// refuses it) writes one such node into main, which must stop ffrx.

use crate::tree::{leaf, node, write_txt, Node};
use std::collections::HashMap;

const BIN: &[&str] = &[
    "=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>=", "==", "!=", "<", ">", "<=", ">=", "&&", "||",
    "+", "-", "*", "/", "%", "&", "|", "^", "<<", ">>",
];
// the count of an asm function's parameters that the check does not know
const ASM_UNKNOWN: usize = usize::MAX;
const POST: &[&str] = &["& address", "* pointer", "++", "--"];

fn layer(n: &Node) -> bool {
    n.content.len() > 1 && n.content.last() == Some(&b':') && n.content[..n.content.len() - 1].iter().all(|b| b.is_ascii_digit())
}

fn decl(n: &Node) -> bool {
    n.content.len() > 1 && n.content.last() == Some(&b':') && !layer(n)
}

// the children, numbered layers (transparent) opened
fn flat(kids: &[Node]) -> Vec<&Node> {
    let mut v = Vec::new();
    for k in kids {
        if layer(k) {
            v.extend(flat(&k.kids));
        } else {
            v.push(k);
        }
    }
    v
}

fn bin(n: &Node) -> bool {
    n.kids.is_empty() && !n.text && BIN.iter().any(|o| n.is(o))
}

// the positions of texts: a leaf after a cast to u8 / i8 / char * pointer
fn texts(ks: &[&Node]) -> Vec<bool> {
    let mut t = vec![false; ks.len()];
    for i in 0..ks.len().saturating_sub(1) {
        let c = ks[i];
        if c.is("cast") && c.kids.len() == 2 && (c.kids[0].is("u8") || c.kids[0].is("i8") || c.kids[0].is("char")) && c.kids[1].is("* pointer") && ks[i + 1].kids.is_empty() {
            t[i + 1] = true;
        }
    }
    t
}

// how many expressions the siblings ks are
fn exprs(ks: &[&Node], tx: &[bool]) -> usize {
    let (mut items, mut nbin, mut after_op) = (0usize, 0usize, true);
    for (i, k) in ks.iter().enumerate() {
        if tx[i] {
            items += 1;
            after_op = false;
        } else if k.kids.is_empty() && POST.iter().any(|o| k.is(o)) {
            after_op = false;
        } else if k.is("cast") && !k.kids.is_empty() {
            after_op = true;
        } else if bin(k) {
            if !(after_op && (k.is("-") || k.is("!"))) {
                nbin += 1;
            }
            after_op = true;
        } else {
            items += 1;
            after_op = false;
        }
    }
    items.saturating_sub(nbin)
}

fn params(f: &Node) -> usize {
    let ks = flat(&f.kids);
    let mut i = ks.iter().position(|k| decl(k)).unwrap_or(ks.len());
    let mut n = 0;
    while i < ks.len() && decl(ks[i]) && !ks[i].kids.is_empty() && ks[i].kids[1..].iter().all(|k| k.is("* pointer") && k.kids.is_empty()) {
        n += 1;
        i += 1;
    }
    n
}

// the node's text, its first 40 lines
fn show(n: &Node) -> String {
    let mut out = Vec::new();
    write_txt(std::slice::from_ref(n), &mut out);
    let s = String::from_utf8_lossy(&out);
    let lines: Vec<&str> = s.lines().collect();
    let mut t = lines[..lines.len().min(40)].join("\n");
    if lines.len() > 40 {
        t.push_str(&format!("\n... ({} lines)", lines.len()));
    }
    t
}

fn walk(n: &Node, f: &Node, arity: &HashMap<Vec<u8>, usize>) -> Result<(), String> {
    let ks = flat(&n.kids);
    let tx = texts(&ks);
    let at = |why: String, m: &Node| Err(format!("{}\n{}", why, show(m)));
    for (i, k) in ks.iter().enumerate() {
        if tx[i] || !bin(k) {
            continue;
        }
        let op = k.text();
        if i + 1 == ks.len() {
            return at(format!("the operator {} has no operand after it", op), n);
        }
        if i == 0 && !(k.is("-") || k.is("!")) {
            return at(format!("the operator {} has no operand before it", op), n);
        }
        if i > 0 && !tx[i - 1] && bin(ks[i - 1]) && !(k.is("-") || k.is("!")) {
            return at(format!("two operators in a row: {} {}", ks[i - 1].text(), op), n);
        }
    }
    if decl(n) && !std::ptr::eq(n, f) && ks.first().is_some_and(|a| a.is("array") && !a.kids.is_empty()) {
        let rest = &ks[1..];
        let len = ks[0].kids.last().map(|x| x.text()).unwrap_or_default();
        if let Ok(len) = len.parse::<usize>()
            && !rest.is_empty()
            && !rest[0].is("* pointer")
            && !(rest.len() == 1 && rest[0].is(":"))
        {
            let v = exprs(rest, &texts(rest));
            if v > len {
                return at(format!("the array {} of {} declared from {} values", n.text().trim_end_matches(':'), len, v), n);
            }
        }
    }
    if !n.kids.is_empty() && !decl(n) && !std::ptr::eq(n, f) && let Some(&p) = arity.get(&n.content) {
        if p == ASM_UNKNOWN {
            return at(format!("a call of the asm function {}, whose parameters the check does not know", n.text()), n);
        }
        let a = exprs(&ks, &tx);
        if a != p {
            return at(format!("a call of {} with {} arguments; it has {} parameters", n.text(), a, p), n);
        }
    }
    for k in ks {
        walk(k, f, arity)?;
    }
    Ok(())
}

// FFRX_BREAK: one wrong node of the kind asked for, written into main
fn breakage(funcs: &mut Vec<Node>) -> Result<(), String> {
    let Ok(what) = std::env::var("FFRX_BREAK") else { return Ok(()) };
    let k = match what.as_str() {
        "op" => node(":", vec![leaf("1"), leaf("+")]),
        "call" => node("main", vec![leaf("0")]),
        "array" => node("broken':", vec![node("array", vec![leaf("u8"), leaf("1")]), leaf("1"), leaf("2")]),
        // an asm function the check does not know, and a call of it
        "asm" => {
            funcs.push(node("broken':", vec![leaf("asm"), leaf("ret")]));
            node("broken'", vec![leaf("0")])
        }
        _ => return Err(format!("FFRX_BREAK={}: one of op, call, array, asm", what)),
    };
    let Some(m) = funcs.iter_mut().find(|f| f.is("main:")) else { return Err("FFRX_BREAK: the tree has no main".into()) };
    let at = m.kids.len().saturating_sub(1);
    m.kids.insert(at, k);
    Ok(())
}

// the check of every function of the tree (the functions: definitions whose
// first child is no struct or union)
pub fn check_tree(top: &mut Vec<Node>) -> Result<(), String> {
    breakage(top)?;
    let fs: Vec<&Node> = flat(top).into_iter().filter(|f| decl(f) && !f.kids.is_empty() && !(f.kids[0].kids.is_empty() && (f.kids[0].is("struct") || f.kids[0].is("union")))).collect();
    // an asm function declares no parameters: those ffrx writes have their
    // own count (a missing argument would read a stale register), a call of
    // any other stops the check
    let arity: HashMap<Vec<u8>, usize> = fs
        .iter()
        .map(|f| {
            let name = f.content[..f.content.len() - 1].to_vec();
            let n = if !f.kids[0].is("asm") {
                params(f)
            } else {
                match &name[..] {
                    b"__ffrx_cpuid" => 3,
                    b"__ffrx_xgetbv" => 1,
                    _ => ASM_UNKNOWN,
                }
            };
            (name, n)
        })
        .collect();
    for f in fs {
        walk(f, f, &arity).map_err(|e| format!("{}: ffrx's tree check: {}", f.text().trim_end_matches(':'), e))?;
    }
    Ok(())
}

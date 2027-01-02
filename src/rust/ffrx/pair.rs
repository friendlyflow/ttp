// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// pair.rs: u128 and i128 on a target of 4-byte words (arm), where ttpc has
// no 128-bit integers: a value is a `u128 pair` (lo, then hi: the
// little-endian u128's memory), its operations functions of the tree,
// `<op> u128 pair` and the signed `<op> i128 pair` (the user's choice,
// 2026-12-26). ffrx writes each that a program uses, and those it calls.

use crate::tree::{leaf, node, Node};
use std::collections::BTreeSet;

pub const TYPE: &str = "u128 pair";

// the struct, before the types that hold one
pub fn struct_def() -> Node {
    parse("u128 pair:\n  struct\n  lo:\n    u64\n  hi:\n    u64\n").remove(0)
}

// a helper's name: `add u128 pair`, `slt i128 pair`
pub fn name(op: &str, signed: bool) -> String {
    format!("{} {}128 pair", op, if signed { "i" } else { "u" })
}

// the helpers a helper calls
fn needs(n: &str) -> &'static [&'static str] {
    match n {
        "neg u128 pair" => &["not u128 pair", "add u128 pair", "halves u128 pair"],
        "divmod u128 pair" => &["shl u128 pair", "lshr u128 pair", "ult u128 pair", "sub u128 pair", "halves u128 pair"],
        "udiv u128 pair" | "urem u128 pair" => &["divmod u128 pair"],
        "sdiv i128 pair" | "srem i128 pair" => &["divmod u128 pair", "neg u128 pair"],
        _ => &[],
    }
}

// the helpers' functions, those they call too, in the order of their names
pub fn helpers(used: &BTreeSet<String>) -> Result<Vec<Node>, String> {
    let mut all: BTreeSet<String> = used.clone();
    loop {
        let more: Vec<String> = all.iter().flat_map(|n| needs(n).iter().map(|s| s.to_string())).filter(|n| !all.contains(n)).collect();
        if more.is_empty() {
            break;
        }
        all.extend(more);
    }
    let mut out = Vec::new();
    for n in &all {
        let body = text(n).ok_or_else(|| format!("not yet: the helper {}", n))?;
        out.extend(parse(&body));
    }
    Ok(out)
}

fn text(n: &str) -> Option<String> {
    let bin = |name: &str, lo: &str, hi: &str| -> String {
        format!(
            "{name}:\n  u128 pair\n  a:\n    u128 pair\n  b:\n    u128 pair\n  r:\n    u128 pair\n    :\n{lo}{hi}  return\n    r\n"
        )
    };
    let fieldwise = |op: &str| {
        let s = |f: &str| format!("  r\n    {f}\n  =\n  :\n    a\n      {f}\n    {op}\n    b\n      {f}\n");
        (s("lo"), s("hi"))
    };
    let cmp = |name: &str, hi_cmp: &str| -> String {
        // hi_cmp: a's and b's hi compared (as u64, or as i64 for slt)
        format!(
            "{name}:\n  u8\n  a:\n    u128 pair\n  b:\n    u128 pair\n  return\n    :\n      :\n{hi_cmp}      ||\n      :\n        :\n          a\n            hi\n          ==\n          b\n            hi\n        &&\n        :\n          a\n            lo\n          <\n          b\n            lo\n"
        )
    };
    Some(match n {
        "halves u128 pair" => "halves u128 pair:\n  u128 pair\n  lo:\n    u64\n  hi:\n    u64\n  r:\n    u128 pair\n    lo\n    hi\n  return\n    r\n".into(),
        "add u128 pair" => bin(
            n,
            "  r\n    lo\n  =\n  :\n    a\n      lo\n    +\n    b\n      lo\n",
            "  r\n    hi\n  =\n  :\n    :\n      a\n        hi\n      +\n      b\n        hi\n    +\n    :\n      r\n        lo\n      <\n      a\n        lo\n",
        ),
        "sub u128 pair" => bin(
            n,
            "  r\n    lo\n  =\n  :\n    a\n      lo\n    -\n    b\n      lo\n",
            "  r\n    hi\n  =\n  :\n    :\n      a\n        hi\n      -\n      b\n        hi\n    -\n    :\n      a\n        lo\n      <\n      b\n        lo\n",
        ),
        "and u128 pair" | "or u128 pair" | "xor u128 pair" => {
            let op = match &n[..2] { "an" => "&", "or" => "|", _ => "^" };
            let (lo, hi) = fieldwise(op);
            bin(n, &lo, &hi)
        }
        "not u128 pair" => "not u128 pair:\n  u128 pair\n  a:\n    u128 pair\n  r:\n    u128 pair\n    :\n  r\n    lo\n  =\n  :\n    ~\n    a\n      lo\n  r\n    hi\n  =\n  :\n    ~\n    a\n      hi\n  return\n    r\n".into(),
        // 0 - a: not a, then + 1
        "neg u128 pair" => "neg u128 pair:\n  u128 pair\n  a:\n    u128 pair\n  return\n    add u128 pair\n      not u128 pair\n        a\n      halves u128 pair\n        1\n        0\n".into(),
        // a * b, its low 128 bits: lo * lo by 32-bit halves, then the
        // cross products into hi
        "mul u128 pair" => {
            let mut s = String::from("mul u128 pair:\n  u128 pair\n  a:\n    u128 pair\n  b:\n    u128 pair\n  r:\n    u128 pair\n    :\n");
            let half = |v: &str, x: &str, f: &str, hi: bool| {
                if hi {
                    format!("  {v}:\n    u64\n    :\n      {x}\n        {f}\n      >>\n      32\n")
                } else {
                    format!("  {v}:\n    u64\n    :\n      {x}\n        {f}\n      &\n      4294967295\n")
                }
            };
            s += &half("a low", "a", "lo", false);
            s += &half("a high", "a", "lo", true);
            s += &half("b low", "b", "lo", false);
            s += &half("b high", "b", "lo", true);
            for (p, x, y) in [("p ll", "a low", "b low"), ("p lh", "a low", "b high"), ("p hl", "a high", "b low"), ("p hh", "a high", "b high")] {
                s += &format!("  {p}:\n    u64\n    :\n      {x}\n      *\n      {y}\n");
            }
            s += "  mid:\n    u64\n    :\n      :\n        p ll\n        >>\n        32\n      +\n      :\n        p lh\n        &\n        4294967295\n      +\n      :\n        p hl\n        &\n        4294967295\n";
            s += "  r\n    lo\n  =\n  :\n    :\n      mid\n      <<\n      32\n    |\n    :\n      p ll\n      &\n      4294967295\n";
            s += "  r\n    hi\n  =\n  :\n    p hh\n    +\n    :\n      p lh\n      >>\n      32\n    +\n    :\n      p hl\n      >>\n      32\n    +\n    :\n      mid\n      >>\n      32\n    +\n    :\n      a\n        lo\n      *\n      b\n        hi\n    +\n    :\n      a\n        hi\n      *\n      b\n        lo\n";
            s += "  return\n    r\n";
            s
        }
        // shifts by n (0 to 127, as Rust's unchecked ones and the masked
        // wrapping ones give)
        "shl u128 pair" | "lshr u128 pair" | "ashr i128 pair" => {
            let mut s = format!("{n}:\n  u128 pair\n  a:\n    u128 pair\n  count:\n    u32\n  r:\n    u128 pair\n    :\n  count\n  =\n  :\n    count\n    &\n    127\n  if\n    :\n      count\n      ==\n      0\n    return\n      a\n");
            let set = |f: &str, e: &str| format!("    r\n      {f}\n    =\n{e}");
            let (small_lo, small_hi, big_lo, big_hi) = match n {
                "shl u128 pair" => (
                    "    :\n      a\n        lo\n      <<\n      count\n".to_string(),
                    "    :\n      :\n        a\n          hi\n        <<\n        count\n      |\n      :\n        a\n          lo\n        >>\n        :\n          64\n          -\n          count\n".to_string(),
                    "    0\n".to_string(),
                    "    :\n      a\n        lo\n      <<\n      :\n        count\n        -\n        64\n".to_string(),
                ),
                "lshr u128 pair" => (
                    "    :\n      :\n        a\n          lo\n        >>\n        count\n      |\n      :\n        a\n          hi\n        <<\n        :\n          64\n          -\n          count\n".to_string(),
                    "    :\n      a\n        hi\n      >>\n      count\n".to_string(),
                    "    :\n      a\n        hi\n      >>\n      :\n        count\n        -\n        64\n".to_string(),
                    "    0\n".to_string(),
                ),
                _ => {
                    s += "  h:\n    i64\n    :\n      cast\n        i64\n      a\n        hi\n";
                    (
                        "    :\n      :\n        a\n          lo\n        >>\n        count\n      |\n      :\n        a\n          hi\n        <<\n        :\n          64\n          -\n          count\n".to_string(),
                        "    :\n      cast\n        u64\n      :\n        h\n        >>\n        count\n".to_string(),
                        "    :\n      cast\n        u64\n      :\n        h\n        >>\n        :\n          count\n          -\n          64\n".to_string(),
                        "    :\n      cast\n        u64\n      :\n        h\n        >>\n        63\n".to_string(),
                    )
                }
            };
            s += "  if\n    :\n      count\n      <\n      64\n";
            s += &set("lo", &small_lo);
            s += &set("hi", &small_hi);
            s += "  else\n";
            s += &set("lo", &big_lo);
            s += &set("hi", &big_hi);
            s += "  return\n    r\n";
            s
        }
        "eq u128 pair" => "eq u128 pair:\n  u8\n  a:\n    u128 pair\n  b:\n    u128 pair\n  return\n    :\n      :\n        a\n          lo\n        ==\n        b\n          lo\n      &&\n      :\n        a\n          hi\n        ==\n        b\n          hi\n".into(),
        "ult u128 pair" => cmp(n, "        a\n          hi\n        <\n        b\n          hi\n"),
        "slt i128 pair" => cmp(n, "        :\n          cast\n            i64\n          a\n            hi\n        <\n        :\n          cast\n            i64\n          b\n            hi\n"),
        // q = a / b, *rp = a % b: 128 steps of shift and subtract
        "divmod u128 pair" => "divmod u128 pair:\n  u128 pair\n  a:\n    u128 pair\n  b:\n    u128 pair\n  rp:\n    u128 pair\n    * pointer\n  q:\n    u128 pair\n    :\n  r:\n    u128 pair\n    :\n  i:\n    i32\n    0\n  while\n    :\n      i\n      <\n      128\n    r\n    =\n    shl u128 pair\n      r\n      1\n    r\n      lo\n    =\n    :\n      r\n        lo\n      |\n      :\n        a\n          hi\n        >>\n        63\n    a\n    =\n    shl u128 pair\n      a\n      1\n    q\n    =\n    shl u128 pair\n      q\n      1\n    if\n      !\n      ult u128 pair\n        r\n        b\n      r\n      =\n      sub u128 pair\n        r\n        b\n      q\n        lo\n      =\n      :\n        q\n          lo\n        |\n        1\n    i\n    =\n    :\n      i\n      +\n      1\n  :\n    rp\n    * pointer\n  =\n  r\n  return\n    q\n".into(),
        "udiv u128 pair" => "udiv u128 pair:\n  u128 pair\n  a:\n    u128 pair\n  b:\n    u128 pair\n  r:\n    u128 pair\n    :\n  return\n    divmod u128 pair\n      a\n      b\n      :\n        r\n        & address\n".into(),
        "urem u128 pair" => "urem u128 pair:\n  u128 pair\n  a:\n    u128 pair\n  b:\n    u128 pair\n  r:\n    u128 pair\n    :\n  q:\n    u128 pair\n    divmod u128 pair\n      a\n      b\n      :\n        r\n        & address\n  return\n    r\n".into(),
        // signed: on the magnitudes, the sign after (Rust's: the quotient's
        // a's xor b's, the remainder's a's)
        "sdiv i128 pair" | "srem i128 pair" => {
            let mut s = format!("{n}:\n  u128 pair\n  a:\n    u128 pair\n  b:\n    u128 pair\n");
            for (v, x) in [("na", "a"), ("nb", "b")] {
                s += &format!("  {v}:\n    u8\n    :\n      :\n        cast\n          i64\n        {x}\n          hi\n      <\n      0\n  if\n    {v}\n    {x}\n    =\n    neg u128 pair\n      {x}\n");
            }
            s += "  r:\n    u128 pair\n    :\n  q:\n    u128 pair\n    divmod u128 pair\n      a\n      b\n      :\n        r\n        & address\n";
            if n == "sdiv i128 pair" {
                s += "  if\n    :\n      na\n      !=\n      nb\n    q\n    =\n    neg u128 pair\n      q\n  return\n    q\n";
            } else {
                s += "  if\n    na\n    r\n    =\n    neg u128 pair\n      r\n  return\n    r\n";
            }
            s
        }
        "from u64 u128 pair" => "from u64 u128 pair:\n  u128 pair\n  x:\n    u64\n  r:\n    u128 pair\n    x\n    0\n  return\n    r\n".into(),
        // sign-extended: hi all ones for a negative x
        "from i64 i128 pair" => "from i64 i128 pair:\n  u128 pair\n  x:\n    i64\n  r:\n    u128 pair\n    :\n  r\n    lo\n  =\n  :\n    cast\n      u64\n    x\n  if\n    :\n      x\n      <\n      0\n    r\n      hi\n    =\n    :\n      r\n        hi\n      -\n      1\n  return\n    r\n".into(),
        _ => return None,
    })
}

// the text form (two spaces a level) as nodes: the helpers above
pub fn parse(s: &str) -> Vec<Node> {
    let mut root: Vec<Node> = Vec::new();
    let mut stack: Vec<(usize, Node)> = Vec::new();
    fn close(stack: &mut Vec<(usize, Node)>, root: &mut Vec<Node>, d: usize) {
        while let Some((sd, _)) = stack.last() {
            if *sd < d {
                break;
            }
            let (_, n) = stack.pop().unwrap();
            match stack.last_mut() {
                Some((_, p)) => p.kids.push(n),
                None => root.push(n),
            }
        }
    }
    for l in s.lines() {
        if l.trim().is_empty() {
            continue;
        }
        let t = l.trim_start();
        let d = (l.len() - t.len()) / 2;
        close(&mut stack, &mut root, d);
        stack.push((d, if t.is_empty() { leaf("") } else { node(t, vec![]) }));
    }
    close(&mut stack, &mut root, 0);
    root
}

#[cfg(test)]
mod tests {
    #[test]
    fn parses() {
        let n = super::parse("a:\n  b\n    c\n  d\ne\n");
        assert_eq!(n.len(), 2);
        assert_eq!(n[0].kids.len(), 2);
    }
}

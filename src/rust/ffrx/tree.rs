// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// tree.rs: an ff tree as ffrx builds it, and its text form (.ff.txt: one node
// per line, two spaces a level, the escapes of gen/FF.pm), which
// gen/fftext.pl turns into the binary .ff.

#[derive(Clone, Debug, PartialEq)]
pub struct Node {
    pub content: Vec<u8>,
    pub kids: Vec<Node>,
    pub text: bool, // a text ffrx means as one (see wrap_values)
}

pub fn leaf(s: impl AsRef<[u8]>) -> Node {
    Node { content: s.as_ref().to_vec(), kids: Vec::new(), text: false }
}

pub fn node(s: impl AsRef<[u8]>, kids: Vec<Node>) -> Node {
    Node { content: s.as_ref().to_vec(), kids, text: false }
}

// a text leaf: under char / u8 / i8 * pointer it is the text's address
// a text ffrx may write as a text leaf: ttpc read "::" as a : group and
// stopped on a "." (cannot compile: cast; both in std's rustc_demangle):
// those go in a global of their bytes
pub fn plain_text(s: &str) -> bool {
    !s.starts_with(':') && s != "."
}

pub fn text_leaf(s: impl AsRef<[u8]>) -> Node {
    Node { content: s.as_ref().to_vec(), kids: Vec::new(), text: true }
}

// the C layer reads a leaf after a cast to char / u8 / i8 * pointer, and a
// declaration's leaf item under one, as a text (language.ff.txt, text): a
// value ffrx means there that is no text goes in a : of its own
pub fn wrap_values(n: &mut Node) {
    fn charp(k: &[Node]) -> bool {
        k.len() == 2 && (k[0].is("u8") || k[0].is("i8") || k[0].is("char")) && k[1].is("* pointer")
    }
    // a declaration: name: / the type / its one item (a function of that
    // result has more, or a statement)
    let decl = n.content.last() == Some(&b':') && n.kids.len() == 3 && charp(&n.kids[..2]) && n.kids[0].kids.is_empty();
    if decl {
        let k = &n.kids[2];
        if k.kids.is_empty() && !k.text && !(k.is(":") || k.is("* pointer") || k.is("return") || k.is("break") || k.is("continue")) {
            n.kids[2] = node(":", vec![k.clone()]);
        }
    }
    for i in 0..n.kids.len() {
        if i + 1 < n.kids.len() && n.kids[i].is("cast") && charp(&n.kids[i].kids) {
            let v = &n.kids[i + 1];
            if v.kids.is_empty() && !v.text {
                n.kids[i + 1] = node(":", vec![v.clone()]);
            }
        }
        wrap_values(&mut n.kids[i]);
    }
}

impl Node {
    pub fn is(&self, s: &str) -> bool {
        self.content == s.as_bytes()
    }
    pub fn text(&self) -> String {
        String::from_utf8_lossy(&self.content).into_owned()
    }
}

// gen/FF.pm's escape: \e for an empty node, \\ \n, \xNN for control bytes,
// a space first or last as \x20.
fn escape(s: &[u8]) -> Vec<u8> {
    if s.is_empty() {
        return b"\\e".to_vec();
    }
    let mut o = Vec::new();
    for (i, &b) in s.iter().enumerate() {
        match b {
            b'\\' => o.extend_from_slice(b"\\\\"),
            b'\n' => o.extend_from_slice(b"\\n"),
            0..=0x1f | 0x7f => o.extend_from_slice(format!("\\x{:02x}", b).as_bytes()),
            b' ' if i == 0 || i == s.len() - 1 => o.extend_from_slice(b"\\x20"),
            _ => o.push(b),
        }
    }
    o
}

// a node holds at most 255 children: past that, numbered layers 0: 1: ...
// (language.ff.txt: transparent, their children count as the parent's in
// every scope), layers of layers past 255 of them
fn layered(v: &[Node]) -> Vec<Node> {
    layered_in(v, 255)
}

// the same into a parent with room for cap of them
fn layered_in(v: &[Node], cap: usize) -> Vec<Node> {
    if v.len() <= cap {
        return v.to_vec();
    }
    let ls: Vec<Node> = v.chunks(255).enumerate().map(|(i, c)| node(format!("{}:", i), c.to_vec())).collect();
    layered_in(&ls, cap)
}

pub fn write_txt(nodes: &[Node], out: &mut Vec<u8>) {
    fn walk(n: &Node, depth: usize, out: &mut Vec<u8>) {
        for _ in 0..depth {
            out.extend_from_slice(b"  ");
        }
        out.extend_from_slice(&escape(&n.content));
        out.push(b'\n');
        for k in &layered(&n.kids) {
            walk(k, depth + 1, out);
        }
    }
    // the root: its license and include first, outside the layers
    let k = nodes.iter().take_while(|n| n.is("license") || n.is("include")).count();
    let rest = if nodes.len() <= 255 { nodes[k..].to_vec() } else { layered_in(&nodes[k..], 255 - k) };
    for n in nodes[..k].iter().chain(rest.iter()) {
        walk(n, 0, out);
    }
}

// sha256 (FIPS 180-4), for the names past a node's 255 bytes (q1).
pub fn sha256(data: &[u8]) -> [u8; 32] {
    const K: [u32; 64] = [
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
    ];
    let mut h: [u32; 8] = [
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19,
    ];
    let mut m = data.to_vec();
    let bits = (data.len() as u64).wrapping_mul(8);
    m.push(0x80);
    while m.len() % 64 != 56 {
        m.push(0);
    }
    m.extend_from_slice(&bits.to_be_bytes());
    for c in m.chunks(64) {
        let mut w = [0u32; 64];
        for i in 0..16 {
            w[i] = u32::from_be_bytes([c[4 * i], c[4 * i + 1], c[4 * i + 2], c[4 * i + 3]]);
        }
        for i in 16..64 {
            let s0 = w[i - 15].rotate_right(7) ^ w[i - 15].rotate_right(18) ^ (w[i - 15] >> 3);
            let s1 = w[i - 2].rotate_right(17) ^ w[i - 2].rotate_right(19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16].wrapping_add(s0).wrapping_add(w[i - 7]).wrapping_add(s1);
        }
        let mut v = h;
        for i in 0..64 {
            let s1 = v[4].rotate_right(6) ^ v[4].rotate_right(11) ^ v[4].rotate_right(25);
            let ch = (v[4] & v[5]) ^ (!v[4] & v[6]);
            let t1 = v[7].wrapping_add(s1).wrapping_add(ch).wrapping_add(K[i]).wrapping_add(w[i]);
            let s0 = v[0].rotate_right(2) ^ v[0].rotate_right(13) ^ v[0].rotate_right(22);
            let maj = (v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]);
            let t2 = s0.wrapping_add(maj);
            v = [t1.wrapping_add(t2), v[0], v[1], v[2], v[3].wrapping_add(t1), v[4], v[5], v[6]];
        }
        for i in 0..8 {
            h[i] = h[i].wrapping_add(v[i]);
        }
    }
    let mut o = [0u8; 32];
    for i in 0..8 {
        o[4 * i..4 * i + 4].copy_from_slice(&h[i].to_be_bytes());
    }
    o
}

// q1 (a): a name over 255 bytes keeps its first 236 bytes (on a UTF-8
// boundary), then " #" and 16 hex digits of the sha256 of the whole name;
// 255 bytes is one over too: its definition, name:, would be 256
pub fn fit_name(s: &str) -> String {
    if s.len() <= 254 {
        return s.to_string();
    }
    let mut cut = 236;
    while !s.is_char_boundary(cut) {
        cut -= 1;
    }
    let h = sha256(s.as_bytes());
    let hex: String = h[..8].iter().map(|b| format!("{:02x}", b)).collect();
    format!("{} #{}", &s[..cut], hex)
}

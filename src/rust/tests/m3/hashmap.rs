// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: std's HashMap and HashSet (RandomState, whose keys come from
// getrandom): insert, get, remove, entry, grow past a few buckets, and the
// sums of what they hold, which no iteration order changes.
use std::collections::{HashMap, HashSet};

fn main() {
    let mut m: HashMap<String, u64> = HashMap::new();
    for i in 0..100u64 {
        m.insert(format!("k{}", i), i * i);
    }
    println!("len {}", m.len());
    println!("k7 {:?} k100 {:?}", m.get("k7"), m.get("k100"));
    *m.entry("k3".to_string()).or_insert(0) += 1000;
    *m.entry("new".to_string()).or_insert(5) += 1;
    println!("k3 {} new {}", m["k3"], m["new"]);
    println!("removed {:?}", m.remove("k50"));
    let total: u64 = m.values().sum();
    println!("total {}", total);
    let mut s = HashSet::new();
    for w in "the quick brown fox jumps over the lazy dog the end".split(' ') {
        s.insert(w);
    }
    println!("words {} has fox {} has cat {}", s.len(), s.contains("fox"), s.contains("cat"));
    let mut small: HashMap<u32, (u64, u64, u64)> = HashMap::with_capacity(2);
    for i in 0..20 {
        small.insert(i, (i as u64, 2, 3));
    }
    let t: u64 = small.values().map(|v| v.0 + v.1 + v.2).sum();
    println!("small {} {}", small.len(), t);
}

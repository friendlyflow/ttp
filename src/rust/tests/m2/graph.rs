// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
//
// M2: graph algorithms over alloc: Dijkstra with BinaryHeap<Reverse<..>>,
// BFS with a VecDeque, a topological sort (Kahn), union-find with path
// compression and ranks, a generic struct implementing Iterator with a
// closure field, iter_mut, split_at_mut, chunks_exact, rotate_left,
// swap, extend_from_slice, drain of a range, Vec<Vec<(usize, u64)>>.
#![no_std]
#![no_main]

extern crate alloc;
use alloc::collections::{BinaryHeap, VecDeque};
use alloc::format;
use alloc::vec::Vec;
use core::alloc::{GlobalAlloc, Layout};
use core::cmp::Reverse;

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

fn dijkstra(g: &[Vec<(usize, u64)>], s: usize) -> Vec<Option<u64>> {
    let mut d: Vec<Option<u64>> = alloc::vec![None; g.len()];
    let mut h = BinaryHeap::new();
    d[s] = Some(0);
    h.push(Reverse((0u64, s)));
    while let Some(Reverse((du, u))) = h.pop() {
        if d[u].is_some_and(|x| x < du) { continue; }
        for &(v, w) in &g[u] {
            let nd = du + w;
            if d[v].map_or(true, |x| nd < x) { d[v] = Some(nd); h.push(Reverse((nd, v))); }
        }
    }
    d
}

fn bfs(g: &[Vec<(usize, u64)>], s: usize) -> Vec<usize> {
    let mut seen = alloc::vec![false; g.len()];
    let mut q = VecDeque::new();
    let mut order = Vec::new();
    seen[s] = true;
    q.push_back(s);
    while let Some(u) = q.pop_front() {
        order.push(u);
        for &(v, _) in g[u].iter() { if !seen[v] { seen[v] = true; q.push_back(v); } }
    }
    order
}

fn topo(n: usize, edges: &[(usize, usize)]) -> Option<Vec<usize>> {
    let mut indeg = alloc::vec![0usize; n];
    let mut adj: Vec<Vec<usize>> = (0..n).map(|_| Vec::new()).collect();
    for &(a, b) in edges { adj[a].push(b); indeg[b] += 1; }
    let mut q: VecDeque<usize> = (0..n).filter(|&i| indeg[i] == 0).collect();
    let mut out = Vec::with_capacity(n);
    while let Some(u) = q.pop_front() {
        out.push(u);
        for &v in &adj[u] { indeg[v] -= 1; if indeg[v] == 0 { q.push_back(v); } }
    }
    if out.len() == n { Some(out) } else { None }
}

struct Dsu { p: Vec<usize>, r: Vec<u8> }
impl Dsu {
    fn new(n: usize) -> Self { Dsu { p: (0..n).collect(), r: alloc::vec![0; n] } }
    fn find(&mut self, x: usize) -> usize { if self.p[x] != x { let r = self.find(self.p[x]); self.p[x] = r; } self.p[x] }
    fn union(&mut self, a: usize, b: usize) -> bool {
        let (a, b) = (self.find(a), self.find(b));
        if a == b { return false; }
        let (a, b) = if self.r[a] < self.r[b] { (b, a) } else { (a, b) };
        self.p[b] = a;
        if self.r[a] == self.r[b] { self.r[a] += 1; }
        true
    }
}

struct Gen<T, F: FnMut(&T) -> Option<T>> { cur: Option<T>, step: F }
impl<T: Clone, F: FnMut(&T) -> Option<T>> Iterator for Gen<T, F> {
    type Item = T;
    fn next(&mut self) -> Option<T> {
        let c = self.cur.take()?;
        self.cur = (self.step)(&c);
        Some(c)
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let n = argc as u64;
    let es = [(0, 1, 4), (0, 2, 1), (2, 1, 2), (1, 3, 1), (2, 3, 5), (3, 4, 3 * n), (5, 4, 1)];
    let mut g: Vec<Vec<(usize, u64)>> = alloc::vec![Vec::new(); 6];
    for &(a, b, w) in es.iter() { g[a].push((b, w)); }
    let d = dijkstra(&g, 0);
    put(&format!("{:?} {:?}\n", d, bfs(&g, 0)));
    put(&format!("{:?} {:?}\n", topo(6, &[(5, 2), (5, 0), (4, 0), (4, 1), (2, 3), (3, 1)]), topo(3, &[(0, 1), (1, 2), (2, 0)])));
    let mut ds = Dsu::new(10);
    let joined: Vec<bool> = [(1, 2), (3, 4), (2, 3), (1, 4), (7, 8), (9, 7)].iter().map(|&(a, b)| ds.union(a, b)).collect();
    let mut roots: Vec<usize> = (0..10).map(|i| ds.find(i)).collect();
    roots.sort_unstable();
    roots.dedup();
    put(&format!("{:?} {}\n", joined, roots.len()));
    let collatz: Vec<u64> = Gen { cur: Some(27 * n), step: |&x: &u64| if x == 1 { None } else if x % 2 == 0 { Some(x / 2) } else { Some(3 * x + 1) } }.collect();
    let fib: Vec<(u64, u64)> = Gen { cur: Some((0u64, 1u64)), step: |&(a, b): &(u64, u64)| if b > 100 { None } else { Some((b, a + b)) } }.collect();
    put(&format!("{} {:?} {:?}\n", collatz.len(), collatz.iter().max(), fib.iter().map(|p| p.0).collect::<Vec<_>>()));
    let mut v: Vec<i32> = (1..=12).collect();
    for x in v.iter_mut() { *x *= *x; }
    {
        let (a, b) = v.split_at_mut(6);
        a[0] += b[5];
        b.swap(0, 5);
    }
    v.rotate_left(3);
    let sums: Vec<i32> = v.chunks_exact(5).map(|c| c.iter().sum()).collect();
    let rem = v.chunks_exact(5).remainder().to_vec();
    let mut w = Vec::new();
    w.extend_from_slice(&v[..4]);
    let dr: Vec<i32> = v.drain(2..7).collect();
    put(&format!("{:?} {:?} {:?} {:?} {:?} {:?}\n", v, sums, rem, w, dr, d.iter().flatten().sum::<u64>()));
    (d[4].unwrap_or(0) + collatz.len() as u64 + roots.len() as u64) as i32
}

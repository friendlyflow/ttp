// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: slices: split_first/split_last, chunks_mut and iter_mut over rows,
// concat and join of Vec<Vec<T>> and of strs, to_vec, contains and
// starts_with on slices, binary_search_by, partition_point, copy_from_slice,
// fill, swap_with_slice, reverse, select_nth_unstable, sort of floats with
// total_cmp, a stable sort seen by equal keys, rsplit/splitn of slices,
// sort of strings, a game of life on Vec<Vec<bool>>, a quicksort and a
// merge sort of our own over &mut [T].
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

fn qsort<T: PartialOrd + Copy>(v: &mut [T]) {
    if v.len() <= 1 { return; }
    let last = v.len() - 1;
    v.swap(v.len() / 2, last);
    let mut s = 0;
    for i in 0..last { if v[i] < v[last] { v.swap(i, s); s += 1; } }
    v.swap(s, last);
    let (a, b) = v.split_at_mut(s);
    qsort(a); qsort(&mut b[1..]);
}
fn msort<T: Ord + Clone>(v: &[T]) -> Vec<T> {
    if v.len() <= 1 { return v.to_vec(); }
    let (a, b) = v.split_at(v.len() / 2);
    let (a, b) = (msort(a), msort(b));
    let (mut i, mut j, mut out) = (0, 0, Vec::with_capacity(v.len()));
    while i < a.len() && j < b.len() { if a[i] <= b[j] { out.push(a[i].clone()); i += 1; } else { out.push(b[j].clone()); j += 1; } }
    out.extend_from_slice(&a[i..]); out.extend_from_slice(&b[j..]);
    out
}
fn life(g: &Vec<Vec<bool>>) -> Vec<Vec<bool>> {
    let (h, w) = (g.len() as i32, g[0].len() as i32);
    (0..h).map(|y| (0..w).map(|x| {
        let n = (-1..=1).flat_map(|dy| (-1..=1).map(move |dx| (dy, dx))).filter(|&(dy, dx)| (dy, dx) != (0, 0))
            .filter(|&(dy, dx)| g[((y + dy + h) % h) as usize][((x + dx + w) % w) as usize]).count();
        n == 3 || (n == 2 && g[y as usize][x as usize])
    }).collect()).collect()
}
fn show(g: &[Vec<bool>]) -> String { g.iter().map(|r| r.iter().map(|&c| if c { '#' } else { '.' }).collect::<String>()).collect::<Vec<_>>().join("/") }

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let a = [5, 3, 8, 1, 9, 2];
    let (f, rest) = a.split_first().unwrap();
    let (l, init) = a.split_last().unwrap();
    put(&format!("{} {:?} {} {:?} {} {}\n", f, rest, l, init, a.contains(&9), a.starts_with(&[5, 3])));
    let mut m = alloc::vec![0i32; 12];
    for (r, row) in m.chunks_mut(4).enumerate() { for (c, x) in row.iter_mut().enumerate() { *x = (r * 10 + c) as i32 * argc; } }
    let rows: Vec<Vec<i32>> = m.chunks(4).map(|c| c.to_vec()).collect();
    put(&format!("{:?} {:?} {:?}\n", rows.concat().len(), rows.join(&-1)[3..6].to_vec(), [["a", "b"].concat(), ["x", "y", "z"].join("-")]));
    let s = [1, 3, 5, 7, 9, 11];
    let bs = s.binary_search_by(|x| x.cmp(&7));
    let bn = s.binary_search_by(|x| x.cmp(&4));
    let pp = s.partition_point(|&x| x < 6);
    put(&format!("{:?} {:?} {}\n", bs, bn, pp));
    let mut b = [0u8; 8];
    b[..3].copy_from_slice(&[7, 8, 9]);
    b[5..].fill(argc as u8 * 4);
    let (x, y) = b.split_at_mut(4);
    x.swap_with_slice(y);
    b[1..7].reverse();
    put(&format!("{:?}\n", b));
    let mut v = alloc::vec![9, 1, 8, 2, 7, 3, 6, 4, 5];
    let (_, med, _) = v.select_nth_unstable(4);
    let med = *med;
    let mut fl = alloc::vec![2.5f64, -0.0, 0.0, -7.5, 1e10, 3.25];
    fl.sort_by(|a, b| a.total_cmp(b));
    let mut st = alloc::vec![(2, 'a'), (1, 'b'), (2, 'c'), (1, 'd'), (0, 'e')];
    st.sort_by_key(|p| p.0);
    put(&format!("{} {:?} {:?}\n", med, fl, st));
    let d = [1, 0, 2, 3, 0, 4, 0, 0, 5];
    let sp: Vec<&[i32]> = d.split(|&x| x == 0).collect();
    let rs: Vec<&[i32]> = d.rsplit(|&x| x == 0).take(2).collect();
    let sn: Vec<&[i32]> = d.splitn(3, |&x| x == 0).collect();
    put(&format!("{:?} {:?} {:?}\n", sp, rs, sn));
    let mut ws = alloc::vec!["pear", "Apple", "fig", "apple", "banana"];
    ws.sort();
    let mut wl = ws.clone(); wl.sort_by_key(|w| (w.len(), w.to_lowercase()));
    put(&format!("{:?} {:?}\n", ws, wl));
    let mut q = alloc::vec![33, -4, 17, 0, 99, 17, -50, 8];
    qsort(&mut q);
    let ms = msort(&["kiwi", "date", "apple", "fig", "cherry"]);
    put(&format!("{:?} {:?}\n", q, ms));
    let mut g: Vec<Vec<bool>> = alloc::vec![alloc::vec![false; 6]; 6];
    for &(y, x) in &[(0, 1), (1, 2), (2, 0), (2, 1), (2, 2)] { g[y][x] = true; }
    for _ in 0..4 { g = life(&g); }
    put(&format!("{}\n", show(&g)));
    med + q[0]
}

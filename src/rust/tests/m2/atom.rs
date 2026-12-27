// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M2: Arc and atomics: Arc<AtomicUsize> shared by clones, fetch_add,
// fetch_sub, fetch_max, fetch_min, compare_exchange (both outcomes), swap,
// AtomicBool, Arc::try_unwrap, Arc<Mutex-like spin lock>, Arc::get_mut.
#![no_std]
#![no_main]

extern crate alloc;
use alloc::format;
use alloc::sync::Arc;
use core::sync::atomic::{AtomicBool, AtomicI64, AtomicU32, AtomicUsize, Ordering};
use core::cell::UnsafeCell;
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

struct Spin<T> { held: AtomicBool, v: UnsafeCell<T> }
unsafe impl<T: Send> Sync for Spin<T> {}
impl<T> Spin<T> {
    fn with<R>(&self, f: impl FnOnce(&mut T) -> R) -> R {
        while self.held.compare_exchange(false, true, Ordering::Acquire, Ordering::Relaxed).is_err() {}
        let r = f(unsafe { &mut *self.v.get() });
        self.held.store(false, Ordering::Release);
        r
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn main(argc: i32, _argv: *const *const u8) -> i32 {
    let n = Arc::new(AtomicUsize::new(argc as usize));
    let m = Arc::clone(&n);
    m.fetch_add(10, Ordering::SeqCst);
    n.fetch_sub(3, Ordering::Relaxed);
    let peak = AtomicI64::new(-5);
    for x in [3i64, -9, 12, 7] {
        peak.fetch_max(x, Ordering::AcqRel);
    }
    let low = AtomicU32::new(100);
    for x in [40u32, 70, 25, 90] {
        low.fetch_min(x, Ordering::AcqRel);
    }
    let ok = n.compare_exchange(8, 80, Ordering::SeqCst, Ordering::SeqCst);
    let bad = n.compare_exchange(8, 99, Ordering::SeqCst, Ordering::SeqCst);
    let old = n.swap(5, Ordering::SeqCst);
    put(&format!("{:?} {:?} {} {} {} {}\n", ok, bad, old, peak.load(Ordering::SeqCst), low.load(Ordering::SeqCst), Arc::strong_count(&n)));
    drop(m);
    let v = Arc::try_unwrap(n).map(|a| a.into_inner()).unwrap_or(0);
    let lock = Arc::new(Spin { held: AtomicBool::new(false), v: UnsafeCell::new(Vec::<u32>::new()) });
    let l2 = lock.clone();
    for i in 0..5 { l2.with(|v| v.push(i * argc as u32)); }
    let len = lock.with(|v| { v.push(100); v.len() });
    drop(l2);
    let mut solo = Arc::new(String::from("solo"));
    Arc::get_mut(&mut solo).unwrap().push_str("!");
    put(&format!("{} {} {}\n", v, len, solo));
    (v + len) as i32
}

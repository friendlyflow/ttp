// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: threads under std (glibc's pthread_create and pthread_join, futex):
// spawn and join with a result, a Builder's name, Arc<Mutex>, an mpsc
// channel, thread::scope borrowing the stack, atomics, a Condvar, an
// RwLock, OnceLock, thread_local! (each thread its own), park/unpark.
use std::cell::Cell;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::mpsc;
use std::sync::{Arc, Condvar, Mutex, OnceLock, RwLock};
use std::thread;

thread_local! {
    static MINE: Cell<u32> = const { Cell::new(0) };
}
static HITS: AtomicUsize = AtomicUsize::new(0);
static ONCE: OnceLock<String> = OnceLock::new();

fn main() {
    let h = thread::spawn(|| (1..=10u64).product::<u64>());
    println!("10! = {}", h.join().unwrap());

    let b = thread::Builder::new().name("worker-7".into());
    let n = b.spawn(|| thread::current().name().map(|s| s.to_string())).unwrap().join().unwrap();
    println!("name {:?}, main's {:?}", n, thread::current().name());

    let total = Arc::new(Mutex::new(0u64));
    let hs: Vec<_> = (0..4u64)
        .map(|i| {
            let t = Arc::clone(&total);
            thread::spawn(move || {
                for k in 0..1000 {
                    *t.lock().unwrap() += i * k;
                }
                HITS.fetch_add(1, Ordering::SeqCst);
            })
        })
        .collect();
    for h in hs {
        h.join().unwrap();
    }
    println!("total {} hits {}", *total.lock().unwrap(), HITS.load(Ordering::SeqCst));

    let (tx, rx) = mpsc::channel();
    for id in 0..3u32 {
        let tx = tx.clone();
        thread::spawn(move || {
            for j in 0..3 {
                tx.send(id * 10 + j).unwrap();
            }
        });
    }
    drop(tx);
    let mut got: Vec<u32> = rx.iter().collect();
    got.sort();
    println!("{:?}", got);

    let mut data = vec![1u32, 2, 3, 4, 5, 6];
    thread::scope(|s| {
        let (a, b) = data.split_at_mut(3);
        s.spawn(move || a.iter_mut().for_each(|x| *x *= 10));
        s.spawn(move || b.iter_mut().for_each(|x| *x += 100));
    });
    println!("{:?}", data);

    let pair = Arc::new((Mutex::new(false), Condvar::new()));
    let p2 = Arc::clone(&pair);
    let w = thread::spawn(move || {
        let (m, c) = &*p2;
        *m.lock().unwrap() = true;
        c.notify_one();
    });
    let (m, c) = &*pair;
    let mut ready = m.lock().unwrap();
    while !*ready {
        ready = c.wait(ready).unwrap();
    }
    drop(ready);
    w.join().unwrap();
    println!("condvar ready");

    let rw = Arc::new(RwLock::new(vec![1, 2]));
    let r2 = Arc::clone(&rw);
    thread::spawn(move || r2.write().unwrap().push(3)).join().unwrap();
    println!("rwlock {:?} len {}", *rw.read().unwrap(), rw.read().unwrap().len());

    MINE.with(|c| c.set(5));
    let other = thread::spawn(|| {
        MINE.with(|c| c.set(c.get() + 1));
        MINE.with(|c| c.get())
    })
    .join()
    .unwrap();
    println!("thread local: main {} other {}", MINE.with(|c| c.get()), other);

    let s = thread::scope(|s| {
        let a = s.spawn(|| ONCE.get_or_init(|| "first".to_string()).clone());
        a.join().unwrap()
    });
    println!("once {} {}", s, ONCE.get_or_init(|| "second".to_string()));

    let parked = thread::spawn(|| {
        thread::park();
        "unparked"
    });
    parked.thread().unpark();
    println!("{}", parked.join().unwrap());
    println!("parallelism known: {}", thread::available_parallelism().is_ok());
}

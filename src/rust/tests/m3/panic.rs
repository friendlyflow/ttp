// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: a panic under std: a hook (Box<dyn Fn>) that prints the panic's
// message and place on stdout, then panic=abort's abort (SIGABRT: qemu's
// exit 134).
fn main() {
    std::panic::set_hook(Box::new(|info| println!("hook: {}", info)));
    println!("before");
    let v: Vec<i32> = vec![1, 2];
    let i = std::hint::black_box(3);
    println!("{}", v[i]);
}

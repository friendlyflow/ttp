// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: std from its THIR: rustc's main (std's lang_start), println! on
// stdout's lock and its buffer, eprintln!, a String and a Vec, env::args,
// the exit status by process::exit.
fn main() {
    println!("hello from std");
    eprintln!("hello on stderr");
    let v: Vec<u32> = (1..=5).collect();
    let s: String = v.iter().map(|x| x.to_string()).collect::<Vec<_>>().join(",");
    println!("{} = {}", s, v.iter().sum::<u32>());
    // glibc's argc and argv, through std's .init_array function
    println!("{} arg", std::env::args().count());
    std::process::exit(3);
}

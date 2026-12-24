// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// compiler_builtins, empty: rustc puts `extern crate compiler_builtins` in
// every #![no_std] crate. The real one is LLVM's helpers (memcpy, the u128
// divisions ...), which ffrx does not translate (design 3.1): a program in
// ff takes them from glibc and libgcc.ff, rustc's from glibc and libgcc.
#![feature(no_core, compiler_builtins)]
#![allow(internal_features)]
#![compiler_builtins]
#![no_core]

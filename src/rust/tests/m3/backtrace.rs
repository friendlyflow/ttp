// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: an error that carries a std::backtrace::Backtrace, made as anyhow
// makes one (anyhow::Error::msg, ext_context: rg's errors), but by
// force_capture, so no RUST_BACKTRACE is needed: the walk of the stack
// calls _Unwind_Backtrace and, for each frame, libgcc's
// _Unwind_FindEnclosingFunction. Only what is the same from build to build
// is printed: the status and that there are frames, no addresses.
#![feature(backtrace_frames)]
use std::backtrace::{Backtrace, BacktraceStatus};

struct Error {
    msg: String,
    bt: Backtrace,
}

#[inline(never)]
fn check(n: u32) -> Result<u32, Error> {
    if n > 2 {
        Err(Error { msg: format!("too big: {}", n), bt: Backtrace::force_capture() })
    } else {
        Ok(n * 10)
    }
}

#[inline(never)]
fn outer(n: u32) -> Result<u32, Error> {
    let v = check(n)?;
    Ok(v + 1)
}

fn main() {
    for n in [1, 5] {
        match outer(n) {
            Ok(v) => println!("{}: ok {}", n, v),
            Err(e) => {
                let captured = e.bt.status() == BacktraceStatus::Captured;
                println!("{}: {} (captured {}, frames {})", n, e.msg, captured, if e.bt.frames().is_empty() { "none" } else { "some" });
            }
        }
    }
}

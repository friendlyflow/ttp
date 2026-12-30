// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: environment variables under std: set_var and remove_var (glibc's
// setenv and unsetenv under std's ENV_LOCK), var and var_os (getenv), the
// errors NotPresent and NotUnicode, vars() over environ, env::consts.
use std::env;
use std::ffi::OsStr;
use std::os::unix::ffi::OsStrExt;

fn main() {
    println!("PATH set: {}", env::var("PATH").is_ok());
    println!("missing: {:?} {:?}", env::var("FFRX_T_NONE"), env::var_os("FFRX_T_NONE"));
    unsafe {
        env::set_var("FFRX_T_A", "one");
        env::set_var("FFRX_T_B", "two=2");
        env::set_var("FFRX_T_C", OsStr::from_bytes(b"bad\xffbyte"));
    }
    println!("a = {:?}, b = {:?}", env::var("FFRX_T_A"), env::var("FFRX_T_B"));
    println!("c = {:?} ({} bytes)", env::var("FFRX_T_C").is_err(), env::var_os("FFRX_T_C").map_or(0, |v| v.len()));
    match env::var("FFRX_T_C") {
        Err(env::VarError::NotUnicode(v)) => println!("not unicode: {:?}", v.as_bytes()),
        other => println!("unexpected: {:?}", other),
    }
    unsafe { env::set_var("FFRX_T_A", "uno") };
    let mut mine: Vec<(String, String)> = env::vars_os()
        .filter_map(|(k, v)| {
            let k = k.into_string().ok()?;
            if k.starts_with("FFRX_T_") { Some((k, v.to_string_lossy().into_owned())) } else { None }
        })
        .collect();
    mine.sort();
    println!("{:?}", mine);
    unsafe { env::remove_var("FFRX_T_B") };
    println!("b removed: {:?}", env::var("FFRX_T_B"));
    println!("{} {} {}", env::consts::OS, env::consts::FAMILY, env::consts::EXE_SUFFIX.is_empty());
    let n = env::vars_os().filter(|(k, _)| k.as_bytes().starts_with(b"FFRX_T_")).count();
    std::process::exit(n as i32);
}

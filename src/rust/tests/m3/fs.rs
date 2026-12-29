// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: std::fs under TMPDIR (the make sets it to the test's build folder):
// create_dir_all, File::create and write_all, OpenOptions' append, read
// and read_to_string, metadata, a BufReader's lines, seek, read_dir,
// rename, copy, permissions, the NotFound error, remove_file and
// remove_dir_all (glibc's open, read, write, lseek, statx, getdents64,
// renameat, unlinkat ...).
use std::fs::{self, File, OpenOptions};
use std::io::{self, BufRead, BufReader, Read, Seek, SeekFrom, Write};
use std::os::unix::fs::PermissionsExt;

fn main() -> io::Result<()> {
    let dir = std::env::temp_dir().join(format!("fs-{}", std::process::id()));
    let sub = dir.join("a").join("b");
    fs::create_dir_all(&sub)?;
    let p = sub.join("notes.txt");
    {
        let mut f = File::create(&p)?;
        f.write_all(b"alpha\nbeta\n")?;
        writeln!(f, "gamma {}", 3)?;
    }
    let mut f = OpenOptions::new().append(true).open(&p)?;
    f.write_all(b"delta\n")?;
    drop(f);
    let m = fs::metadata(&p)?;
    println!("len {} file {} dir {}", m.len(), m.is_file(), m.is_dir());
    let text = fs::read_to_string(&p)?;
    println!("{:?}", text);
    let r = BufReader::new(File::open(&p)?);
    let lens: Vec<usize> = r.lines().map(|l| l.map(|s| s.len())).collect::<Result<_, _>>()?;
    println!("line lengths {:?}", lens);
    let mut f = File::open(&p)?;
    f.seek(SeekFrom::Start(6))?;
    let mut four = [0u8; 4];
    f.read_exact(&mut four)?;
    println!("at 6: {:?}, end at {}", std::str::from_utf8(&four).unwrap(), f.seek(SeekFrom::End(0))?);
    fs::write(dir.join("a").join("one.bin"), [1u8, 2, 3])?;
    fs::copy(&p, dir.join("a").join("copy.txt"))?;
    fs::rename(dir.join("a").join("one.bin"), dir.join("a").join("two.bin"))?;
    let mut names: Vec<String> = fs::read_dir(dir.join("a"))?
        .map(|e| e.map(|e| {
            let k = if e.file_type().map(|t| t.is_dir()).unwrap_or(false) { "/" } else { "" };
            format!("{}{}", e.file_name().to_string_lossy(), k)
        }))
        .collect::<Result<_, _>>()?;
    names.sort();
    println!("{:?}", names);
    println!("two.bin {:?}", fs::read(dir.join("a").join("two.bin"))?);
    let mut perm = fs::metadata(&p)?.permissions();
    perm.set_mode(0o640);
    fs::set_permissions(&p, perm)?;
    println!("mode {:o} readonly {}", fs::metadata(&p)?.permissions().mode() & 0o777, fs::metadata(&p)?.permissions().readonly());
    match File::open(dir.join("missing")) {
        Err(e) => println!("missing: {:?} / {}", e.kind(), e),
        Ok(_) => println!("missing: opened"),
    }
    fs::remove_file(dir.join("a").join("copy.txt"))?;
    println!("copy exists {}", dir.join("a").join("copy.txt").exists());
    fs::remove_dir_all(&dir)?;
    println!("dir exists {}", dir.exists());
    Ok(())
}

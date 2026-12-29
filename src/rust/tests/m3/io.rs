// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3: std::io: Read, BufRead and Write over a Cursor and a &[u8], lines
// and split, a BufWriter on stdout's lock, io::copy, write! and writeln!,
// stdout's flush, io::Error from an OS error (glibc's strerror_r) and its
// kind, a custom error, the Read and Write of a Vec and a slice.
use std::io::{self, BufRead, BufReader, BufWriter, Cursor, Read, Seek, SeekFrom, Write};

fn main() -> io::Result<()> {
    let text = "first line\nsecond, with commas\n\nlast without newline";
    let r = BufReader::new(text.as_bytes());
    for (i, l) in r.lines().enumerate() {
        println!("{}: {:?}", i, l?);
    }
    let mut c = Cursor::new(Vec::new());
    writeln!(c, "{} + {} = {}", 2, 3, 2 + 3)?;
    c.write_all(b"raw bytes\n")?;
    c.seek(SeekFrom::Start(4))?;
    let mut rest = String::new();
    c.read_to_string(&mut rest)?;
    println!("after seek: {:?}, at {}", rest, c.position());
    let parts: Vec<Vec<u8>> = Cursor::new(b"a,bb,,ccc").split(b',').collect::<Result<_, _>>()?;
    println!("split: {:?}", parts);
    let mut buf = [0u8; 4];
    let mut sl: &[u8] = b"abcdefg";
    let n = sl.read(&mut buf)?;
    println!("read {} {:?}, left {:?}", n, &buf[..n], sl);
    println!("exact: {:?}", sl.read_exact(&mut buf).map_err(|e| e.kind()));
    let mut out = [0u8; 5];
    let mut w: &mut [u8] = &mut out;
    let m = w.write(b"0123456789")?;
    println!("wrote {} {:?}", m, out);
    {
        let so = io::stdout();
        let mut bw = BufWriter::new(so.lock());
        for i in 0..3 {
            write!(bw, "[{}]", i)?;
        }
        writeln!(bw)?;
        let k = io::copy(&mut "copied through io::copy\n".as_bytes(), &mut bw)?;
        writeln!(bw, "{} bytes copied", k)?;
        bw.flush()?;
    }
    let e = io::Error::from_raw_os_error(2);
    println!("{} / {:?} / {:?}", e, e.kind(), e.raw_os_error());
    let e2 = io::Error::new(io::ErrorKind::InvalidData, "bad header");
    println!("{} / {:?}", e2, e2.kind());
    io::stdout().flush()?;
    eprintln!("on stderr");
    Err(io::Error::other("main's error"))
}

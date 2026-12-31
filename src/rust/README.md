# Rust in ff

This folder holds ttp's Rust layer. Rust programs are compiled to the C layer
of the ff language, and ttpc compiles that C layer like any other ff tree.

## What it is

ffrx (in `ffrx/`) is a driver of rustc 1.99.1, the rustc that the flake pins
as `RUST_FFRX` (it is there inside `nix develop`). rustc does the parsing,
name resolution, type checking, trait solving and monomorphisation. ffrx
keeps the THIR of each body, the typed tree rustc builds before MIR, and
lowers it to the C layer:

- A library crate (core, alloc, std, or a dependency) leaves its THIR in a
  store next to its rlib.
- A program writes all of its instances, from its own crate and from the
  stores, as one ff tree.
- ttpc compiles that tree for riscv64, x86_64, aarch64 or arm, against glibc
  in ff.

Panics abort (`-Cpanic=abort`), and overflow checks are off, as in
ripgrep's release profile. ffrx writes bounds checks and division checks.

Drops follow Rust's rules. A place whose parts were moved out drops only
the parts that are left. A move on one branch, or in a loop, gets a drop
flag.

## The tests

The tests are in `tests/`, one folder per milestone:

- `m0`: `#![no_core]` programs with a small core of their own (`tests/mini`)
- `m1`: more of the language (consts, labeled loops, let else, arrays by
  value, bodies from another crate's store), still on that small core
- `m1c`: core itself, lowered from its THIR
- `m2`: alloc and core, with a `#[global_allocator]`
- `m3`: std

rustc itself is the reference. Each test is built by rustc, linked
statically against the target's glibc and run under qemu. What it prints
and its exit status are the test's `.expect` file (or
`NAME.<target>.expect` where a target differs). The ff check builds the
same test through ffrx and ttpc and must give the same output.

Run them inside `nix develop`, from this folder. Heavy steps take a slot
of their own, with a memory cap and a time limit.

- `make ffrx` builds ffrx.
- `make ref-check GTARGET=x86_64 M=m3` runs rustc's programs against
  their expects.
- `make ff-check GTARGET=x86_64 M=m3` runs the same tests through ff.
- `TESTS="m3/boxmove m3/arrret"` limits a check to those tests.
- `make expect T=m3/NAME` writes a new test's expect from rustc's program.
- `make all-ref-check` and `make all-ff-check` cover the four targets.
- `make tree-check` compares ffrx's tree with `tests/mN/NAME.tree` where
  one exists.

`FFRX_STUBS=1` turns a function ffrx cannot lower yet into a stub that
prints `ffrx stub: NAME` and aborts. It is meant for development on large
programs; ff-check refuses to run with it set.

## Known gaps

- cpuid and xgetbv read as all zero on x86_64. So std's feature detection
  finds nothing beyond the SSE2 baseline, and the searches that need SSSE3
  or AVX2 (aho-corasick's Teddy, memchr's AVX2 paths) are never chosen.
  `rg --version` lists the features it found, so its output differs from
  rustc's build. The fix is a real cpuid in a small asm function, together
  with the SSSE3 and AVX2 operations that detection would then reach.
- Inline asm is lowered only when its template is nothing but comments (a
  compiler barrier): its inputs are evaluated, and its memory clobber
  becomes a fence that ttpc does not move stores across. Any other asm
  template is still out of reach.
- Not every SIMD operation is lowered. Integer lane arithmetic, shifts,
  compares, casts, saturating add and sub and the or, and and xor
  reductions are done. Shuffles such as pshufb, and LLVM intrinsics other
  than prefetch, are not.
- An array whose elements need a drop cannot yet be passed by value, and
  a binding cannot yet move out of such an array in place. aho-corasick's
  Teddy builders hit this on x86_64.
- A promoted constant inside a generic function of a dependency is not
  always found (zmij's `&RangeInclusive<i32>`).
- `_Unwind_FindEnclosingFunction` has no body: unwinding is not
  supported, since panics abort.
- 128-bit integer operators on arm are partly missing.
- Programs are large: ripgrep is about 60 MB through ff, against 6.5 MB
  from rustc.
- ffrx checks the tree it writes (ffrx/check.rs) before it writes it: an
  operator with an operand missing, a call of one of the tree's functions
  with the wrong number of arguments, an array with more values than its
  length. A wrong node stops ffrx with the Rust function's name and the
  node. `make break-check` shows that it stops on each. The check knows
  shapes only: an array of one element declared from another array's
  place looks right to it.

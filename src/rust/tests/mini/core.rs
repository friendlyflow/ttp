// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// mini: the language items M0's tests need, in place of core (#![no_core]),
// and a little output through glibc's write and exit. A test takes it as
//   #[path = "../mini/core.rs"] mod mini;  use mini::*;

#![allow(dead_code, unused)]

#[lang = "pointee_sized"] pub trait PointeeSized {}
#[lang = "meta_sized"] pub trait MetaSized: PointeeSized {}
#[lang = "sized"] pub trait Sized: MetaSized {}
#[lang = "copy"] pub trait Copy {}
#[lang = "clone"] pub trait Clone: Sized { fn clone(&self) -> Self; }
#[lang = "legacy_receiver"] pub trait LegacyReceiver {}
impl<T: PointeeSized> LegacyReceiver for &T {}
impl<T: PointeeSized> LegacyReceiver for &mut T {}
#[lang = "unsize"] pub trait Unsize<T: PointeeSized>: PointeeSized {}
#[lang = "coerce_unsized"] pub trait CoerceUnsized<T: PointeeSized> {}
impl<'a, 'b: 'a, T: PointeeSized + Unsize<U>, U: PointeeSized> CoerceUnsized<&'a U> for &'b T {}
#[lang = "dispatch_from_dyn"] pub trait DispatchFromDyn<T> {}
impl<'a, T: PointeeSized + Unsize<U>, U: PointeeSized> DispatchFromDyn<&'a U> for &'a T {}
#[lang = "freeze"] pub unsafe auto trait Freeze {}
#[lang = "unpin"] pub auto trait Unpin {}
#[lang = "unsafe_unpin"] pub unsafe auto trait UnsafeUnpin {}
#[lang = "destruct"] pub trait Destruct {}
#[lang = "tuple_trait"] pub trait Tuple {}

macro_rules! copy { ($($t:ty)*) => { $(impl Copy for $t {})* } }
copy! { bool char u8 u16 u32 u64 usize i8 i16 i32 i64 isize }
impl<T: PointeeSized> Copy for &T {}
impl<T: PointeeSized> Copy for *const T {}
impl<T: PointeeSized> Copy for *mut T {}

macro_rules! binop {
    ($tr:ident $m:ident $lang:literal $op:tt; $($t:ty)*) => {
        #[lang = $lang] pub trait $tr<R = Self> { type Output; fn $m(self, r: R) -> Self::Output; }
        $(impl $tr for $t { type Output = $t; fn $m(self, r: $t) -> $t { self $op r } })*
    };
}
binop! { Add add "add" +; u8 u16 u32 u64 usize i8 i16 i32 i64 isize }
binop! { Sub sub "sub" -; u8 u16 u32 u64 usize i8 i16 i32 i64 isize }
binop! { Mul mul "mul" *; u8 u16 u32 u64 usize i8 i16 i32 i64 isize }
binop! { Div div "div" /; u8 u16 u32 u64 usize i8 i16 i32 i64 isize }
binop! { Rem rem "rem" %; u8 u16 u32 u64 usize i8 i16 i32 i64 isize }
binop! { Shr shr "shr" >>; u8 u16 u32 u64 usize }
binop! { Shl shl "shl" <<; u8 u16 u32 u64 usize }
binop! { BitAnd bitand "bitand" &; u8 u16 u32 u64 usize }
binop! { BitOr bitor "bitor" |; u8 u16 u32 u64 usize }
#[lang = "neg"] pub trait Neg { type Output; fn neg(self) -> Self::Output; }
impl Neg for i32 { type Output = i32; fn neg(self) -> i32 { -self } }
#[lang = "not"] pub trait Not { type Output; fn not(self) -> Self::Output; }
impl Not for bool { type Output = bool; fn not(self) -> bool { !self } }
#[lang = "add_assign"] pub trait AddAssign<R = Self> { fn add_assign(&mut self, r: R); }
impl AddAssign for u32 { fn add_assign(&mut self, r: u32) { *self += r } }
impl AddAssign for i32 { fn add_assign(&mut self, r: i32) { *self += r } }
impl AddAssign for usize { fn add_assign(&mut self, r: usize) { *self += r } }
#[lang = "sub_assign"] pub trait SubAssign<R = Self> { fn sub_assign(&mut self, r: R); }
impl SubAssign for u32 { fn sub_assign(&mut self, r: u32) { *self -= r } }
impl SubAssign for usize { fn sub_assign(&mut self, r: usize) { *self -= r } }
#[lang = "eq"] pub trait PartialEq<R: PointeeSized = Self>: PointeeSized { fn eq(&self, o: &R) -> bool; fn ne(&self, o: &R) -> bool { !self.eq(o) } }
macro_rules! eq { ($($t:ty)*) => { $(impl PartialEq for $t { fn eq(&self, o: &$t) -> bool { *self == *o } })* } }
eq! { bool char u8 u16 u32 u64 usize i8 i16 i32 i64 isize }
#[lang = "partial_ord"] pub trait PartialOrd<R: PointeeSized = Self>: PartialEq<R> + PointeeSized {
    fn lt(&self, o: &R) -> bool; fn le(&self, o: &R) -> bool; fn gt(&self, o: &R) -> bool; fn ge(&self, o: &R) -> bool;
}
macro_rules! ord { ($($t:ty)*) => { $(impl PartialOrd for $t {
    fn lt(&self, o: &$t) -> bool { *self < *o } fn le(&self, o: &$t) -> bool { *self <= *o }
    fn gt(&self, o: &$t) -> bool { *self > *o } fn ge(&self, o: &$t) -> bool { *self >= *o }
})* } }
ord! { char u8 u16 u32 u64 usize i8 i16 i32 i64 isize }

#[lang = "drop"] pub trait Drop { fn drop(&mut self); }
pub mod ptr {
    #[lang = "drop_glue"]
    pub(crate) unsafe fn drop_glue<T: super::PointeeSized>(_: &mut T) {}
}

#[lang = "fn_once"]
#[rustc_paren_sugar]
pub trait FnOnce<Args: Tuple> {
    #[lang = "fn_once_output"] type Output;
    extern "rust-call" fn call_once(self, args: Args) -> Self::Output;
}
#[lang = "fn_mut"]
#[rustc_paren_sugar]
pub trait FnMut<Args: Tuple>: FnOnce<Args> { extern "rust-call" fn call_mut(&mut self, args: Args) -> Self::Output; }
#[lang = "fn"]
#[rustc_paren_sugar]
pub trait Fn<Args: Tuple>: FnMut<Args> { extern "rust-call" fn call(&self, args: Args) -> Self::Output; }

#[lang = "index"] pub trait Index<I> { type Output: ?Sized; fn index(&self, i: I) -> &Self::Output; }
#[lang = "index_mut"] pub trait IndexMut<I>: Index<I> { fn index_mut(&mut self, i: I) -> &mut Self::Output; }
// rustc's typeck asks for these; its writeback makes [T] and [T; N] indexed by usize built in
impl<T> Index<usize> for [T] { type Output = T; fn index(&self, i: usize) -> &T { &self[i] } }
impl<T> IndexMut<usize> for [T] { fn index_mut(&mut self, i: usize) -> &mut T { &mut self[i] } }

pub mod intrinsics {
    #[rustc_intrinsic]
    pub const fn caller_location() -> &'static super::Location<'static>;
}

#[lang = "panic_location"]
pub struct Location<'a> { file: &'a str, line: u32, col: u32 }

unsafe extern "C" {
    pub fn write(fd: i32, buf: *const u8, n: usize) -> isize;
    pub fn exit(status: i32) -> !;
}

pub fn print(s: &str) {
    unsafe { write(1, s as *const str as *const u8, len(s)); }
}

// a str's length: the fat pointer's second word
#[repr(C)]
struct Raw { ptr: *const u8, len: usize }
impl Copy for Raw {}

pub fn len(s: &str) -> usize {
    unsafe { (*(&s as *const &str as *const Raw)).len }
}

pub fn print_u64(mut n: u64) {
    let mut buf = [0u8; 20];
    let mut i = 0;
    loop {
        buf[i] = b'0' + (n % 10) as u8;
        i += 1;
        n = n / 10;
        if n == 0 { break; }
    }
    while i > 0 {
        i -= 1;
        unsafe { write(1, &buf[i] as *const u8, 1); }
    }
}

pub fn print_i64(n: i64) {
    if n < 0 { print("-"); print_u64((0 - n) as u64); } else { print_u64(n as u64); }
}

#[lang = "panic_bounds_check"]
#[track_caller]
fn panic_bounds_check(index: usize, len: usize) -> ! {
    let l = intrinsics::caller_location();
    print("panicked at "); print(l.file); print(":"); print_u64(l.line as u64); print(":"); print_u64(l.col as u64);
    print(":\nindex out of bounds: the len is "); print_u64(len as u64);
    print(" but the index is "); print_u64(index as u64); print("\n");
    unsafe { exit(101) }
}

#[lang = "panic_const_div_by_zero"]
#[track_caller]
pub fn panic_const_div_by_zero() -> ! {
    let l = intrinsics::caller_location();
    print("panicked at "); print(l.file); print(":"); print_u64(l.line as u64); print(":"); print_u64(l.col as u64);
    print(":\nattempt to divide by zero\n");
    unsafe { exit(101) }
}

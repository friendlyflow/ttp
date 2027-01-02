// Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
// software under the GNU General Public License, version 3; no warranty.
//
// M3's library for m3/promoted: a generic function that borrows an
// associated const, as zmij::write::<Float> borrows Float::FIXED_DEC_EXP.
// rustc promotes the borrow to a static; across crates ffrx works it out
// at the instance. RangeInclusive<i32> has a bool and padding.
use std::ops::RangeInclusive;

pub trait Span {
    const SPAN: RangeInclusive<i32>;
}

pub struct Small;
pub struct Big;

impl Span for Small {
    const SPAN: RangeInclusive<i32> = -6..=12;
}

impl Span for Big {
    const SPAN: RangeInclusive<i32> = -5..=15;
}

// the borrow outlives the call: the promoted's static memory
#[inline(never)]
pub fn span<T: Span>() -> &'static RangeInclusive<i32> {
    &T::SPAN
}

// zmij's form: a method of the const through its borrow
#[inline(never)]
pub fn within<T: Span>(x: i32) -> bool {
    T::SPAN.contains(&x)
}

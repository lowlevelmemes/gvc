// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module math

const uvnan = u64(0x7FF8000000000001)
const uvinf = u64(0x7FF0000000000000)
const uvneginf = u64(0xFFF0000000000000)
const mask = 0x7FF
const shift = 64 - 11 - 1
const bias = 1023
const sign_mask = u64(1) << 63
const frac_mask = (u64(1) << shift) - u64(1)

// f64_bits returns the IEEE 754 binary representation of `f`.
@[inline]
pub fn f64_bits(f f64) u64 {
	return unsafe { *&u64(&f) }
}

// f64_from_bits returns the f64 whose IEEE 754 binary representation is `b`.
@[inline]
pub fn f64_from_bits(b u64) f64 {
	return unsafe { *&f64(&b) }
}

// f32_bits returns the IEEE 754 binary representation of `f`.
@[inline]
pub fn f32_bits(f f32) u32 {
	return unsafe { *&u32(&f) }
}

// f32_from_bits returns the f32 whose IEEE 754 binary representation is `b`.
@[inline]
pub fn f32_from_bits(b u32) f32 {
	return unsafe { *&f32(&b) }
}

// inf returns positive infinity if `sign` >= 0, negative infinity otherwise.
pub fn inf(sign int) f64 {
	return f64_from_bits(if sign >= 0 { uvinf } else { uvneginf })
}

// nan returns an IEEE 754 "not-a-number" value.
pub fn nan() f64 {
	return f64_from_bits(uvnan)
}

// is_nan reports whether `f` is a "not-a-number" value.
@[inline]
pub fn is_nan(f f64) bool {
	return f != f
}

// is_inf reports whether `f` is an infinity, according to `sign`:
// `sign` > 0 tests for +Inf, `sign` < 0 for -Inf, 0 for either.
pub fn is_inf(f f64, sign int) bool {
	return (sign >= 0 && f > max_f64) || (sign <= 0 && f < -max_f64)
}

// is_finite reports whether `f` is neither NaN nor an infinity.
pub fn is_finite(f f64) bool {
	return !is_nan(f) && !is_inf(f, 0)
}

// signbit reports whether `x` is negative or negative zero.
@[inline]
pub fn signbit(x f64) bool {
	return f64_bits(x) & sign_mask != 0
}

// copysign returns a value with the magnitude of `x` and the sign of `y`.
pub fn copysign(x f64, y f64) f64 {
	return f64_from_bits((f64_bits(x) & ~sign_mask) | (f64_bits(y) & sign_mask))
}

// normalize returns a normal number `y` and exponent `exp` with x == y * 2**exp.
pub fn normalize(x f64) (f64, int) {
	smallest_normal := 2.2250738585072014e-308
	if abs(x) < smallest_normal {
		return x * f64(u64(1) << 52), -52
	}
	return x, 0
}

// frexp breaks `f` into a normalized fraction and an integral power of two:
// f == frac * 2**exp, with the absolute value of frac in [0.5, 1).
pub fn frexp(f f64) (f64, int) {
	if f == 0 || is_inf(f, 0) || is_nan(f) {
		return f, 0
	}
	g, e0 := normalize(f)
	mut x := f64_bits(g)
	exp := e0 + int((x >> shift) & mask) - bias + 1
	x &= ~(u64(mask) << shift)
	x |= u64(-1 + bias) << shift
	return f64_from_bits(x), exp
}

// ldexp is the inverse of frexp: it returns frac * 2**exp.
fn ldexp_v(frac f64, exp int) f64 {
	if frac == 0 || is_inf(frac, 0) || is_nan(frac) {
		return frac
	}
	f, e0 := normalize(frac)
	mut e := exp + e0
	mut x := f64_bits(f)
	e += int((x >> shift) & mask) - bias
	if e < -1075 {
		return copysign(0, frac)
	}
	if e > 1023 {
		return if frac < 0 { inf(-1) } else { inf(1) }
	}
	mut m := 1.0
	if e < -1022 {
		e += 53
		m = 1.0 / f64(u64(1) << 53)
	}
	x &= ~(u64(mask) << shift)
	x |= u64(e + bias) << shift
	return m * f64_from_bits(x)
}

// ilogb returns the binary exponent of `x` as an integer.
pub fn ilogb(x f64) int {
	if x == 0 {
		return min_i32
	}
	if is_nan(x) || is_inf(x, 0) {
		return max_i32
	}
	g, e0 := normalize(x)
	return int((f64_bits(g) >> shift) & mask) - bias + e0
}

// logb returns the binary exponent of `x`.
pub fn logb(x f64) f64 {
	if x == 0 {
		return inf(-1)
	}
	if is_inf(x, 0) {
		return inf(1)
	}
	if is_nan(x) {
		return x
	}
	return f64(ilogb(x))
}

// scalbn returns x * 2**n.
pub fn scalbn(x f64, n int) f64 {
	return ldexp(x, n)
}

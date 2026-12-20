// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
//
// Module math provides basic constants and mathematical functions.  They are
// implemented in V (after the Go, Cephes and FreeBSD libraries), so that they
// also work in freestanding programs, without a C math library.
module math

fn C.__builtin_sqrt(x f64) f64
fn C.__builtin_sqrtf(x f32) f32
fn C.__builtin_fma(x f64, y f64, z f64) f64

const uvone = u64(0x3FF0000000000000)

// abs returns the absolute value of `a`.
@[inline]
pub fn abs[T](a T) T {
	return if a < 0 { -a } else { a }
}

// min returns the smaller of `a` and `b`.
@[inline]
pub fn min[T](a T, b T) T {
	return if a < b { a } else { b }
}

// max returns the larger of `a` and `b`.
@[inline]
pub fn max[T](a T, b T) T {
	return if a > b { a } else { b }
}

// clamp returns `x` limited to the range [`a`, `b`].
@[inline]
pub fn clamp[T](x T, a T, b T) T {
	if x < a {
		return a
	}
	if x > b {
		return b
	}
	return x
}

// sign returns 1.0 for positive `n`, -1.0 for negative `n`, and `n` itself
// for zeros and NaN.
pub fn sign(n f64) f64 {
	if is_nan(n) || n == 0 {
		return n
	}
	return copysign(1.0, n)
}

// signi returns 1 for positive `n`, -1 for negative `n` and 0 otherwise.
pub fn signi(n f64) int {
	if n > 0 {
		return 1
	}
	if n < 0 {
		return -1
	}
	return 0
}

// sqrt returns the square root of `a`.
@[inline]
pub fn sqrt(a f64) f64 {
	return C.__builtin_sqrt(a)
}

// sqrtf returns the square root of `a`.
@[inline]
pub fn sqrtf(a f32) f32 {
	return C.__builtin_sqrtf(a)
}

// fma returns x * y + z, computed with only one rounding.
@[inline]
pub fn fma(x f64, y f64, z f64) f64 {
	return C.__builtin_fma(x, y, z)
}

// modf returns the integer and fractional parts of `f`, both with the sign
// of `f`.
pub fn modf(f f64) (f64, f64) {
	if f < 1 {
		if f < 0 {
			i, fr := modf(-f)
			return -i, -fr
		}
		if f == 0 {
			return f, f
		}
		return 0.0, f
	}
	mut x := f64_bits(f)
	e := int((x >> shift) & mask) - bias
	if e < 52 {
		x &= ~((u64(1) << u64(52 - e)) - 1)
	}
	int_part := f64_from_bits(x)
	return int_part, f - int_part
}

// floor returns the greatest integer value less than or equal to `x`.
pub fn floor(x f64) f64 {
	if x == 0 || is_nan(x) || is_inf(x, 0) {
		return x
	}
	if x < 0 {
		d, fract := modf(-x)
		if fract != 0.0 {
			return -(d + 1)
		}
		return -d
	}
	d, _ := modf(x)
	return d
}

// ceil returns the least integer value greater than or equal to `x`.
pub fn ceil(x f64) f64 {
	return -floor(-x)
}

// trunc returns the integer value of `x`, rounded towards zero.
pub fn trunc(x f64) f64 {
	if x == 0 || is_nan(x) || is_inf(x, 0) {
		return x
	}
	d, _ := modf(x)
	return d
}

// round returns the nearest integer, rounding half away from zero.
pub fn round(x f64) f64 {
	mut bits := f64_bits(x)
	mut e := (bits >> shift) & mask
	if e < bias {
		bits &= sign_mask
		if e == bias - 1 {
			bits |= uvone
		}
	} else if e < bias + shift {
		half := u64(1) << (shift - 1)
		e -= bias
		bits += half >> e
		bits &= ~(frac_mask >> e)
	}
	return f64_from_bits(bits)
}

// round_to_even returns the nearest integer, rounding ties to even.
pub fn round_to_even(x f64) f64 {
	mut bits := f64_bits(x)
	mut e := (bits >> shift) & mask
	if e >= bias {
		if e >= bias + shift {
			return x
		}
		half_minus_ulp := (u64(1) << (shift - 1)) - 1
		e -= bias
		bits += (half_minus_ulp + ((bits >> (shift - e)) & 1)) >> e
		bits &= ~(frac_mask >> e)
	} else if e == bias - 1 && bits & frac_mask != 0 {
		bits = (bits & sign_mask) | uvone
	} else {
		bits &= sign_mask
	}
	return f64_from_bits(bits)
}

// round_sig rounds `x` to `sig_digits` digits after the decimal point.
pub fn round_sig(x f64, sig_digits int) f64 {
	if sig_digits <= 0 || sig_digits > 17 || is_nan(x) || is_inf(x, 0) {
		return round(x)
	}
	p := pow(10.0, f64(sig_digits))
	return round(x * p) / p
}

// fmod returns the floating-point remainder of x / y, with the sign of `x`.
pub fn fmod(x f64, y f64) f64 {
	if y == 0 || is_inf(x, 0) || is_nan(x) || is_nan(y) {
		return nan()
	}
	ay := abs(y)
	yfr, yexp := frexp(ay)
	mut r := if x < 0 { -x } else { x }
	for r >= ay {
		rfr, mut rexp := frexp(r)
		if rfr < yfr {
			rexp--
		}
		r = r - ldexp(ay, rexp - yexp)
	}
	return if x < 0 { -r } else { r }
}

// mod is fmod.
pub fn mod(x f64, y f64) f64 {
	return fmod(x, y)
}

// floor_div returns floor(x / y).
pub fn floor_div(x f64, y f64) f64 {
	return floor(x / y)
}

// floor_mod returns x - y * floor(x / y), which has the sign of `y`.
pub fn floor_mod(x f64, y f64) f64 {
	return x - y * floor(x / y)
}

// divide_truncated returns the quotient and remainder of `numer` / `denom`,
// rounding towards zero.
pub fn divide_truncated[T](numer T, denom T) DivResult[T] {
	return DivResult[T]{numer / denom, numer % denom}
}

// divide_euclid returns the quotient and remainder of `numer` / `denom`,
// with a non-negative remainder.
pub fn divide_euclid[T](numer T, denom T) DivResult[T] {
	mut q := numer / denom
	mut r := numer % denom
	if r < 0 {
		if denom > 0 {
			q = q - 1
			r = r + denom
		} else {
			q = q + 1
			r = r - denom
		}
	}
	return DivResult[T]{q, r}
}

// divide_floored returns the quotient and remainder of `numer` / `denom`,
// rounding towards negative infinity: the remainder has the sign of `denom`.
pub fn divide_floored[T](numer T, denom T) DivResult[T] {
	mut q := numer / denom
	mut r := numer % denom
	if (r > 0 && denom < 0) || (r < 0 && denom > 0) {
		q = q - 1
		r = r + denom
	}
	return DivResult[T]{q, r}
}

// modulo_euclid returns the non-negative remainder of `numer` / `denom`.
pub fn modulo_euclid[T](numer T, denom T) T {
	return divide_euclid(numer, denom).rem
}

// modulo_floored returns the remainder of `numer` / `denom` with the sign of
// `denom`.
pub fn modulo_floored[T](numer T, denom T) T {
	return divide_floored(numer, denom).rem
}

// gcd returns the greatest common divisor of `a` and `b`.
pub fn gcd(a_ i64, b_ i64) i64 {
	mut a := if a_ < 0 { -a_ } else { a_ }
	mut b := if b_ < 0 { -b_ } else { b_ }
	for b != 0 {
		a %= b
		if a == 0 {
			return b
		}
		b %= a
	}
	return a
}

// lcm returns the least common multiple of `a` and `b`.
pub fn lcm(a i64, b i64) i64 {
	if a == 0 {
		return a
	}
	res := a * (b / gcd(b, a))
	return if res < 0 { -res } else { res }
}

// egcd returns the gcd of `a` and `b` and the Bezout coefficients x and y,
// with a * x + b * y == gcd.
pub fn egcd(a i64, b i64) (i64, i64, i64) {
	mut old_r, mut r := a, b
	mut old_s, mut s := i64(1), i64(0)
	mut old_t, mut t := i64(0), i64(1)
	for r != 0 {
		quot := old_r / r
		old_r, r = r, old_r % r
		old_s, s = s, old_s - quot * s
		old_t, t = t, old_t - quot * t
	}
	return if old_r < 0 { -old_r } else { old_r }, old_s, old_t
}

// radians converts `degrees` to radians.
@[inline]
pub fn radians(degrees f64) f64 {
	return degrees * (pi / 180.0)
}

// degrees converts `radians` to degrees.
@[inline]
pub fn degrees(radians f64) f64 {
	return radians * (180.0 / pi)
}

// hypot returns sqrt(p * p + q * q), avoiding needless overflow and
// underflow.
pub fn hypot(x f64, y f64) f64 {
	if is_inf(x, 0) || is_inf(y, 0) {
		return inf(1)
	}
	if is_nan(x) || is_nan(y) {
		return nan()
	}
	mut p := abs(x)
	mut q := abs(y)
	if p < q {
		p, q = q, p
	}
	if p == 0 {
		return 0.0
	}
	q = q / p
	return p * sqrt(1 + q * q)
}

// cbrt returns the cube root of `a`.
pub fn cbrt(a f64) f64 {
	b1 := u64(715094163)
	b2 := u64(696219795)
	c := 5.42857142857142815906e-01
	d := -7.05306122448979611050e-01
	e_ := 1.41428571428571436819e+00
	f := 1.60714285714285720630e+00
	g := 3.57142857142857150787e-01
	smallest_normal := 2.22507385850720138309e-308
	mut x := a
	if x == 0 || is_nan(x) || is_inf(x, 0) {
		return x
	}
	mut sign_ := false
	if x < 0 {
		x = -x
		sign_ = true
	}
	mut t := f64_from_bits(f64_bits(x) / 3 + (b1 << 32))
	if x < smallest_normal {
		t = f64(u64(1) << 54)
		t *= x
		t = f64_from_bits(f64_bits(t) / 3 + (b2 << 32))
	}
	mut r := t * t / x
	mut s := c + r * t
	t *= g + f / (s + e_ + d / s)
	t = f64_from_bits((f64_bits(t) & (u64(0xFFFFFFFFC) << 28)) + (u64(1) << 30))
	s = t * t
	r = x / s
	w := t + t
	r = (r - t) / (w + r)
	t = t + t * r
	if sign_ {
		t = -t
	}
	return t
}

// factorial returns n!, as a float, for small `n`.
pub fn factorial(n f64) f64 {
	if n < 0 || is_nan(n) {
		return nan()
	}
	if n > 170 {
		return inf(1)
	}
	mut r := 1.0
	mut i := 2.0
	for i <= n {
		r *= i
		i += 1.0
	}
	return r
}

// powi returns `a` raised to the integer power `b`, for integers.
pub fn powi(a i64, b i64) i64 {
	if b < 0 {
		if a == 1 {
			return 1
		}
		if a == -1 {
			return if b & 1 == 0 { 1 } else { -1 }
		}
		return 0
	}
	mut r := i64(1)
	mut base := a
	mut e := b
	for e > 0 {
		if e & 1 == 1 {
			r *= base
		}
		base *= base
		e >>= 1
	}
	return r
}

// close reports whether `a` and `b` are equal within a small tolerance.
pub fn close(a f64, b f64) bool {
	return tolerance(a, b, 4e-16)
}

// alike reports whether `a` and `b` are the same value, NaNs and signed
// zeros included.
pub fn alike(a f64, b f64) bool {
	if is_nan(a) && is_nan(b) {
		return true
	}
	if a == b {
		return signbit(a) == signbit(b)
	}
	return false
}

// tolerance reports whether `a` and `b` are equal within the relative
// tolerance `e`.
pub fn tolerance(a f64, b f64, e f64) bool {
	if a == b {
		return true
	}
	mut d := a - b
	if d < 0 {
		d = -d
	}
	mut ee := e
	if b != 0 {
		ee = ee * b
		if ee < 0 {
			ee = -ee
		}
	}
	return d < ee
}

// veryclose reports whether `a` and `b` are equal within a very small
// tolerance.
pub fn veryclose(a f64, b f64) bool {
	return tolerance(a, b, 4e-16)
}

// count_digits returns the number of decimal digits of `number`.
pub fn count_digits(number i64) int {
	mut n := number
	if n == 0 {
		return 1
	}
	mut c := 0
	for n != 0 {
		n /= 10
		c++
	}
	return c
}

// digits returns the digits of `num` in base `base`, least significant
// first.
pub fn digits(num i64, params DigitParams) []int {
	base := params.base
	if base < 2 {
		panic('digits: Cannot find digits of n with base:${base}')
	}
	mut n := if num < 0 { -num } else { num }
	mut res := []int{}
	if n == 0 {
		res << 0
		return res
	}
	for n != 0 {
		res << int(n % base)
		n /= base
	}
	if num < 0 {
		res[res.len - 1] = -res[res.len - 1]
	}
	return if params.reverse { res.reverse() } else { res }
}

// mix linearly interpolates between `start` and `end`.
pub fn mix(start f64, end f64, t f64) f64 {
	return start + (end - start) * t
}

// log_factorial returns log(n!).
pub fn log_factorial(n f64) f64 {
	if n < 0 {
		return -max_f64
	}
	if n > 170 || n != floor(n) {
		return log_gamma(n + 1)
	}
	mut r := 0.0
	mut i := 2.0
	for i <= n {
		r += log(i)
		i += 1.0
	}
	return r
}


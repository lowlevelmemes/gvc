// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module math

fn C.erf(x f64) f64
fn C.erfc(x f64) f64
fn C.tgamma(x f64) f64
fn C.lgamma_r(x f64, sign &i32) f64
fn C.remainder(x f64, y f64) f64
fn C.floorf(x f32) f32
fn C.logf(x f32) f32
fn C.powf(x f32, y f32) f32
fn C.sinf(x f32) f32
fn C.cosf(x f32) f32
fn C.tanf(x f32) f32

// FloatClass is the kind of a float that classify returns.
pub enum FloatClass {
	nan
	infinite
	normal
	subnormal
	zero
}

// BezierPoint is a point of a Bézier curve.
pub struct BezierPoint {
pub mut:
	x f64
	y f64
}

// classify returns the kind of `x`: nan, infinite, zero, subnormal or
// normal.
pub fn classify(x f64) FloatClass {
	if is_nan(x) {
		return .nan
	}
	if is_inf(x, 0) {
		return .infinite
	}
	if x == 0 {
		return .zero
	}
	// The smallest normal f64, 2^-1022.
	if abs(x) < 2.2250738585072014e-308 {
		return .subnormal
	}
	return .normal
}

// dim returns `x - y` if it is positive, else 0, or NaN for a NaN.
pub fn dim(x f64, y f64) f64 {
	if is_nan(x) || is_nan(y) {
		return nan()
	}
	return if x - y <= 0 { 0 } else { x - y }
}

// ilog_b returns the binary exponent of `x`: min_i32 for 0, max_i32 for
// an infinity or NaN.
pub fn ilog_b(x f64) int {
	if x == 0 {
		return int(min_i32)
	}
	if is_nan(x) || is_inf(x, 0) {
		return int(max_i32)
	}
	_, e := frexp(x)
	return e - 1
}

// remainder returns the IEEE 754 remainder of `x` by `y`: x - n * y, with
// n the integer nearest to x / y, the even one in a tie.
pub fn remainder(x f64, y f64) f64 {
	$if freestanding {
		if is_nan(x) || is_nan(y) || y == 0 || is_inf(x, 0) {
			return nan()
		}
		if is_inf(y, 0) {
			return x
		}
		d := abs(y)
		mut r := abs(fmod(x, d))
		if r == 0 {
			return copysign(0.0, x)
		}
		if r > d - r || (r == d - r && abs(fmod(x, 2.0 * d)) > d) {
			r -= d
		}
		return if signbit(x) { -r } else { r }
	} $else {
		return C.remainder(x, y)
	}
}

// to_degrees returns `radians` in degrees.
pub fn to_degrees(radians f64) f64 {
	return radians * 180.0 / pi
}

// to_radians returns `degrees` in radians.
pub fn to_radians(degrees f64) f64 {
	return degrees * pi / 180.0
}

// is_power_of_two returns whether `n` is a power of two.
pub fn is_power_of_two(n u64) bool {
	return n != 0 && n & (n - 1) == 0
}

// next_power_of_two returns the smallest power of two that is at least
// `n`, 1 for 0, and 0 if it does not fit.
pub fn next_power_of_two(n u64) u64 {
	if n <= 1 {
		return 1
	}
	mut v := n - 1
	for s in [u64(1), 2, 4, 8, 16, 32] {
		v |= v >> s
	}
	return v + 1
}

// factoriali returns n!, 1 for n below 1, or -1 if it does not fit in an
// i64 (n above 20).
pub fn factoriali(n int) i64 {
	if n <= 0 {
		return 1
	}
	if n > 20 {
		return -1
	}
	mut f := i64(1)
	for i in 2 .. n + 1 {
		f *= i
	}
	return f
}

// sqrti returns the integer square root of `a`, rounded down.
pub fn sqrti(a i64) i64 {
	mut x := a
	mut q := i64(1)
	mut r := i64(0)
	for q <= x {
		if q > max_i64 >> 2 {
			// The next power of 4 does not fit: take the first step here.
			x -= q
			r = q
			break
		}
		q <<= 2
	}
	for q > 1 {
		q >>= 2
		t := x - r - q
		r >>= 1
		if t >= 0 {
			x = t
			r += q
		}
	}
	return r
}

// q_rsqrt returns an approximation of 1 / sqrt(x), by the fast inverse
// square root method, with two Newton steps.
pub fn q_rsqrt(x f64) f64 {
	half := 0.5 * x
	mut j := f64_from_bits(u64(0x5fe6eb50c7b537a9 - (i64(f64_bits(x)) >> 1)))
	j *= 1.5 - half * j * j
	j *= 1.5 - half * j * j
	return j
}

// aprox_sin returns an approximation of sin(a) for `a` from 0 to pi / 2,
// by a polynomial of degree 7.
pub fn aprox_sin(a f64) f64 {
	t := -2.67353392911981221e-2 + a * (2.08026600266304389e-2 + a * (-3.03996055049204407e-3 +
		a * 1.38235642404333740e-4))
	return 1.91059300966915117e-31 + a * (1.00086760103908896 + a * (-1.21276126894734565e-2 +
		a * (-1.38078780785773762e-1 + a * t)))
}

// aprox_cos returns an approximation of cos(a) for `a` from 0 to pi / 2,
// by a polynomial of degree 8.
pub fn aprox_cos(a f64) f64 {
	t := 2.8668384702547972e-2 + a * (7.3726485210586547e-3 + a * (-3.8510875386947414e-3 +
		a * (4.7196604604366623e-4 + a * -1.8776444013090451e-5)))
	return 9.9995999154986614e-1 + a * (1.2548995793001028e-3 + a * (-5.0648546280678015e-1 +
		a * (1.2942246466519995e-2 + a * t)))
}

// angle_diff returns the angle from `radian_a` to `radian_b`, from -pi to
// pi.
pub fn angle_diff(radian_a f64, radian_b f64) f64 {
	mut delta := fmod(radian_b - radian_a, tau)
	delta = fmod(delta + 1.5 * tau, tau)
	return delta - 0.5 * tau
}

// cubic_bezier_coords returns the point at `t`, from 0 to 1, of the cubic
// Bézier curve of the control points (x0, y0) to (x3, y3).
pub fn cubic_bezier_coords(t f64, x0 f64, x1 f64, x2 f64, x3 f64, y0 f64, y1 f64, y2 f64, y3 f64) BezierPoint {
	p0 := pow(1 - t, 3)
	p1 := 3 * t * pow(1 - t, 2)
	p2 := 3 * (1 - t) * pow(t, 2)
	p3 := pow(t, 3)
	return BezierPoint{p0 * x0 + p1 * x1 + p2 * x2 + p3 * x3, p0 * y0 + p1 * y1 + p2 * y2 +
		p3 * y3}
}

// cubic_bezier_a returns the point at `t` of the cubic Bézier curve of
// the four control points of `x` and `y`.  It panics unless they have
// four each.
pub fn cubic_bezier_a(t f64, x []f64, y []f64) BezierPoint {
	if x.len != 4 {
		panic('invalid x.len')
	}
	if y.len != 4 {
		panic('invalid y.len')
	}
	return cubic_bezier_coords(t, x[0], x[1], x[2], x[3], y[0], y[1], y[2], y[3])
}

// get_high_word returns the high 32 bits of `f`.
pub fn get_high_word(f f64) u32 {
	return u32(f64_bits(f) >> 32)
}

// with_set_high_word returns `f` with its high 32 bits replaced by `hi`.
pub fn with_set_high_word(f f64, hi u32) f64 {
	return f64_from_bits(f64_bits(f) & 0xffffffff | u64(hi) << 32)
}

// with_set_low_word returns `f` with its low 32 bits replaced by `lo`.
pub fn with_set_low_word(f f64, lo u32) f64 {
	return f64_from_bits(f64_bits(f) & 0xffffffff_00000000 | u64(lo))
}

// nextafter returns the next f64 after `x` towards `y`.
pub fn nextafter(x f64, y f64) f64 {
	if is_nan(x) || is_nan(y) {
		return nan()
	}
	if x == y {
		return x
	}
	if x == 0 {
		return copysign(f64_from_bits(1), y)
	}
	b := f64_bits(x)
	return f64_from_bits(if (y > x) == (x > 0) { b + 1 } else { b - 1 })
}

// nextafter32 returns the next f32 after `x` towards `y`.
pub fn nextafter32(x f32, y f32) f32 {
	if x != x || y != y {
		return f32(nan())
	}
	if x == y {
		return x
	}
	if x == 0 {
		return f32_from_bits(1 | if y < 0 { u32(0x80000000) } else { u32(0) })
	}
	b := f32_bits(x)
	return f32_from_bits(if (y > x) == (x > 0) { b + 1 } else { b - 1 })
}

// floorf returns the greatest integer not above `x`.
pub fn floorf(x f32) f32 {
	$if freestanding {
		return f32(floor(f64(x)))
	} $else {
		return C.floorf(x)
	}
}

// logf returns the natural logarithm of `x`.
pub fn logf(x f32) f32 {
	$if freestanding {
		return f32(log(f64(x)))
	} $else {
		return C.logf(x)
	}
}

// powf returns `a` to the power `b`.
pub fn powf(a f32, b f32) f32 {
	$if freestanding {
		return f32(pow(f64(a), f64(b)))
	} $else {
		return C.powf(a, b)
	}
}

// sinf returns the sine of `a` (in radians).
pub fn sinf(a f32) f32 {
	$if freestanding {
		return f32(sin(f64(a)))
	} $else {
		return C.sinf(a)
	}
}

// cosf returns the cosine of `a` (in radians).
pub fn cosf(a f32) f32 {
	$if freestanding {
		return f32(cos(f64(a)))
	} $else {
		return C.cosf(a)
	}
}

// tanf returns the tangent of `a` (in radians).
pub fn tanf(a f32) f32 {
	$if freestanding {
		return f32(tan(f64(a)))
	} $else {
		return C.tanf(a)
	}
}

// lanczos returns the Lanczos sum of `z` for gamma(z + 1), with g = 7,
// whose relative error is below 1e-15.
fn lanczos(z f64) f64 {
	c := [0.99999999999980993, 676.5203681218851, -1259.1392167224028, 771.32342877765313,
		-176.61502916214059, 12.507343278686905, -0.13857109526572012, 9.9843695780195716e-6,
		1.5056327351493116e-7]
	mut s := c[0]
	for i in 1 .. 9 {
		s += c[i] / (z + f64(i))
	}
	return s
}

// gamma returns the gamma function of `a`.
pub fn gamma(a f64) f64 {
	$if freestanding {
		if is_nan(a) || a == inf(-1) || (a <= 0 && a == floor(a)) {
			return if a == 0 { copysign(inf(1), a) } else { nan() }
		}
		if a < 0.5 {
			// The reflection formula.
			return pi / (sin(pi * a) * gamma(1 - a))
		}
		if a > 171.7 {
			return inf(1)
		}
		z := a - 1
		t := z + 7.5
		return sqrt(2 * pi) * pow(t, z + 0.5) * exp(-t) * lanczos(z)
	} $else {
		return C.tgamma(a)
	}
}

// log_gamma_sign returns the natural logarithm of the absolute value of
// gamma(a), and its sign, 1 or -1.
pub fn log_gamma_sign(a f64) (f64, int) {
	$if freestanding {
		if is_nan(a) {
			return a, 1
		}
		if is_inf(a, 0) || (a <= 0 && a == floor(a)) {
			return inf(1), 1
		}
		if a < 0.5 {
			s := sin(pi * a)
			l, _ := log_gamma_sign(1 - a)
			return log(pi / abs(s)) - l, if s < 0 { -1 } else { 1 }
		}
		z := a - 1
		t := z + 7.5
		return 0.5 * log(2 * pi) + (z + 0.5) * log(t) - t + log(lanczos(z)), 1
	} $else {
		if a == 0 {
			// The official module's sign, for -0 too.
			return inf(1), 1
		}
		mut sign := i32(1)
		v := C.lgamma_r(a, &sign)
		return v, int(sign)
	}
}

// log_gamma returns the natural logarithm of the absolute value of
// gamma(x).
pub fn log_gamma(x f64) f64 {
	v, _ := log_gamma_sign(x)
	return v
}

// lgamma returns the natural logarithm of the absolute value of gamma(x).
pub fn lgamma(x f64) f64 {
	return log_gamma(x)
}

// erf returns the error function of `a`.
pub fn erf(a f64) f64 {
	$if freestanding {
		if is_nan(a) {
			return a
		}
		if abs(a) > 2.5 {
			return if a > 0 { 1 - erfc(a) } else { erfc(-a) - 1 }
		}
		// Its Taylor series: 2/sqrt(pi) sum (-1)^n a^(2n+1) / (n! (2n+1)).
		mut term := a
		mut sum := a
		a2 := a * a
		for n in 1 .. 100 {
			term *= -a2 / f64(n)
			s := term / f64(2 * n + 1)
			sum += s
			if abs(s) < 1e-17 * abs(sum) {
				break
			}
		}
		return 2 / sqrt(pi) * sum
	} $else {
		return C.erf(a)
	}
}

// erfc returns the complementary error function of `a`, 1 - erf(a).
pub fn erfc(a f64) f64 {
	$if freestanding {
		if is_nan(a) {
			return a
		}
		if a < 2.5 {
			return 1 - erf(a)
		}
		// Its continued fraction, evaluated from the tail.
		mut f := 0.0
		for k := 60; k >= 1; k-- {
			f = f64(k) / 2 / (a + f)
		}
		return exp(-a * a) / sqrt(pi) / (a + f)
	} $else {
		return C.erfc(a)
	}
}

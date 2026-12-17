// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module math

// epsilon is the difference between 1 and the next f64, 2^-52.
pub const epsilon = 2.2204460492503130808472633361816E-16
pub const one_over_tau = 1.0 / tau
pub const one_over_pi = 1.0 / pi
pub const tau_over2 = tau / 2.0
pub const tau_over4 = tau / 4.0
pub const tau_over8 = tau / 8.0
pub const sqrt_3 = 1.73205080756887729352744634150587236694280525381038062805580697
pub const sqrt_5 = 2.23606797749978969640917366873127623544061835961152572427089724

// DivResult is the quotient and the remainder of a division.
pub struct DivResult[T] {
pub mut:
	quot T
	rem  T
}

// DigitParams configures digits: the base, and whether the most
// significant digit comes first.
@[params]
pub struct DigitParams {
pub:
	base    int = 10
	reverse bool
}

// modulo_truncated returns the remainder of `numer` / `denom`, with the
// sign of `numer`.
pub fn modulo_truncated[T](numer T, denom T) T {
	return numer % denom
}

// square returns `x * x`.
pub fn square[T](x T) T {
	return x * x
}

// cube returns `x * x * x`.
pub fn cube[T](x T) T {
	return x * x * x
}

// clip returns `x` limited to `min_value` and `max_value`.
pub fn clip[T](x T, min_value T, max_value T) T {
	if x > max_value {
		return max_value
	}
	if x < min_value {
		return min_value
	}
	return x
}

// remap returns `x` of the range from `a` to `b` mapped linearly to the
// range from `c` to `d`.
pub fn remap[T](x T, a T, b T, c T, d T) T {
	return c + (d - c) * (x - a) / (b - a)
}

// smoothstep returns the smooth Hermite interpolation from 0 to 1 of `x`
// between `edge0` and `edge1`.
pub fn smoothstep[T](edge0 T, edge1 T, x T) T {
	v := clip((x - edge0) / (edge1 - edge0), 0, 1)
	return v * v * (3 - 2 * v)
}

// smootherstep returns Perlin's smoother interpolation from 0 to 1 of `x`
// between `edge0` and `edge1`.
pub fn smootherstep[T](edge0 T, edge1 T, x T) T {
	v := clip((x - edge0) / (edge1 - edge0), 0, 1)
	return v * v * v * (v * (6 * v - 15) + 10)
}

// exp_decay returns `a` moved towards `b` by the exponential decay
// `decay` over `delta_time_seconds`.
pub fn exp_decay[T](a T, b T, decay f64, delta_time_seconds f64) T {
	return T(f64(b) + (f64(a) - f64(b)) * exp(-decay * delta_time_seconds))
}

// minmax returns the smaller and the larger of `a` and `b`.
pub fn minmax(a f64, b f64) (f64, f64) {
	return if a < b { a, b } else { b, a }
}

// maxof returns the largest value of the number type T.
pub fn maxof[T]() T {
	$if T is i8 {
		return max_i8
	} $else $if T is i16 {
		return max_i16
	} $else $if T is i32 {
		return max_i32
	} $else $if T is i64 {
		return max_i64
	} $else $if T is u8 {
		return max_u8
	} $else $if T is u16 {
		return max_u16
	} $else $if T is u32 {
		return max_u32
	} $else $if T is u64 {
		return max_u64
	} $else $if T is f32 {
		return max_f32
	} $else $if T is f64 {
		return max_f64
	} $else $if T is int {
		return max_int
	} $else {
		panic('A maximum value of the type `' + typeof[T]().name + '` is not defined.')
	}
}

// minof returns the smallest value of the number type T.
pub fn minof[T]() T {
	$if T is i8 {
		return min_i8
	} $else $if T is i16 {
		return min_i16
	} $else $if T is i32 {
		return min_i32
	} $else $if T is i64 {
		return min_i64
	} $else $if T is u8 {
		return 0
	} $else $if T is u16 {
		return 0
	} $else $if T is u32 {
		return 0
	} $else $if T is u64 {
		return 0
	} $else $if T is f32 {
		return -max_f32
	} $else $if T is f64 {
		return -max_f64
	} $else $if T is int {
		return min_int
	} $else {
		panic('A minimum value of the type `' + typeof[T]().name + '` is not defined.')
	}
}

// magnitude returns the absolute value of the integer `v` as an u64.
fn magnitude[T](v T) u64 {
	if v < 0 {
		return u64(0) - u64(v)
	}
	return u64(v)
}

// gcd_many returns the greatest common divisor of `values`, 0 for none,
// or the largest T if it does not fit.
pub fn gcd_many[T](values []T) T {
	mut g := u64(0)
	for v in values {
		mut a := g
		mut b := magnitude(v)
		for b != 0 {
			a, b = b, a % b
		}
		g = a
	}
	if g > u64(maxof[T]()) {
		return maxof[T]()
	}
	return T(g)
}

// lcm_many returns the least common multiple of `values`, 1 for none.
pub fn lcm_many[T](values []T) T {
	mut l := T(1)
	for v in values {
		l = lcm(l, v)
	}
	return l
}

// cubic_bezier returns the point at `t` of the
// cubic Bézier curve of the four control points `p`.  It panics unless
// there are four.
pub fn cubic_bezier(t f64, p []BezierPoint) BezierPoint {
	if p.len != 4 {
		panic('invalid p.len')
	}
	return cubic_bezier_coords(t, p[0].x, p[1].x, p[2].x, p[3].x, p[0].y, p[1].y, p[2].y, p[3].y)
}

// cubic_bezier_fa returns the point at `t` of the cubic Bézier curve of
// the control points of `x` and `y`.
pub fn cubic_bezier_fa(t f64, x [4]f64, y [4]f64) BezierPoint {
	return cubic_bezier_coords(t, x[0], x[1], x[2], x[3], y[0], y[1], y[2], y[3])
}

// Saturating is an integer whose arithmetic stops at the bounds of T
// rather than wrapping.
pub struct Saturating[T] {
pub:
	value T
}

// saturating returns `value` as a Saturating.
pub fn saturating[T](value T) Saturating[T] {
	return Saturating[T]{value}
}

pub fn (s Saturating[T]) str() string {
	return s.value.str()
}

pub fn (a Saturating[T]) + (b Saturating[T]) Saturating[T] {
	mx := maxof[T]()
	mn := minof[T]()
	if b.value >= 0 && a.value > mx - b.value {
		return saturating(mx)
	}
	if b.value < 0 && a.value < mn - b.value {
		return saturating(mn)
	}
	return saturating(a.value + b.value)
}

pub fn (a Saturating[T]) - (b Saturating[T]) Saturating[T] {
	mx := maxof[T]()
	mn := minof[T]()
	if b.value >= 0 && a.value < mn + b.value {
		return saturating(mn)
	}
	if b.value < 0 && a.value > mx + b.value {
		return saturating(mx)
	}
	return saturating(a.value - b.value)
}

pub fn (a Saturating[T]) * (b Saturating[T]) Saturating[T] {
	mx := maxof[T]()
	mn := minof[T]()
	x := a.value
	y := b.value
	if x == 0 {
		return saturating(T(0))
	}
	if x > 0 {
		if y > 0 && x > mx / y {
			return saturating(mx)
		}
		if y <= 0 && y < mn / x {
			return saturating(mn)
		}
	} else {
		if y > 0 && x < mn / y {
			return saturating(mn)
		}
		if y <= 0 && y < mx / x {
			return saturating(mx)
		}
	}
	return saturating(x * y)
}

pub fn (a Saturating[T]) / (b Saturating[T]) Saturating[T] {
	mn := minof[T]()
	if a.value == mn && mn != 0 && b.value == T(0) - T(1) {
		return saturating(maxof[T]())
	}
	return saturating(a.value / b.value)
}

pub fn (a Saturating[T]) % (b Saturating[T]) Saturating[T] {
	mn := minof[T]()
	if a.value == mn && mn != 0 && b.value == T(0) - T(1) {
		return saturating(T(0))
	}
	return saturating(a.value % b.value)
}

// neg returns the negation of `s`, saturated.
pub fn (s Saturating[T]) neg() Saturating[T] {
	return saturating(T(0)) - s
}

// Wrapping is an integer whose arithmetic wraps around the bounds of T,
// as V's integers do.
pub struct Wrapping[T] {
pub:
	value T
}

// wrapping returns `value` as a Wrapping.
pub fn wrapping[T](value T) Wrapping[T] {
	return Wrapping[T]{value}
}

pub fn (w Wrapping[T]) str() string {
	return w.value.str()
}

pub fn (a Wrapping[T]) + (b Wrapping[T]) Wrapping[T] {
	return wrapping(a.value + b.value)
}

pub fn (a Wrapping[T]) - (b Wrapping[T]) Wrapping[T] {
	return wrapping(a.value - b.value)
}

pub fn (a Wrapping[T]) * (b Wrapping[T]) Wrapping[T] {
	return wrapping(a.value * b.value)
}

pub fn (a Wrapping[T]) / (b Wrapping[T]) Wrapping[T] {
	return wrapping(a.value / b.value)
}

pub fn (a Wrapping[T]) % (b Wrapping[T]) Wrapping[T] {
	return wrapping(a.value % b.value)
}

// neg returns the negation of `w`, wrapped.
pub fn (w Wrapping[T]) neg() Wrapping[T] {
	return wrapping(T(0) - w.value)
}

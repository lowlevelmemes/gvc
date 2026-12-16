// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module math

const ln2_hi = 6.93147180369123816490e-01
const ln2_lo = 1.90821492927058770002e-10

// expmulti returns e**r * 2**k where r = hi - lo and |r| <= ln(2)/2.
fn expmulti(hi f64, lo f64, k int) f64 {
	p1 := 1.66666666666666657415e-01
	p2 := -2.77777777770155933842e-03
	p3 := 6.61375632143793436117e-05
	p4 := -1.65339022054652515390e-06
	p5 := 4.13813679705723846039e-08
	r := hi - lo
	t := r * r
	c := r - t * (p1 + t * (p2 + t * (p3 + t * (p4 + t * p5))))
	y := 1 - ((lo - (r * c) / (2 - c)) - hi)
	return ldexp(y, k)
}

// exp returns e**x, the base-e exponential of `x`.
fn exp_v(x f64) f64 {
	log2e := 1.44269504088896338700e+00
	overflow := 7.09782712893383973096e+02
	underflow := -7.45133219101941108420e+02
	near_zero := 1.0 / f64(1 << 28)
	if is_nan(x) || is_inf(x, 1) {
		return x
	}
	if is_inf(x, -1) {
		return 0.0
	}
	if x > overflow {
		return inf(1)
	}
	if x < underflow {
		return 0.0
	}
	if -near_zero < x && x < near_zero {
		return 1.0 + x
	}
	mut k := 0
	if x < 0 {
		k = int(log2e * x - 0.5)
	} else if x > 0 {
		k = int(log2e * x + 0.5)
	}
	hi := x - f64(k) * ln2_hi
	lo := f64(k) * ln2_lo
	return expmulti(hi, lo, k)
}

// exp2 returns 2**x, the base-2 exponential of `x`.
fn exp2_v(x f64) f64 {
	overflow := 1.0239999999999999e+03
	underflow := -1.0740e+03
	if is_nan(x) || is_inf(x, 1) {
		return x
	}
	if is_inf(x, -1) {
		return 0.0
	}
	if x > overflow {
		return inf(1)
	}
	if x < underflow {
		return 0.0
	}
	mut k := 0
	if x > 0 {
		k = int(x + 0.5)
	} else if x < 0 {
		k = int(x - 0.5)
	}
	t := x - f64(k)
	hi := t * ln2_hi
	lo := -t * ln2_lo
	return expmulti(hi, lo, k)
}

// expm1 returns e**x - 1, accurately also for `x` near zero.
pub fn expm1(x f64) f64 {
	if is_nan(x) || is_inf(x, 1) {
		return x
	}
	if is_inf(x, -1) {
		return -1.0
	}
	if abs(x) < 1e-5 {
		return x + 0.5 * x * x + x * x * x / 6.0
	}
	u := exp(x)
	if u == 1.0 {
		return x
	}
	um1 := u - 1.0
	if um1 == -1.0 {
		return -1.0
	}
	if is_inf(u, 1) {
		return u
	}
	return um1 * x / log(u)
}

// log returns the natural logarithm of `x`.
fn log_v(a f64) f64 {
	l1 := 6.666666666666735130e-01
	l2 := 3.999999999940941908e-01
	l3 := 2.857142874366239149e-01
	l4 := 2.222219843214978396e-01
	l5 := 1.818357216161805012e-01
	l6 := 1.531383769920937332e-01
	l7 := 1.479819860511658591e-01
	if is_nan(a) || is_inf(a, 1) {
		return a
	}
	if a < 0 {
		return nan()
	}
	if a == 0 {
		return inf(-1)
	}
	mut f1, mut ki := frexp(a)
	if f1 < sqrt2 / 2 {
		f1 *= 2
		ki--
	}
	f := f1 - 1
	k := f64(ki)
	s := f / (2 + f)
	s2 := s * s
	s4 := s2 * s2
	t1 := s2 * (l1 + s4 * (l3 + s4 * (l5 + s4 * l7)))
	t2 := s4 * (l2 + s4 * (l4 + s4 * l6))
	r := t1 + t2
	hfsq := 0.5 * f * f
	return k * ln2_hi - ((hfsq - (s * (hfsq + r) + k * ln2_lo)) - f)
}

// log10 returns the decimal logarithm of `x`.
fn log10_v(x f64) f64 {
	return log(x) * (1.0 / ln10)
}

// log2 returns the binary logarithm of `x`.
fn log2_v(x f64) f64 {
	frac, e := frexp(x)
	if frac == 0.5 {
		return f64(e - 1)
	}
	return log(frac) * (1.0 / ln2) + f64(e)
}

// log1p returns log(1 + x), accurately also for `x` near zero.
fn log1p_v(x f64) f64 {
	if is_nan(x) || is_inf(x, 1) {
		return x
	}
	if x < -1 {
		return nan()
	}
	if x == -1 {
		return inf(-1)
	}
	if abs(x) < 1e-4 {
		return x - x * x / 2.0 + x * x * x / 3.0
	}
	u := 1.0 + x
	return log(u) - ((u - 1.0) - x) / u
}

// log_n returns the logarithm of `x` in base `b`.
pub fn log_n(x f64, b f64) f64 {
	return log(x) / log(b)
}

// log_b returns the binary exponent of `x`.
fn log_b_v(x f64) f64 {
	return logb(x)
}

fn is_odd_int(x f64) bool {
	if abs(x) >= f64(u64(1) << 53) {
		return false
	}
	xi, xf := modf(x)
	return xf == 0 && i64(xi) & 1 == 1
}

// pow returns x**y, the base-x exponential of `y`.
fn pow_v(x f64, y f64) f64 {
	if y == 0 || x == 1 {
		return 1.0
	}
	if y == 1 {
		return x
	}
	if is_nan(x) || is_nan(y) {
		return nan()
	}
	if x == 0 {
		if y < 0 {
			if signbit(x) && is_odd_int(y) {
				return inf(-1)
			}
			return inf(1)
		}
		if signbit(x) && is_odd_int(y) {
			return x
		}
		return 0.0
	}
	if is_inf(y, 0) {
		if x == -1 {
			return 1.0
		}
		if (abs(x) < 1) == is_inf(y, 1) {
			return 0.0
		}
		return inf(1)
	}
	if is_inf(x, 0) {
		if is_inf(x, -1) {
			return pow(1 / x, -y)
		}
		if y < 0 {
			return 0.0
		}
		return inf(1)
	}
	if y == 0.5 {
		return sqrt(x)
	}
	if y == -0.5 {
		return 1 / sqrt(x)
	}
	mut yi, mut yf := modf(abs(y))
	if yf != 0 && x < 0 {
		return nan()
	}
	if yi >= f64(u64(1) << 63) {
		if x == -1 {
			return 1.0
		}
		if (abs(x) < 1) == (y > 0) {
			return 0.0
		}
		return inf(1)
	}
	mut a1 := 1.0
	mut ae := 0
	if yf != 0 {
		if yf > 0.5 {
			yf--
			yi++
		}
		a1 = exp(yf * log(x))
	}
	mut x1, mut xe := frexp(x)
	mut i := i64(yi)
	for i != 0 {
		if xe < -(1 << 12) || (1 << 12) < xe {
			ae += xe
			break
		}
		if i & 1 == 1 {
			a1 *= x1
			ae += xe
		}
		x1 *= x1
		xe <<= 1
		if x1 < 0.5 {
			x1 += x1
			xe--
		}
		i >>= 1
	}
	if y < 0 {
		a1 = 1 / a1
		ae = -ae
	}
	return ldexp(a1, ae)
}

// pow10 returns 10**n.
pub fn pow10(n int) f64 {
	if n < -323 {
		return 0.0
	}
	if n > 308 {
		return inf(1)
	}
	return pow(10.0, f64(n))
}

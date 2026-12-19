module math

// On hosted targets these functions are those of the C library, as with
// V's C backend, so that their results are the same; freestanding
// programs, which have no C library, get V implementations.

fn C.sin(x f64) f64
fn C.sqrt(x f64) f64
fn C.sqrtf(x f32) f32
fn C.fma(x f64, y f64, z f64) f64
fn C.cos(x f64) f64
fn C.exp(x f64) f64
fn C.exp2(x f64) f64
fn C.ldexp(x f64, e i32) f64
fn C.log(x f64) f64
fn C.log2(x f64) f64
fn C.log10(x f64) f64
fn C.log1p(x f64) f64
fn C.logb(x f64) f64
fn C.pow(x f64, y f64) f64

// sin returns the sine of `a` (in radians).
pub fn sin(a f64) f64 {
	$if freestanding {
		return sin_v(a)
	} $else {
		return C.sin(a)
	}
}

// cos returns the cosine of `a` (in radians).
pub fn cos(a f64) f64 {
	$if freestanding {
		return cos_v(a)
	} $else {
		return C.cos(a)
	}
}

// exp returns e**x.
pub fn exp(x f64) f64 {
	$if freestanding {
		return exp_v(x)
	} $else {
		return C.exp(x)
	}
}

// exp2 returns 2**x.
pub fn exp2(x f64) f64 {
	$if freestanding {
		return exp2_v(x)
	} $else {
		return C.exp2(x)
	}
}

// ldexp returns frac × 2**exp.
pub fn ldexp(frac f64, exp int) f64 {
	$if freestanding {
		return ldexp_v(frac, exp)
	} $else {
		return C.ldexp(frac, i32(exp))
	}
}

// log returns the natural logarithm of `a`.
pub fn log(a f64) f64 {
	$if freestanding {
		return log_v(a)
	} $else {
		return C.log(a)
	}
}

// log10 returns the decimal logarithm of `x`.
pub fn log10(x f64) f64 {
	$if freestanding {
		return log10_v(x)
	} $else {
		return C.log10(x)
	}
}

// log2 returns the binary logarithm of `x`.
pub fn log2(x f64) f64 {
	$if freestanding {
		return log2_v(x)
	} $else {
		return C.log2(x)
	}
}

// log1p returns the natural logarithm of 1 + `x`.
pub fn log1p(x f64) f64 {
	$if freestanding {
		return log1p_v(x)
	} $else {
		return C.log1p(x)
	}
}

// log_b returns the binary exponent of `x`.
pub fn log_b(x f64) f64 {
	$if freestanding {
		return log_b_v(x)
	} $else {
		return C.logb(x)
	}
}

// pow returns x**y.
pub fn pow(x f64, y f64) f64 {
	$if freestanding {
		return pow_v(x, y)
	} $else {
		return C.pow(x, y)
	}
}

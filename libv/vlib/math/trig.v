// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module math

const sin_coef = [1.58962301576546568060e-10, -2.50507477628578072866e-8,
	2.75573136213857245213e-6, -1.98412698295895385996e-4, 8.33333333332211858878e-3,
	-1.66666666666666307295e-1]!
const cos_coef = [-1.13585365213876817300e-11, 2.08757008419747316778e-9,
	-2.75573141792967388112e-7, 2.48015872888517045348e-5, -1.38888888888730564116e-3,
	4.16666666666665929218e-2]!
const pi4a = 7.85398125648498535156e-1
const pi4b = 3.77489470793079817668e-8
const pi4c = 2.69515142907905952645e-15
const reduce_threshold = f64(u64(1) << 29)

// The binary digits of 4/pi, for the reduction of huge arguments.
const m_pi4 = [u64(0x0000000000000001), 0x45f306dc9c882a53, 0xf84eafa3ea69bb81,
	0xb6c52b3278872083, 0xfca2c757bd778ac3, 0x6e48dc74849ba5c0, 0x0c925dd413a32439,
	0xfc3bd63962534e7d, 0xd1046bea5d768909, 0xd338e04d68befc82, 0x7323ac7306a673e9,
	0x3908bf177bf25076, 0x3ff12fffbc0b301f, 0xde5e2316b414da3e, 0xda6cfd9e4f96136e,
	0x9e8c7ecd3cbfd45a, 0xea4f758fd7cbe2f6, 0x7a0e73ef14a525d4, 0xd7f6bf623f1aba10,
	0xac06608df8f6d757]!

fn mul_hi_lo(a u64, b u64) (u64, u64) {
	p := u128(a) * u128(b)
	return u64(p >> 64), u64(p)
}

fn leading_zeros(x u64) int {
	if x == 0 {
		return 64
	}
	mut n := 0
	mut v := x
	for v & (u64(1) << 63) == 0 {
		v <<= 1
		n++
	}
	return n
}

// trig_reduce reduces `x` >= reduce_threshold to the octant j and the
// remainder z in [0, pi/4), with the Payne-Hanek algorithm.
fn trig_reduce(x f64) (u64, f64) {
	if x < pi_4 {
		return u64(0), x
	}
	mut ix := f64_bits(x)
	exp := int((ix >> shift) & mask) - bias - shift
	ix &= ~(u64(mask) << shift)
	ix |= u64(1) << shift
	digit := u64(exp + 61) / 64
	bitshift := u64(exp + 61) % 64
	z0 := (m_pi4[digit] << bitshift) | (m_pi4[digit + 1] >> (64 - bitshift))
	z1 := (m_pi4[digit + 1] << bitshift) | (m_pi4[digit + 2] >> (64 - bitshift))
	z2 := (m_pi4[digit + 2] << bitshift) | (m_pi4[digit + 3] >> (64 - bitshift))
	z2hi, _ := mul_hi_lo(z2, ix)
	z1hi, z1lo := mul_hi_lo(z1, ix)
	z0lo := z0 * ix
	mut lo := z1lo + z2hi
	c := if lo < z1lo { u64(1) } else { u64(0) }
	mut hi := z0lo + z1hi + c
	// The top 3 bits are j, the bits below them the fraction.  As in V's
	// library, an odd j becomes the next even one and the fraction f its
	// complement 1 - f, taken on all its bits; the product with pi/4 is
	// rounded once.
	mut j := hi >> 61
	hi = (hi << 3) | (lo >> 61)
	lo <<= 3
	is_odd := j & 1 == 1
	if is_odd {
		j++
		j &= 7
		// (hi, lo) = 0 - (hi, lo)
		borrow := if lo != 0 { u64(1) } else { u64(0) }
		lo = u64(0) - lo
		hi = u64(0) - hi - borrow
	}
	lz := u64(leading_zeros(hi))
	if lz > 0 {
		hi = (hi << lz) | (lo >> (64 - lz))
	}
	prod, _ := mul_hi_lo(hi, u64(0xc90fdaa22168c235))
	z := f64(prod) * f64_from_bits(u64(u64(bias) - 64 - lz) << shift)
	if is_odd {
		return j, -z
	}
	return j, z
}

fn reduce(x f64) (u64, f64) {
	if x >= reduce_threshold {
		return trig_reduce(x)
	}
	mut j := u64(x * (4 / pi))
	mut y := f64(j)
	if j & 1 == 1 {
		j++
		y++
	}
	j &= 7
	z := ((x - y * pi4a) - y * pi4b) - y * pi4c
	return j, z
}

fn sin_poly(z f64, zz f64) f64 {
	return z + z * zz * ((((((sin_coef[0] * zz) + sin_coef[1]) * zz + sin_coef[2]) * zz +
		sin_coef[3]) * zz + sin_coef[4]) * zz + sin_coef[5])
}

fn cos_poly(zz f64) f64 {
	return 1.0 - 0.5 * zz + zz * zz * ((((((cos_coef[0] * zz) + cos_coef[1]) * zz +
		cos_coef[2]) * zz + cos_coef[3]) * zz + cos_coef[4]) * zz + cos_coef[5])
}

// sin returns the sine of the radian argument `a`.
fn sin_v(a f64) f64 {
	if a == 0 || is_nan(a) {
		return a
	}
	if is_inf(a, 0) {
		return nan()
	}
	mut x := a
	mut sgn := false
	if x < 0 {
		x = -x
		sgn = true
	}
	mut j, z := reduce(x)
	if j > 3 {
		sgn = !sgn
		j -= 4
	}
	zz := z * z
	mut y := if j == 1 || j == 2 { cos_poly(zz) } else { sin_poly(z, zz) }
	if sgn {
		y = -y
	}
	return y
}

// cos returns the cosine of the radian argument `a`.
fn cos_v(a f64) f64 {
	if is_nan(a) || is_inf(a, 0) {
		return nan()
	}
	x := abs(a)
	mut sgn := false
	mut j, z := reduce(x)
	if j > 3 {
		j -= 4
		sgn = !sgn
	}
	if j > 1 {
		sgn = !sgn
	}
	zz := z * z
	mut y := if j == 1 || j == 2 { sin_poly(z, zz) } else { cos_poly(zz) }
	if sgn {
		y = -y
	}
	return y
}

// sincos returns sin(x) and cos(x).
pub fn sincos(x f64) (f64, f64) {
	return sin(x), cos(x)
}

// tan returns the tangent of the radian argument `a`.
pub fn tan(a f64) f64 {
	tan_p0 := -1.30936939181383777646e4
	tan_p1 := 1.15351664838587416140e6
	tan_p2 := -1.79565251976484877988e7
	tan_q1 := 1.36812963470692954678e4
	tan_q2 := -1.32089234440210967447e6
	tan_q3 := 2.50083801823357915839e7
	tan_q4 := -5.38695755929454629881e7
	if a == 0 || is_nan(a) {
		return a
	}
	if is_inf(a, 0) {
		return nan()
	}
	mut x := a
	mut sgn := false
	if x < 0 {
		x = -x
		sgn = true
	}
	// The reduction of V's own tan, with Cephes' DP1..DP3, so that the
	// results are the same.
	mut j := u64(0)
	mut z := 0.0
	if x >= reduce_threshold {
		j, z = trig_reduce(x)
	} else {
		mut yy := floor(x * 4.0 / pi)
		mut q := ldexp(yy, -3)
		q = floor(q)
		q = yy - ldexp(q, 3)
		j = u64(q)
		if j & 1 == 1 {
			j++
			yy += 1.0
		}
		z = ((x - yy * 7.853981554508209228515625e-1) - yy * 7.94662735614792836714e-9) - yy * 3.06161699786838294307e-17
	}
	zz := z * z
	mut y := z
	if zz > 1e-14 {
		y = z + z * (zz * (((tan_p0 * zz) + tan_p1) * zz + tan_p2) / ((((zz + tan_q1) * zz +
			tan_q2) * zz + tan_q3) * zz + tan_q4))
	}
	if j & 2 == 2 {
		y = -1 / y
	}
	if sgn {
		y = -y
	}
	return y
}

// cot returns the cotangent of `a`.
pub fn cot(a f64) f64 {
	return 1.0 / tan(a)
}

fn xatan(x f64) f64 {
	p0 := -8.750608600031904122785e-01
	p1 := -1.615753718733365076637e+01
	p2 := -7.500855792314704667340e+01
	p3 := -1.228866684490136173410e+02
	p4 := -6.485021904942025371773e+01
	q0 := 2.485846490142306297962e+01
	q1 := 1.650270098316988542046e+02
	q2 := 4.328810604912902668951e+02
	q3 := 4.853903996359136964868e+02
	q4 := 1.945506571482613964425e+02
	mut z := x * x
	z = z * ((((p0 * z + p1) * z + p2) * z + p3) * z + p4) / (((((z + q0) * z + q1) * z +
		q2) * z + q3) * z + q4)
	return x * z + x
}

fn satan(x f64) f64 {
	morebits := 6.123233995736765886130e-17
	tan3pio8 := 2.41421356237309504880
	if x <= 0.66 {
		return xatan(x)
	}
	if x > tan3pio8 {
		return pi / 2 - xatan(1 / x) + morebits
	}
	return pi / 4 + xatan((x - 1) / (x + 1)) + 0.5 * morebits
}

// atan returns the arctangent, in radians, of `x`.
pub fn atan(x f64) f64 {
	if x == 0 {
		return x
	}
	if x > 0 {
		return satan(x)
	}
	return -satan(-x)
}

// asin returns the arcsine, in radians, of `a`.
pub fn asin(a f64) f64 {
	if a == 0 {
		return a
	}
	mut x := a
	mut sgn := false
	if x < 0 {
		x = -x
		sgn = true
	}
	if x > 1 {
		return nan()
	}
	mut temp := sqrt(1 - x * x)
	if x > 0.7 {
		temp = pi / 2 - satan(temp / x)
	} else {
		temp = satan(x / temp)
	}
	if sgn {
		temp = -temp
	}
	return temp
}

// acos returns the arccosine, in radians, of `x`.
pub fn acos(x f64) f64 {
	if x > 1 || x < -1 {
		return nan()
	}
	return pi / 2 - asin(x)
}

// atan2 returns the arctangent of y / x, using the signs of both to find
// the quadrant.
pub fn atan2(y f64, x f64) f64 {
	if is_nan(y) || is_nan(x) {
		return nan()
	}
	if y == 0 {
		if x >= 0 && !signbit(x) {
			return copysign(0, y)
		}
		return copysign(pi, y)
	}
	if x == 0 {
		return copysign(pi / 2, y)
	}
	if is_inf(x, 0) {
		if is_inf(x, 1) {
			if is_inf(y, 0) {
				return copysign(pi / 4, y)
			}
			return copysign(0, y)
		}
		if is_inf(y, 0) {
			return copysign(3 * pi / 4, y)
		}
		return copysign(pi, y)
	}
	if is_inf(y, 0) {
		return copysign(pi / 2, y)
	}
	q := atan(y / x)
	if x < 0 {
		if q <= 0 {
			return q + pi
		}
		return q - pi
	}
	return q
}

// sinh returns the hyperbolic sine of `a`.
pub fn sinh(a f64) f64 {
	p0 := -0.6307673640497716991184787251e+6
	p1 := -0.8991272022039509355398013511e+5
	p2 := -0.2894211355989563807284660366e+4
	p3 := -0.2630563213397497062819489000e+2
	q0 := -0.6307673640497716991212077277e+6
	q1 := 0.1521517378790019070696485176e+5
	q2 := -0.173678953558233699533450911e+3
	mut x := a
	mut sgn := false
	if x < 0 {
		x = -x
		sgn = true
	}
	mut temp := 0.0
	if x > 21 {
		temp = exp(x) * 0.5
	} else if x > 0.5 {
		ex := exp(x)
		temp = (ex - 1 / ex) * 0.5
	} else {
		sq := x * x
		temp = (((p3 * sq + p2) * sq + p1) * sq + p0) * x
		temp = temp / (((sq + q2) * sq + q1) * sq + q0)
	}
	if sgn {
		temp = -temp
	}
	return temp
}

// cosh returns the hyperbolic cosine of `a`.
pub fn cosh(a f64) f64 {
	x := abs(a)
	if x > 21 {
		return exp(x) * 0.5
	}
	ex := exp(x)
	return (ex + 1 / ex) * 0.5
}

// tanh returns the hyperbolic tangent of `x`.
pub fn tanh(x f64) f64 {
	p0 := -9.64399179425052238628e-1
	p1 := -9.92877231001918586564e1
	p2 := -1.61468768441708447952e3
	q0 := 1.12811678491632931402e2
	q1 := 2.23548839060100448583e3
	q2 := 4.84406305325125486048e3
	maxlog := 8.8029691931113054295988e+01
	mut z := abs(x)
	if z > 0.5 * maxlog {
		return if x < 0 { -1.0 } else { 1.0 }
	}
	if z >= 0.625 {
		s := exp(2 * z)
		z = 1 - 2 / (s + 1)
		if x < 0 {
			z = -z
		}
		return z
	}
	if x == 0 {
		return x
	}
	s := x * x
	return x + x * s * ((p0 * s + p1) * s + p2) / (((s + q0) * s + q1) * s + q2)
}

// asinh returns the inverse hyperbolic sine of `x`.
pub fn asinh(x f64) f64 {
	if is_nan(x) || is_inf(x, 0) || x == 0 {
		return x
	}
	a := abs(x)
	mut r := 0.0
	if a > 1e8 {
		r = log(a) + ln2
	} else if a > 2 {
		r = log(2 * a + 1 / (sqrt(a * a + 1) + a))
	} else {
		t := a * a
		r = log1p(a + t / (1 + sqrt(1 + t)))
	}
	return if x < 0 { -r } else { r }
}

// acosh returns the inverse hyperbolic cosine of `x`.
pub fn acosh(x f64) f64 {
	if x < 1 || is_nan(x) {
		return nan()
	}
	if x == 1 {
		return 0.0
	}
	if x > 1e8 {
		return log(x) + ln2
	}
	if x > 2 {
		return log(2 * x - 1 / (x + sqrt(x * x - 1)))
	}
	t := x - 1
	return log1p(t + sqrt(2 * t + t * t))
}

// atanh returns the inverse hyperbolic tangent of `x`.
pub fn atanh(x f64) f64 {
	if x < -1 || x > 1 || is_nan(x) {
		return nan()
	}
	if x == 1 {
		return inf(1)
	}
	if x == -1 {
		return inf(-1)
	}
	a := abs(x)
	mut r := 0.0
	if a < 0.5 {
		r = 0.5 * log1p(2 * a + 2 * a * a / (1 - a))
	} else {
		r = 0.5 * log1p(2 * a / (1 - a))
	}
	return if x < 0 { -r } else { r }
}

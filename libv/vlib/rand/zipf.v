// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module rand

import math

// ZipfConfig describes a Zipf distribution over the ranks 0 to n - 1: the
// rank k has the weight (1 + k / v) ** -s.
pub struct ZipfConfig {
pub:
	s f64 = 1.5 // the exponent, positive
	v f64 = 1.0 // the offset, at least 1
	n int = 100 // the number of ranks
}

// Zipf draws ranks from a Zipf distribution.
pub struct Zipf {
mut:
	rng &PRNG
	cdf []f64
}

// new_zipf returns a Zipf distribution that draws with `rng`.
pub fn (mut rng PRNG) new_zipf(conf ZipfConfig) !Zipf {
	if math.is_nan(conf.s) || math.is_inf(conf.s, 0) {
		return error('rand: Zipf exponent s must be finite')
	}
	if conf.s <= 0.0 {
		return error('rand: Zipf exponent s must be > 0')
	}
	if math.is_nan(conf.v) || math.is_inf(conf.v, 0) {
		return error('rand: Zipf offset v must be finite')
	}
	if conf.v < 1.0 {
		return error('rand: Zipf offset v must be >= 1')
	}
	if conf.n < 1 {
		return error('rand: Zipf rank count n must be positive')
	}
	// The cumulative distribution, normalized after summing the weights.
	mut cdf := []f64{len: conf.n}
	mut sum := 0.0
	for k in 0 .. conf.n {
		sum += math.exp(-conf.s * math.log1p(f64(k) / conf.v))
		cdf[k] = sum
	}
	for k in 0 .. conf.n {
		cdf[k] /= sum
	}
	return Zipf{
		rng: rng
		cdf: cdf
	}
}

// next draws a rank: the first whose cumulative probability exceeds a
// uniform f64.
pub fn (mut z Zipf) next() int {
	r := z.rng.f64()
	mut lo := 0
	mut hi := z.cdf.len - 1
	for lo < hi {
		mid := lo + (hi - lo) / 2
		if r < z.cdf[mid] {
			hi = mid
		} else {
			lo = mid + 1
		}
	}
	return lo
}

// zipf draws a rank of the Zipf distribution `conf` with `rng`.
pub fn (mut rng PRNG) zipf(conf ZipfConfig) !int {
	mut z := rng.new_zipf(conf)!
	return z.next()
}

// zipf is PRNG.zipf of the current generator.
pub fn zipf(conf ZipfConfig) !int {
	mut r := rng()
	return r.zipf(conf)!
}

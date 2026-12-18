// The functions of the math module that the official one has, as it has
// them, but for the last digits of those that the C library computes.
module main

import math

fn lg_sign(x f64) string {
	v, sign := math.log_gamma_sign(x)
	return '${v:.12g} ${sign}'
}

fn main() {
	xs := [0.0, -0.0, 0.5, 1.0, -1.5, 2.5, 3.0, 4.5, 10.0, -3.7, 0.1, 170.5, 1e-310, math.inf(1), math.inf(-1), math.nan()]
	for x in xs {
		println('${x}: ${math.classify(x)} ${math.dim(x, 1)} ${math.ilog_b(x)} ${math.remainder(x, 0.75)} ${math.to_degrees(x)} ${math.to_radians(x)} ${math.get_high_word(x)} ${math.with_set_high_word(x, 0x3ff00000)} ${math.with_set_low_word(x, 7)} ${math.nextafter(x, 0)} ${math.nextafter(x, 100)}')
		println('${math.erf(x):.12g} ${math.erfc(x):.12g} ${math.gamma(x):.12g} ${math.lgamma(x):.12g} ${math.log_gamma(x):.12g} ${lg_sign(x)}')
		println('${math.aprox_sin(x)} ${math.aprox_cos(x)} ${math.angle_diff(x, 1)} ${math.q_rsqrt(x)} ${math.floorf(f32(x))} ${math.logf(f32(x))} ${math.powf(f32(x), 2)} ${math.sinf(f32(x)):.5f} ${math.cosf(f32(x)):.5f} ${math.tanf(f32(x)):.5f} ${math.nextafter32(f32(x), 0)}')
	}
	for n in [0, 1, 5, 20, 21, -3] {
		print('${math.factoriali(n)} ')
	}
	println('')
	for n in [i64(0), 1, 15, 16, 17, 1000000, 4611686018427387903] {
		print('${math.sqrti(n)} ')
	}
	println('')
	for n in [u64(0), 1, 2, 3, 64, 65, 1 << 63, (1 << 63) + 1] {
		print('${math.is_power_of_two(n)} ${math.next_power_of_two(n)} ')
	}
	println('')
	println(math.cubic_bezier_coords(0.25, 0, 1, 2, 3, 0, 2, 1, 0))
	println(math.cubic_bezier_a(0.5, [0.0, 1, 2, 3], [0.0, 2, 1, 0]))
}

// { dg-do run }
// { dg-output-file "math-api-1.out" }

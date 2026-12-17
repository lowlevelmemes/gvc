// The generic functions, types and constants of the math module that the
// official one has, as it has them.
module main

import math

fn main() {
	println('${math.epsilon} ${math.one_over_tau} ${math.one_over_pi} ${math.tau_over2} ${math.tau_over4} ${math.tau_over8} ${math.sqrt_3} ${math.sqrt_5}')
	for p in [[7, 2], [-7, 2], [7, -2], [-7, -2]] {
		t := math.divide_truncated(p[0], p[1])
		e := math.divide_euclid(p[0], p[1])
		f := math.divide_floored(p[0], p[1])
		println('${t.quot} ${t.rem} ${e.quot} ${e.rem} ${f.quot} ${f.rem} ${math.modulo_truncated(p[0], p[1])} ${math.modulo_euclid(p[0], p[1])} ${math.modulo_floored(p[0], p[1])}')
	}
	println('${math.digits(12345)} ${math.digits(-255, base: 16)} ${math.digits(10, base: 2, reverse: true)} ${math.digits(0)}')
	println('${math.square(7)} ${math.cube(-3)} ${math.square(1.5)} ${math.clip(15, 0, 10)} ${math.clip(-1.5, 0.0, 1.0)} ${math.remap(5.0, 0.0, 10.0, 100.0, 200.0)}')
	println('${math.smoothstep(0.0, 1.0, 0.25)} ${math.smootherstep(0.0, 1.0, 0.25)} ${math.exp_decay(10.0, 0.0, 2.0, 0.5):.10f} ${math.minmax(3, 1)} ${math.normalize(1e-310)}')
	println('${math.maxof[i8]()} ${math.maxof[u16]()} ${math.maxof[int]()} ${math.minof[i64]()} ${math.minof[u32]()} ${math.maxof[f32]()} ${math.minof[f64]()}')
	println('${math.gcd_many([12, 18, -24])} ${math.gcd_many([]int{})} ${math.lcm_many([4, 6, 10])} ${math.lcm_many([]i64{})}')
	println(math.cubic_bezier(0.5, [math.BezierPoint{0, 0}, math.BezierPoint{1, 2}, math.BezierPoint{2, 1}, math.BezierPoint{3, 0}]))
	println(math.cubic_bezier_fa(0.25, [0.0, 1, 2, 3]!, [0.0, 2, 1, 0]!))
	for p in [[i8(100), 50], [-100, -50], [-128, -1], [127, 2], [-128, 2], [0, -128], [-5, 3]] {
		a := math.saturating(i8(p[0]))
		b := math.saturating(i8(p[1]))
		w := math.wrapping(i8(p[0]))
		x := math.wrapping(i8(p[1]))
		println('${a + b} ${a - b} ${a * b} ${a / b} ${a % b} ${a.neg()} | ${w + x} ${w - x} ${w * x} ${w / x} ${w % x} ${w.neg()}')
	}
	for p in [[u8(200), 100], [5, 10], [255, 2]] {
		a := math.saturating(u8(p[0]))
		b := math.saturating(u8(p[1]))
		println('${a + b} ${a - b} ${a * b} ${a / b} ${a.neg()} ${math.wrapping(u8(p[0])) + math.wrapping(u8(p[1]))}')
	}
}

// { dg-do run }
// { dg-output-file "math-api-2.out" }

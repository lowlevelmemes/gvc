// Fixed precision interpolation of floats rounds as the official
// compiler's C backend does: half a unit of the last digit is added to
// the value and the shortest digits of the sum are cut.
module main

fn main() {
	vals := [0.125, 2.675, 0.88625, 0.8862499999999999, 1.005, 0.5, 1.5, 2.5, 0.045, 1e-7,
		123456.78905, 0.1 + 0.2, 1.0 / 3.0, -2.675, 9.9995, 0.00005, 1e20, 0.0]
	for v in vals {
		println('${v:.2f} ${v:.4f} ${v:.0f} ${v:8.3f} ${v:-9.1f}| ${v:.1} ${v:.3} ${v:+.2f}')
	}
	f := f32(2.675)
	g := f32(0.88625)
	println('${f:.2f} ${f:.4f} ${g:.4f} ${g:8.4f}')
}

// { dg-do run }
// { dg-output-file "float-fixed-1.out" }

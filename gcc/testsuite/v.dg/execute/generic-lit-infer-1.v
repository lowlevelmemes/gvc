// { dg-output-file "generic-lit-infer-1.out" }
// Untyped number literals in the inference of type parameters.
fn pair[T](a T, b T) string {
	return typeof(a).name
}

fn ctx[T](v T) ?T {
	return v
}

fn ident[T](v T) T {
	return v
}

struct Point {
mut:
	x f64
	y f64
}

fn (mut p Point) translate[T](x T, y T) {
	p.x += x
	p.y += y
}

fn main() {
	println(pair(2, 1.0))
	println(pair(1.0, 2))
	t := f32(2)
	println(pair(1, t))
	println(pair(t, 3))
	println(pair(1, 2))
	mut n := ?f64(none)
	n = ctx(1)
	println(n)
	mut m := ?int(none)
	m = ident(3)
	println(m)
	mut p := Point{}
	p.translate(2, 1.0)
	println(p.x)
	println(p.y)
}

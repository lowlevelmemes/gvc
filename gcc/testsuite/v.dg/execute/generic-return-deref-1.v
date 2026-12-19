// { dg-do run }
// Generic functions return copies of what references refer to.
struct Point {
mut:
	x int
}

fn direct[T](p &T) T {
	return p
}

fn opt[T](p &T) ?T {
	return p
}

fn viavar[T](p &T) T {
	q := p
	return q
}

fn main() {
	mut p := Point{1}
	mut a := direct(&p)
	a.x = 5
	println('${a.x} ${p.x}')
	mut b := opt(&p) or { Point{} }
	b.x = 6
	println('${b.x} ${p.x}')
	mut c := viavar(&p)
	c.x = 7
	println('${c.x} ${p.x}')
}

// { dg-output-file "generic-return-deref-1.out" }

// As with the official compiler, arrays pass where arrays of interfaces
// that their elements implement are expected as new arrays of their
// elements converted, and append their elements converted.
interface Point {
	x() int
}

struct SP {
	v int
}

fn (s SP) x() int {
	return s.v
}

struct Holder {
	pts []Point
}

fn sum(ps []Point) int {
	mut t := 0
	for p in ps {
		t += p.x()
	}
	return t
}

fn ret(s []SP) []Point {
	return s
}

fn bump(mut ps []Point) {
	ps << SP{100}
}

fn main() {
	s := [SP{1}, SP{2}]
	println(sum(s))
	mut p := []Point{}
	p = s
	println(sum(p))
	println(sum(ret(s)))
	h := Holder{
		pts: s
	}
	println(sum(h.pts))
	r := [&SP{5}, &SP{6}]
	println(sum(r))
	mut q := []Point{}
	q << s
	q << r
	println(sum(q))
	f := [SP{7}, SP{8}]!
	println(sum(f[..]))
	println(sum(f))
}

// { dg-do run }
// { dg-output-file "iface-array-conv-1.out" }

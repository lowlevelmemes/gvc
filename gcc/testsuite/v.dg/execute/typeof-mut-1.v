// As with the official compiler, the type of a mutable parameter or
// receiver is named as a reference, and C string literals are &u8.
module main

struct Point {
	x int
}

fn (mut p Point) name() string {
	return typeof(p).name
}

fn params(mut a []int, mut p Point, b []int) {
	println(typeof(a).name)
	println(typeof(p).name)
	println(typeof(b).name)
	c := a
	println(typeof(c).name)
}

fn generic[T](mut a []T) string {
	return typeof(a).name
}

fn kind[T](v T) string {
	$if T is &u8 {
		return 'bytes ${T.name}'
	} $else {
		return 'other ${T.name}'
	}
}

fn takes_char(s &char) int {
	return unsafe { s.vstring().len }
}

fn main() {
	mut a := [1, 2]
	mut p := Point{1}
	params(mut a, mut p, a)
	println(p.name())
	println(generic(mut a))
	println(typeof(c'text').name)
	println(kind(c'text'))
	println(takes_char(c'four'))
}

// { dg-do run }
// { dg-output-file "typeof-mut-1.out" }

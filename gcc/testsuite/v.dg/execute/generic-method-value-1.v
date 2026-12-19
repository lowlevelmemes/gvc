// A generic method named with its type arguments is a value, bound to its
// receiver, as a generic function is; a method of a generic struct that has
// type parameters of its own also infers them in a call.
module main

struct Host {
	offset int
}

fn (h Host) first[T](xs []T) T {
	return xs[0]
}

fn (h Host) tagged[T](x T) string {
	return '${h.offset}:${x}'
}

struct Box[T] {
	item T
}

fn (b Box[T]) paired[U](u U) string {
	return '${b.item}/${u}'
}

struct Point {
mut:
	x int
}

fn (h Host) set[T](mut a T) {
	a.x = h.offset
}

fn main() {
	h := Host{
		offset: 7
	}
	f := h.first[int]
	println(f([3, 4]))
	t := h.tagged[string]
	println(t('a'))
	b := Box[int]{
		item: 4
	}
	p := b.paired[string]
	println(p('x'))
	println(b.paired('y'))
	println(b.paired[f64](1.5))
	s := h.set[Point]
	mut pt := Point{}
	s(mut pt)
	println(pt.x)
}

// { dg-output-file "generic-method-value-1.out" }

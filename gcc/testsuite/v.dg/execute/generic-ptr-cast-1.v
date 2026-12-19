// A pointer cast to an instance of a generic struct, &Text[int](p), has the
// type arguments of the instance.
module main

struct Text[T] {
	value T
}

fn (t &Text[T]) str() string {
	if isnil(t) {
		return '&nil'
	}
	return '&custom:${t.value}'
}

fn main() {
	a := &Text[int]{
		value: 1
	}
	p := voidptr(a)
	b := unsafe { &Text[int](p) }
	println(b.value)
	c := unsafe { &Text[int](nil) }
	println(isnil(c))
	println(c.str())
	println(b.str())
}

// { dg-output-file "generic-ptr-cast-1.out" }

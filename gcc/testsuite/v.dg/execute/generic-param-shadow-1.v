// { dg-do run }
// { dg-output-file "generic-param-shadow-1.out" }

type A = int
type B = fn (i64) i64

struct C {
	n int
}

// The type parameters of a generic declaration take precedence over the
// types of their names.
struct ShadowBox[A] {
	value A
}

fn (b ShadowBox[A]) get() A {
	return b.value
}

fn (b ShadowBox[A]) twice() []A {
	return [b.value, b.value]
}

struct ShadowPair[B, C] {
	first  B
	second C
}

fn (p ShadowPair[B, C]) swap() ShadowPair[C, B] {
	return ShadowPair[C, B]{
		first:  p.second
		second: p.first
	}
}

fn main() {
	box := ShadowBox[f64]{
		value: 4.5
	}
	println(box.get())
	println(box.twice())
	println(typeof(box.get()).name)
	text := ShadowBox[string]{
		value: 'four'
	}
	println(text.get())
	pair := ShadowPair[i64, string]{
		first:  4
		second: 'x'
	}
	println(pair.swap())
	println(A(3) + 1)
	println(C{2})
}

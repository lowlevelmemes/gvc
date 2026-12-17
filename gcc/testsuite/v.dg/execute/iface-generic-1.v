// As with the official V compiler, Type[T](x) converts to the instance of
// a generic interface, and a generic interface embedded without arguments
// takes those of the one that embeds it.
struct Struct[T] {
	x T
}

fn (s Struct[T]) method() T {
	return s.x + s.x
}

interface Interface[T] {
	method() T
}

interface IFoo[T] {
	twice(arg T) T
}

interface IBar[T] {
	IFoo
}

struct Twice[T] {}

fn (d Twice[T]) twice(arg T) T {
	return arg + arg
}

fn main() {
	i := Interface[u32](Struct[u32]{5})
	println(typeof(i).name)
	println(i.method())
	b := IBar[int](Twice[int]{})
	println(b.twice(21))
}

// { dg-do run }
// { dg-output-file "iface-generic-1.out" }

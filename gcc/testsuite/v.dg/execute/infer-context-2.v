// { dg-do run }
// The type arguments of generic calls also come from their context through
// dump(), propagation and methods, and `return f()?` is accepted in generic
// functions, as with the official compiler.

struct Factory {}

fn (f Factory) make[U]() ?U {
	return U{}
}

fn zero[T]() T {
	return T{}
}

fn dumped[A, B](a A, b B) B {
	_ = a
	_ = b
	return dump(zero())
}

fn made[A, B](a A, b B) ?B {
	_ = a
	_ = b
	f := Factory{}
	return f.make()?
}

fn chosen[A, B](a A, b B) B {
	_ = a
	f := Factory{}
	return if true { f.make() or { b } } else { b }
}

fn main() {
	println(dumped('a', 5))
	println(made(1, 'b'))
	println(made('a', 2.5)?)
	println('[${chosen(1, 'x')}]')
}

// { dg-output-file "infer-context-2.out" }

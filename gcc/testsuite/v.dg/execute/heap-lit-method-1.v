// `&Foo{...}.method()` calls the method of the struct made on the heap,
// as with the official compiler, which the rest of the chain applies to.
module main

struct Foo {
	n int
}

fn (f &Foo) get() int {
	return f.n * 2
}

fn (f Foo) val() int {
	return f.n * 3
}

fn (f &Foo) me() &Foo {
	return f
}

struct Text[T] {
	value T
}

fn (t &Text[T]) str() string {
	return 'text:${t.value}'
}

fn main() {
	println(&Foo{4}.get())
	println(&Foo{5}.val())
	println(&Foo{6}.me().n)
	println(&Text[string]{'x'}.str())
}

// { dg-do run }
// { dg-output-file "heap-lit-method-1.out" }

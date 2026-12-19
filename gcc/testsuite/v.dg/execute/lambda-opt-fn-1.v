// As with the official compiler, a lambda may be the value of an option of
// a function, which then holds it.
struct Foo {
	bar ?fn ()
	baz ?fn (int) int
}

fn main() {
	foo := Foo{
		bar: || println('bar')
		baz: |x| x * 2
	}
	if f := foo.bar {
		f()
	}
	if g := foo.baz {
		println(g(21))
	}
	empty := Foo{}
	println(empty.bar == none)
}

// { dg-output-file "lambda-opt-fn-1.out" }

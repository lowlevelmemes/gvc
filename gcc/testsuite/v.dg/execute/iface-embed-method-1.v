// As with the official V compiler, the methods with bodies of an embedded
// interface are methods of the interface that embeds it.
interface Foo {
	a_method()
}

fn (f Foo) foo_method() int {
	return 7
}

interface Bar {
	Foo
}

fn (b Bar) bar_method() int {
	return b.foo_method() + 1
}

struct Derived {}

fn (d &Derived) a_method() {}

fn main() {
	bar := Bar(Derived{})
	println(bar.foo_method())
	println(bar.bar_method())
}

// { dg-do run }
// { dg-output-file "iface-embed-method-1.out" }

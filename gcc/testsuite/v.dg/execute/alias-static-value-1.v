// As with the official compiler, a static method of the type that an
// alias names is a value through the alias too, as in `map(Alias.from)`.
struct Foo {
	x int
}

fn Foo.from(x int) Foo {
	return Foo{x * 2}
}

type FooAlias = Foo

fn main() {
	nums := [1, 2, 3]
	foos := nums.map(FooAlias.from)
	println(foos.map(it.x))
	f := FooAlias.from
	println(f(5).x)
}

// { dg-output-file "alias-static-value-1.out" }

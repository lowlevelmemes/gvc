// T.name and T.idx of a generic parameter T name its type argument, also
// when that is an enum with a value of that name.
struct Foo {}

enum Col {
	red
	name
}

fn nm[T]() string {
	return T.name
}

fn idx[T]() int {
	return T.idx
}

fn main() {
	println(nm[string]())
	println(nm[int]())
	println(nm[Foo]())
	println(nm[[]int]())
	println(nm[map[string]int]())
	println(nm[&Foo]())
	println(nm[Col]())
	println(idx[int]() == typeof[int]().idx)
	println(Col.name)
}

// { dg-output-file "type-name-generic-1.out" }

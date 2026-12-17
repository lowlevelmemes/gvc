// A generic function specialized with type arguments is a function value,
// as the documentation has it (f := identity[int]), while brackets that do
// not hold types alone still index.
module main

struct Box {
	v int
}

fn identity[T](x T) T {
	return x
}

fn pair[A, B](a A, b B) string {
	return '${a} ${b}'
}

fn apply(f fn (int) int, x int) int {
	return f(x)
}

fn main() {
	f := identity[int]
	println(f(3))
	g := identity[string]
	println(g('hi'))
	println(apply(identity[int], 7))
	p := pair[int, string]
	println(p(1, 'a'))
	b := identity[Box]
	println(b(Box{4}).v)
	r := identity[&Box]
	println(r(&Box{5}).v)
	arr := [10, 20, 30]
	i := 1
	println(arr[i])
	m := {
		'k': 2
	}
	println(m['k'])
	println(arr[int(i) + 1])
}

// { dg-do run }
// { dg-output-file "generic-value.out" }

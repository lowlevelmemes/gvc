// Methods that a module declares on an array or a map type come before
// the builtin ones of that name, and their str() prints the container, as
// with the official compiler (json2 declares these on []Any).
module main

type Any = []Any | int | map[string]Any | string

fn (a []Any) str() string {
	return 'my-array'
}

fn (m map[string]Any) str() string {
	return 'my-map'
}

fn (a Any) str() string {
	return 'my-any'
}

fn (a []Any) first() Any {
	return Any(99)
}

fn (a []Any) count2() int {
	return a.len * 2
}

fn main() {
	values := [Any(1), Any('x')]
	println(values.str())
	println('${values}')
	println(values)
	m := {
		'a': Any(1)
	}
	println(m.str())
	println(m)
	println([Any(1)].str())
	println([[Any(1)]])
	println(Any(values))
	println(values.first())
	println(values.count2())
	ints := [3, 4]
	println(ints.first())
}

// { dg-do run }
// { dg-output-file "container-methods-1.out" }

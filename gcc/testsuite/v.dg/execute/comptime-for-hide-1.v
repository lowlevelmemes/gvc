// The variable of a compile-time loop hides a variable of its name around
// the loop, as with the official compiler.
module main

struct C {
	a int
	b string
}

fn main() {
	f := fn () int {
		return 1
	}
	field := 'outer'
	$for f in C.fields {
		println(f.name)
	}
	$for field in C.fields {
		x := field.name
		println(x)
	}
	println(f())
	println(field)
}

// { dg-output-file "comptime-for-hide-1.out" }

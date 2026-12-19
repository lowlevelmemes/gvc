// Structs declared in functions, as the official compiler has them: each
// function has its own, which print as Name@local@function.
module main

struct Outer {
	a int
}

fn helper() string {
	struct Pt {
		s string
	}
	p := Pt{'q'}
	arr := [Pt{'r'}]
	return '${p} ${arr} ${typeof(p).name}'
}

fn (o Outer) meth() {
	struct Inner {
		v int
	}
	i := Inner{
		v: o.a
	}
	println(i)
}

fn main() {
	println(helper())
	Outer{7}.meth()
	struct Pt {
	mut:
		x int = 3
		y ?int
	}
	mut p := Pt{}
	p.x++
	println(p)
	println(p == Pt{4, none})
}

// { dg-output-file "struct-local-1.out" }

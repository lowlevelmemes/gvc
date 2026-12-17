// @[before_vinit] code, which runs before the V run time is initialized, may
// call only @[before_vinit] functions and C functions, may use only the
// globals and constants that the initialization of the modules does not set,
// and may not use what needs the run time.
module main

interface Shape {
	area() int
}

struct Square {
	side int
}

fn (s Square) area() int {
	return s.side * s.side
}

const dyn = [1, 2, 3]
const computed = compute()

__global (
	heap = [1, 2, 3]
)

fn compute() int {
	return 4
}

fn helper() int { // { dg-message "'helper' is declared here" }
	return 1
}

@[before_vinit]
fn early(s Shape, f fn () int) int {
	mut n := helper() // { dg-error "code cannot call 'helper', which is not" }
	n += dyn.len // { dg-error "cannot use the constant 'dyn', whose value is set at run time" }
	n += computed // { dg-error "cannot use the constant 'computed'" }
	n += heap.len // { dg-error "cannot use the global 'heap', whose initial value is set at run time" }
	a := [1, 2] // { dg-error "cannot make or change a dynamic array" }
	n += a.len
	println('hi') // { dg-error "cannot print" }
	msg := 'n=${n}' // { dg-error "cannot format a value" }
	n += msg.len
	n += s.area() // { dg-error "cannot call a method of an interface" }
	n += f() // { dg-error "cannot call a function value" }
	return n
}

fn main() {
	println(early(Square{2}, compute))
}

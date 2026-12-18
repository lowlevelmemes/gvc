// As with the official compiler, the function types that interface
// methods take and return are the same whatever aliases name them, also
// in options, but for the aliases of their parameters and results.
module main

type MathOp = fn (int, int) int

type OtherOp = fn (int, int) int

type MyInt = int

type AliasedOp = fn (MyInt, MyInt) MyInt

interface Calc {
	op() MathOp
	aliased() AliasedOp
	maybe() ?MathOp
	apply(f MathOp) int
}

struct Adder {}

fn (a Adder) op() OtherOp {
	return fn (x int, y int) int {
		return x + y
	}
}

fn (a Adder) maybe() ?OtherOp {
	return fn (x int, y int) int {
		return x * y
	}
}

fn (a Adder) aliased() MathOp {
	return fn (x int, y int) int {
		return x - y
	}
}

fn (a Adder) apply(f OtherOp) int {
	return f(6, 7)
}

fn main() {
	c := Calc(Adder{})
	println(c.op()(2, 3))
	m := c.maybe() or { panic('none') }
	println(m(4, 5))
	println(c.apply(c.op()))
	println(c.aliased()(9, 4))
}

// { dg-do run }
// { dg-output "5(\r\n|\n|\r)20(\r\n|\n|\r)13(\r\n|\n|\r)5" }

// Function types of other parameters or results are not the same.
module main

type MathOp = fn (int, int) int

type StrOp = fn (string, int) int

interface Calc {
	op() MathOp
}

struct Bad {}

fn (b Bad) op() StrOp {
	return fn (x string, y int) int {
		return x.len + y
	}
}

fn main() {
	c := Calc(Bad{}) // { dg-error "'Bad' does not implement interface 'Calc': method .op. has a different return type" }
	println(c.op()(2, 3))
	use_maybe()
}

type MyInt = int

type AliasedOp = fn (MyInt, MyInt) MyInt

interface Maybe {
	maybe() ?MathOp
}

struct Aliased {}

fn (a Aliased) maybe() ?AliasedOp {
	return none
}

fn use_maybe() {
	m := Maybe(Aliased{}) // { dg-error "'Aliased' does not implement interface 'Maybe': method .maybe. has a different return type" }
	println(m)
}

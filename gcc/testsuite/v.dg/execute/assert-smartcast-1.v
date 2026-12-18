// As with the official compiler, an assert narrows what it tests with
// `is` for the statements after it, a value narrowed to the type tested
// is tested again as it is declared, an option narrowed by `!= none` is
// compared with none as it is declared, and `is` of a named variant
// leaves the value as it is.
module main

struct PtrError {
	Error
	reason string
}

fn (e &PtrError) msg() string {
	return 'ptr ${e.reason}'
}

fn fail() ! {
	return &PtrError{
		reason: 'boom'
	}
}

type Num = int | string

type Outer = Num | bool

type Expr = IntLit(int) | Count(int) | Void

fn main() {
	fail() or {
		assert err is &PtrError
		println(err.reason)
	}
	n := Num('abc')
	assert n is string
	println(n.len)
	o := Outer(Num(1))
	assert o is Num
	if o is Num {
		println('num')
	}
	e := Expr.Count(3)
	assert e is Expr.Count
	assert e !is Expr.IntLit
	println(e)
	mut x := ?int(5)
	assert x != none
	x = 6
	assert x != none
	if x != none {
		println(x)
	}
}

// { dg-do run }
// { dg-output "boom(\r\n|\n|\r)3(\r\n|\n|\r)num(\r\n|\n|\r)Expr.Count\\(3\\)(\r\n|\n|\r)6" }

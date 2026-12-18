// As V's documentation has it, `for x is T {` narrows X in the body.
module main

struct Leaf {
	v int
}

struct Wrap {
	inner &Expr
}

type Expr = Leaf | Wrap

fn main() {
	mut e := Expr(Wrap{
		inner: &Expr(Wrap{
			inner: &Expr(Leaf{7})
		})
	})
	mut depth := 0
	for e is Wrap {
		e = *e.inner
		depth++
	}
	println('${depth} ${e}')
}

// { dg-do run }
// { dg-output "2 Expr\\(Leaf\\{(\r\n|\n|\r)    v: 7(\r\n|\n|\r)\\}\\)" }

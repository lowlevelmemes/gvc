// As with the official compiler, an or block that ends in an error, in a
// function that returns a result, returns that error.
module main

fn parse(s string) !f64 {
	if s == 'x' {
		return error('bad')
	}
	return 1.5
}

fn wrap_err(e IError) IError {
	return error('wrapped: ${e.msg()}')
}

fn a(s string) !f64 {
	return parse(s) or { wrap_err(err) }
}

fn b(s string) !f64 {
	return parse(s) or { error('direct ${err}') }
}

fn main() {
	println(a('y') or { -1.0 })
	a('x') or { println(err) }
	b('x') or { println(err) }
	println(b('z')!)
}

// { dg-output-file "or-error-return-1.out" }

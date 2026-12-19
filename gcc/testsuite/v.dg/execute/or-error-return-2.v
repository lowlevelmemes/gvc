// An or block that ends in an error returns it also from a declaration.
module main

fn parse(s string) !f64 {
	return error('bad')
}

fn c(s string) !f64 {
	x := parse(s) or { error('in decl') }
	return x
}

fn main() {
	c('x') or { println(err) }
}

// { dg-output-file "or-error-return-2.out" }

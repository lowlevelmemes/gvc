// { dg-do compile }
// A function that returns only whether it failed has no value to return, and an
// option no error: both would be lost.

struct Half {
	n int
}

fn (h Half) msg() string {
	return 'half'
}

fn (h Half) code() int {
	return h.n
}

struct Plain {
	n int
}

fn nothing() {}

fn other() ! {}

fn maybe() ? {}

fn a(n int) ! {
	match n {
		1 { return 5 } // { dg-error "cannot use 'int literal' as '!' in return value" }
		2 { return Plain{5} } // { dg-error "cannot use 'Plain' as '!' in return value" }
		3 { return nothing() } // { dg-error "cannot use 'void' as '!' in return value" }
		4 { return Half{5} }
		5 { return error('five') }
		else { return other() }
	}
}

fn b(n int) ? {
	match n {
		1 { return 5 } // { dg-error "cannot use 'int literal' as '.' in return value" }
		2 { return error('two') } // { dg-error "cannot use an error as '.', which holds none: return 'none', or a result, '!'" }
		3 { return none }
		else { return maybe() }
	}
}

fn c(n int) ?int {
	if n == 1 {
		return error('one') // { dg-error "cannot use an error as '.int', which holds none: return 'none', or a result, '!int'" }
	}
	return n
}

fn gen[T](v T) ! {
	return v // { dg-error "cannot use 'int' as '!' in return value" }
}

fn main() {
	a(1) or {}
	b(1) or {}
	c(1) or { 0 }
	gen(5) or {}
}

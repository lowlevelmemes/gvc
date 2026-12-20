// { dg-do compile }
// A block whose value is used gives one, or does not go on.

struct Aa {
	s string
}

fn opt() ?&Aa {
	return none
}

fn res() !string {
	return error('e')
}

fn none_of() ! {
}

fn ret(n int) ! {
	return match n {
		1 { none_of()! } // { dg-error "'match' expression requires an expression with a value as the last statement of every branch" }
		else { error('x') }
	}
}

fn ret2(n int) ! {
	return if n == 1 {
		none_of()! // { dg-error "'if' expression requires an expression with a value as the last statement of every branch" }
	} else {
		error('x')
	}
}

fn main() {
	n := arguments().len
	a := opt() or { println('a') } // { dg-error "'or' block must provide a value of type '&Aa', or leave it" }
	println(a.s)
	println(res() or {}.replace('a', 'b')) // { dg-error "expression requires a non empty 'or {}' block" }
	println(res() or { println('b') }.len) // { dg-error "'or' block must provide a value of type 'string'" }
	m := map[string]&Aa{}
	b := m['b'] or { println('b') } // { dg-error "'or' block must provide a value of type '&Aa'" }
	println(b.s)
	c := chan string{cap: 1}
	d := <-c or { println('d') } // { dg-error "'or' block must provide a value of type 'string'" }
	println(d)
	e := if n > 5 {
		&Aa{'x'}
	} else if n > 4 { // { dg-error "'if' expression requires an expression with a value" }
	} else {
	}
	println(e.s)
	f := match n {
		5 { 'x' }
		else {} // { dg-error "'match' expression requires an expression with a value" }
	}
	println(f)
	g := $if linux { println('g') } $else { println('h') } // { dg-error "expression does not produce a value" }
	println(g)
	_ = if n > 5 { // { dg-error "expression does not produce a value" }
	} else {
	}
}

// The bindings of guards and of match branches live on the heap when
// their address leaves the function, as with the official compiler.
module main

struct P {
mut:
	n int
}

type Expr = Count(int) | Name(string)

fn opt(n int) ?P {
	return P{n}
}

fn pair() ?(int, int) {
	return 3, 4
}

@[noinline]
fn overwrite_stack() int {
	mut filler := [64]int{}
	for i in 0 .. filler.len {
		filler[i] = 0x55555555
	}
	return filler[7]
}

fn guard_stmt(items []int) &int {
	if x := items[1] {
		return &x
	}
	return unsafe { nil }
}

fn guard_ret_if(items []int) &int {
	return if mut x := items[2] {
		p := &x
		x += 100
		p
	} else {
		&int(unsafe { nil })
	}
}

fn opt_addr() &P {
	if v := opt(7) {
		return &v
	}
	return unsafe { nil }
}

fn multi_addr() &int {
	if a, b := pair() {
		_ = a
		return &b
	}
	return unsafe { nil }
}

fn variant_addr(e Expr) &int {
	match e {
		Expr.Count(n) { return &n }
		Expr.Name(_) { return unsafe { nil } }
	}
}

fn main() {
	items := [1, 2, 3]
	a := guard_stmt(items)
	b := guard_ret_if(items)
	c := opt_addr()
	d := multi_addr()
	e := variant_addr(Expr.Count(12))
	overwrite_stack()
	println('${*a} ${*b} ${c.n} ${*d} ${*e} ${items}')
}

// { dg-do run }
// { dg-output-file "guard-binding-heap-1.out" }

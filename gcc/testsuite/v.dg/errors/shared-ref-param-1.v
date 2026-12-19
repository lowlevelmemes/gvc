// A shared parameter is no reference.
// { dg-do compile }

struct Num {
mut:
	a int
}

type Ref = &Num

fn f(shared m &Num) int { // { dg-error "a 'shared' parameter cannot be a reference" }
	lock m {
		m.a++
		return m.a
	}
	return 0
}

fn g(shared m Ref) int { // { dg-error "a 'shared' parameter cannot be a reference" }
	rlock m {
		return m.a
	}
	return 0
}

fn (shared m &Num) inc() { // { dg-error "a 'shared' parameter cannot be a reference" }
	lock m {
		m.a++
	}
}

fn h(shared m &map[string]int) int { // { dg-error "a 'shared' parameter cannot be a reference" }
	return 0
}

fn main() {
	l := fn (shared m &Num) { // { dg-error "a 'shared' parameter cannot be a reference" }
	}
	_ = l
}

// What conditions narrow where a branch leaves the function, also with ||, and
// through immutable variables.
// { dg-do run }
// { dg-output-file "cond-exits-1.out" }

struct P1 {
	n int
	f bool
}

struct Q1 {
	s string
}

type Ty = P1 | Q1

struct Holder {
	t Ty
}

fn both(t Ty, u Ty) int {
	if t !is P1 || u !is P1 {
		return 0
	}
	return t.n + u.n
}

fn also(t Ty) int {
	if t !is P1 || t.n == 3 {
		return 0
	}
	return if t.n == 4 { t.n } else { 7 }
}

fn fails(t Ty) int {
	if t !is P1 || t.n == 99 {
		panic('x')
	}
	return t.n
}

fn with_else(t Ty, k int) int {
	if t !is P1 {
		return -1
	} else if k == 3 {
		return 1
	}
	return t.n
}

fn in_block(t Ty) int {
	if t !is P1 {
		unsafe {
			return -1
		}
	}
	return t.n
}

fn in_match(t Ty, k int) int {
	if t !is P1 {
		match k {
			1 { return -1 }
			else { return -2 }
		}
	}
	return t.n
}

fn endless(t Ty) int {
	if t !is P1 {
		for {
		}
	}
	return t.n
}

fn stored(t Ty, u Ty) int {
	two := t is P1 && u is P1
	if two && t.f && u.f {
		return t.n + u.n
	}
	other := t !is P1 || u !is P1
	if other {
		return 1
	}
	return t.n * u.n
}

fn stored_ref(t &Ty, b bool) int {
	ok := b && t is P1
	again := ok
	return if again { t.n * 2 } else { 0 }
}

fn stored_field(x Holder) int {
	p := x.t is P1
	return if p && x.t.n > 3 { x.t.n } else { 0 }
}

fn stored_loop(ts []Ty) int {
	mut n := 0
	for t in ts {
		p := t is P1
		n += if p { t.n } else { 100 }
	}
	return n
}

fn main() {
	a := Ty(P1{4, true})
	b := Ty(P1{5, false})
	q := Ty(Q1{'x'})
	println('${both(a, b)} ${both(a, q)} ${both(q, a)}')
	println('${also(a)} ${also(b)} ${also(q)}')
	println(fails(a))
	println('${with_else(a, 1)} ${with_else(a, 3)} ${with_else(q, 1)}')
	println('${in_block(a)} ${in_block(q)} ${in_match(a, 1)} ${in_match(q, 2)}')
	println(endless(a))
	println('${stored(a, a)} ${stored(a, b)} ${stored(a, q)}')
	println('${stored_ref(&a, true)} ${stored_ref(&a, false)} ${stored_ref(&q, true)}')
	println('${stored_field(Holder{a})} ${stored_field(Holder{q})}')
	println(stored_loop([a, b, q]))
}

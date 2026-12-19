// As with the official compiler, a value narrowed to a variant of a sum
// that has no method of a name has the method of the sum of that name,
// which takes the sum; a variant's own method comes first.
struct Big {
	n int
}

fn (b Big) scalar() int {
	return b.n * 100
}

type Val = Big | int | string

fn (v Val) scalar() int {
	return match v {
		Big { -1 }
		int { v }
		string { v.len }
	}
}

fn (v Val) name() string {
	return 'Val'
}

struct S {
	v Val
}

fn main() {
	a := Val(5)
	if a is int {
		println(a.scalar())
		println(a.str())
	}
	r := &a
	if r is int {
		println(r.scalar())
	}
	s := S{Val('abc')}
	if s.v is string {
		println(s.v.scalar())
		println(s.v.len)
	}
	match a {
		int { println(a.name()) }
		else {}
	}
	b := Val(Big{3})
	if b is Big {
		println(b.scalar())
	}
}

// { dg-output-file "sum-method-narrowed-1.out" }

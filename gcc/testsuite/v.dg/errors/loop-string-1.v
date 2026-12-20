// A loop changes no string, whose bytes a literal or another string may have.
// { dg-do compile }

struct Holder {
mut:
	s string
}

fn main() {
	mut s := 'abc'
	for mut c in s { // { dg-error "string type is immutable, it cannot be changed" }
		c = `x`
	}
	for mut c in 'abc' { // { dg-error "string type is immutable, it cannot be changed" }
		c++
	}
	mut h := Holder{}
	for mut c in h.s { // { dg-error "string type is immutable, it cannot be changed" }
		c = `x`
	}
	for c in s {
		println(c)
	}
}


// What a single read of a shared map gives is a copy, which no method changes,
// as with the official compiler.
struct C {
mut:
	n int
}

fn (mut c C) bump() {
	c.n++
}

fn main() {
	shared m := {
		'a': C{1}
	}
	shared n := {
		'a': {
			'x': 1
		}
	}
	m['a'].bump() // { dg-error "the receiver of 'bump' is immutable" }
	n['a'].delete('x') // { dg-error "is immutable" }
}

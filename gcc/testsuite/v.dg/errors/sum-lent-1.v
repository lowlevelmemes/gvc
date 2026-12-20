// What a sum holds is not lent to a thread, nor changed by reference in a loop.
struct Aa {
mut:
	p int
}

struct Bb {
mut:
	a [2]Aa
}

type Sum = Aa | Bb

fn work(mut a Aa) {
	a.p++
}

fn main() {
	mut s := Sum(Aa{1})
	if mut s is Aa {
		t := spawn work(mut s) // { dg-error "a thread cannot change the value that a sum type or an option holds, which may be replaced meanwhile" }
		t.wait()
	}
	s = Bb{}
	if mut s is Bb {
		for mut x in s.a { // { dg-error "the elements of a fixed array that a sum type or an option holds cannot be changed in a loop outside 'unsafe'" }
			x.p++
		}
	}
}

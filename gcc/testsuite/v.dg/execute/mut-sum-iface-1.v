// The payload of a sum is passed to a `mut` interface parameter, which changes
// it.
// { dg-do run }

interface Runner {
mut:
	run() int
}

struct Aa {
mut:
	n int
}

fn (mut a Aa) run() int {
	a.n++
	return a.n
}

struct Bb {
	x int
}

type Sum = Aa | Bb

fn go_on(mut r Runner) int {
	return r.run() + r.run()
}

fn main() {
	mut s := Sum(Aa{5})
	if mut s is Aa {
		assert go_on(mut s) == 13
		assert s.n == 7
	}
	assert s == Sum(Aa{7})
}

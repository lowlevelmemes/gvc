// { dg-do run }
// { dg-output-file "iface-ref-param-1.out" }
// A method that takes a reference implements one that takes a `mut` argument,
// as with the official compiler, also where only the run shows it.

interface Any {}

struct Pair {
mut:
	n int
	s string
}

interface Changer {
	take(mut p Pair) string
}

interface Reader {
	take(p &Pair) string
}

struct Reads {}

fn (r Reads) take(p &Pair) string {
	return 'reads ${p.n} ${p.s}'
}

struct Changes {}

fn (c Changes) take(mut p Pair) string {
	p.n++
	p.s += '!'
	return 'changes'
}

struct Values {}

fn (v Values) take(p Pair) string {
	return 'values ${p.n} ${p.s}'
}

fn run(c Changer) {
	mut p := Pair{1, 'one'}
	println(c.take(mut p))
	println('${p.n} ${p.s}')
}

fn what(a Any) {
	println('${a is Changer} ${a is Reader}')
	if a is Changer {
		run(a)
	}
}

fn main() {
	run(Reads{})
	run(Changes{})
	what(Reads{})
	what(Changes{})
	what(Values{})
}

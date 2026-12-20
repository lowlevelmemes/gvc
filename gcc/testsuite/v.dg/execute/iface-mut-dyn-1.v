// { dg-do run }
// { dg-output-file "iface-mut-dyn-1.out" }
// Whether a value implements an interface at run time goes by what its methods
// and fields may change too, and an argument that is `mut` may be changed by
// the methods of an interface that does not say so.

interface Any {}

interface Doer {
	do() int
}

interface MutDoer {
mut:
	do() int
}

interface Filler {
	fill(a []int)
}

interface Named {
mut:
	name string
}

struct Reads {
	name string
}

fn (r Reads) do() int {
	return 7
}

fn (r Reads) fill(mut a []int) {
	a << 5
}

struct Changes {
mut:
	name string
	n    int
}

fn (mut c Changes) do() int {
	c.n++
	return c.n
}

fn (c Changes) fill(a []int) {
	println(a)
}

struct Shares {
mut:
	n int
}

fn (shared s Shares) do() int {
	lock s {
		s.n++
		return s.n
	}
}

fn (s Shares) fill(shared a []int) {}

fn what(a Any) {
	println('${a is Doer} ${a is MutDoer} ${a is Filler} ${a is Named}')
}

fn do(mut d Doer) int {
	return d.do()
}

fn main() {
	what(Reads{})
	what(Changes{})
	what(Shares{})
	mut c := Changes{'c', 5}
	println(do(mut c))
	println(c.n)
	a := Any(c)
	d := a as MutDoer
	println(d is Changes)
}

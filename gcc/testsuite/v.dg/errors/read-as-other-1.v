// { dg-do compile }
// No value is read as one of another type.

struct Aa {
	n int
}

struct Bb {
	s string
}

type Ref = &Bb

type Num = int

fn (n Num) show() int {
	return n
}

fn got(mut x voidptr) {
	x = voidptr(5)
}

fn run(f fn (mut t &Bb)) {
	mut t := &Bb{'t'}
	f(mut t)
	println(t.s)
}

fn main() {
	m := {
		'a': 1
	}
	println(Num.show('text')) // { dg-error "unknown function: Num.show" }
	println(Ref(m)) // { dg-error "cannot cast 'map.string.int' to 'Ref'" }
	c := chan int{cap: 1}
	println(Ref(c)) // { dg-error "cannot cast 'chan int' to 'Ref' outside 'unsafe'" }
	println(bool(5)) // { dg-error "cannot cast to bool" }
	run(got) // { dg-error "reads a voidptr as a reference to a type" }
	println(true == 'a') // { dg-error "cannot compare 'bool' with 'string'" }
	println(&Aa{1} == 1.5) // { dg-error "cannot compare '&Aa' with 'float literal'" }
	println(&Aa{1} == &Bb{'b'}) // { dg-error "cannot compare '&Aa' with '&Bb'" }
	println(?int(1) == 1) // { dg-error "cannot compare '.int' with 'int literal'" }
	println('abc'[true]) // { dg-error "an index must be an integer, not 'bool'" }
	a := [1, 2]!
	println(a['x']) // { dg-error "an index must be an integer, not 'string'" }
}

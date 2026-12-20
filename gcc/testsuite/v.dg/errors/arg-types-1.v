// { dg-do compile }
// The arguments that a method of an interface changes, shared ones, and options
// in generic functions are of the types of the parameters.

struct Pp {
mut:
	a string
}

struct Qq {
mut:
	a int
}

interface Fills {
	fill(mut p Pp)
	list(mut a []int)
}

fn locks(shared p Pp) {
	lock p {
		p.a = 'x'
	}
}

fn give(mut a ?[]int) {
	a = [7, 8, 9]
}

fn through[T](mut x ?T) {
	give(mut x) // { dg-error "cannot use '.string' as 'mut ...int' argument" }
}

fn use(f Fills) {
	mut q := Qq{5}
	f.fill(mut q) // { dg-error "cannot use 'Qq' as 'mut Pp' argument of 'fill'" }
	mut s := 'text'
	f.list(mut s) // { dg-error "cannot use 'string' as 'mut ..int' argument of 'list'" }
}

fn main() {
	shared q := Qq{5}
	locks(shared q) // { dg-error "cannot use 'Qq' as 'shared Pp' argument" }
	mut o := ?string('abc')
	through(mut o)
}

// As with the official compiler, an option that is none where it is
// given a value of its payload type holds that payload afterwards in that
// branch: in the branch of `x == none` and in what follows `x != none`.
// A value of another type, such as a variant of a sum, narrows nothing.
struct Foo {
mut:
	test bool
	n    int
}

type Num = f64 | int

fn first(o ?int) int {
	mut x := o
	if x == none {
		x = 7
		return x + 1
	}
	return -1
}

fn other(o ?int) int {
	mut x := o
	if x != none {
		return -1
	} else {
		x = 4
		return x * 2
	}
}

fn sum(o ?Num) string {
	mut x := o
	if none == x {
		x = int(5)
		return '${typeof(x).name}'
	}
	return '-'
}

fn lit(o ?f64) string {
	mut x := o
	if x == none {
		x = 5
		return '${typeof(x).name} ${x}'
	}
	return '-'
}

fn main() {
	mut foo := ?Foo(none)
	if foo == none {
		foo = Foo{}
		foo.test = true
		foo.n = 3
	}
	assert foo != none
	println(foo?.test)
	println(foo?.n)
	println(first(none))
	println(other(none))
	println(sum(none))
	println(lit(none))
}

// { dg-output-file "opt-assign-narrow-1.out" }

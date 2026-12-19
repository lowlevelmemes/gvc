// As with the official compiler, a struct literal may be a `mut` argument
// where the parameter's type is a type parameter.
struct St {
mut:
	a int
}

struct Dd {}

fn (d &Dd) dec[T](mut t T) T {
	t.a++
	return t
}

fn gen[T](mut t T) T {
	return t
}

fn main() {
	d := Dd{}
	println(d.dec(mut St{ a: 1 }))
	println(gen(mut St{ a: 2 }))
}

// { dg-output-file "mut-generic-lit-1.out" }

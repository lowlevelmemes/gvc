// As with the official compiler, a struct literal may not be a `mut`
// argument where the parameter's type is not a type parameter.
struct St {
mut:
	a int
}

fn plain(mut t St) St {
	t.a++
	return t
}

fn main() {
	println(plain(mut St{ a: 3 })) // { dg-error "cannot pass a struct initialization as .mut." }
}

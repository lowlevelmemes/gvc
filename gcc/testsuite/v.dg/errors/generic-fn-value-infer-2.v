// As with the official compiler, a generic function used as a value takes
// its type arguments from the function type expected of it only as the
// argument of a call.
type Fn = fn (int) int

struct Holder {
	f Fn
}

fn twice[T](x T) T {
	return x + x
}

fn main() {
	mut fs := []Fn{}
	fs << twice // { dg-error "needs type arguments" }
	h := Holder{
		f: twice // { dg-error "needs type arguments" }
	}
	g := Fn(twice) // { dg-error "needs type arguments" }
	println(fs.len)
	println(h.f(1))
	println(g(1))
}

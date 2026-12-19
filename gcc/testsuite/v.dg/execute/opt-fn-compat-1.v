// As with the official compiler, an option of a function converts to an
// option of a function of a compatible type, here one whose parameter is a
// reference to an alias of the same struct.
type Baz = Foo

@[heap]
struct Foo {
	a  int = 123
	cb ?fn (&Foo)
}

@[heap]
struct Bar {
	a  int = 321
	cb ?fn (&Baz)
}

fn main() {
	b := Foo{
		cb: fn (a &Foo) {
			println(a.a)
		}
	}
	w := Bar{
		cb: b.cb
	}
	if f := w.cb {
		f(&Foo{})
	}
	z := Bar{
		cb: Foo{}.cb
	}
	println(z.cb == none)
}

// { dg-output-file "opt-fn-compat-1.out" }

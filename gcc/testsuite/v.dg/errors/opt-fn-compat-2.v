// Options of functions convert only where the functions do: the official
// compiler refuses options of functions of other parameter types, and a
// function whose parameter is a reference stands for one whose parameter
// is a voidptr only in unsafe code, as with functions that are not options,
// while one whose parameter is a voidptr stands for any.
module main

struct Foo {
	cb ?fn (&Foo)
}

struct Num {
	cb ?fn (int)
}

struct Text {
	cb ?fn (string)
}

struct Raw {
	cb ?fn (voidptr)
}

fn main() {
	f := Foo{}
	n := Num{}
	t := Text{
		cb: n.cb // { dg-error "cannot use" }
	}
	r := Raw{
		cb: f.cb // { dg-error "reads a voidptr as a reference to a type" }
	}
	back := Foo{
		cb: r.cb
	}
	ok := Raw{
		cb: unsafe { f.cb }
	}
	_ = t
	_ = back
	_ = ok
}

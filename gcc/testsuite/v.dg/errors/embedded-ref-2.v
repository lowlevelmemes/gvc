// The methods of a struct are promoted through an embedded reference to
// it, `&Inner`, but not through an alias of one, through which only its
// fields are, as with the official compiler.

struct Inner {
	value int = 3
}

fn (i &Inner) describe() string {
	return 'inner ${i.value}'
}

type InnerPtr = &Inner

struct Outer {
	InnerPtr
}

struct Direct {
	&Inner
}

fn main() {
	d := Direct{
		value: 1
	}
	println(d.describe())
	a := Outer{
		value: 7
	}
	println(a.describe()) // { dg-error "has no method .describe." }
}

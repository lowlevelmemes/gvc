// The fields of a struct are promoted through an embedded reference to
// it, `&Inner` or an alias of one, and a literal that gives them makes
// the struct, with its defaults for the others; `&Inner` prints as the
// struct, as with the official compiler.

struct Inner {
	value int = 3
	name  string
mut:
	count int
}

type InnerPtr = &Inner

struct Outer {
	InnerPtr
	own int
}

struct Direct {
	&Inner
}

fn main() {
	a := Outer{
		value: 7
	}
	println(a.value)
	println(a.name.len)
	mut c := Outer{
		value: 9
		name:  'x'
	}
	c.count = 10
	println('${c.value} ${c.name} ${c.count}')
	inner := &Inner{
		value: 42
	}
	d := Outer{
		InnerPtr: inner
		own:      1
	}
	println('${d.value} ${d.own}')
	e := Direct{
		name: 'direct'
	}
	println('${e.value} ${e.name}')
	println(a)
	println(e)
}

// { dg-output-file "embedded-ref-1.out" }

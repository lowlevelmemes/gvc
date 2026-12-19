// As with the official compiler, anonymous structs with the same fields,
// of the same types in the same order, are the same type, and an
// anonymous struct type may be given to a literal of it.
fn t() int {
	return 123
}

fn r(a struct { name string age int }) string {
	return '${a.name} ${a.age}'
}

fn main() {
	mut a := struct {
		name: 'Foo'
		age:  t()
	}
	println(r(a))
	println(r(struct { name: 'Bar', age: t() }))
	a.age = 2
	println(r(a))
	mut s := struct {
		foo string
		bar int
	}{}
	println(s.foo == '')
	s.foo = 'foo'
	s.bar = 1
	println('${s.foo} ${s.bar}')
}

// { dg-output-file "anon-struct-alike-1.out" }

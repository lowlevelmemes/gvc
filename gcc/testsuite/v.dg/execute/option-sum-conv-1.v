// As with the official compiler, an option of a variant of a sum or of a
// type that implements an interface converts to an option of the sum or
// the interface; an option that is a variant itself is that variant.
module main

type Num = int | string

type Any = ?int | string

interface Named {
	name() string
}

struct Cat {}

fn (c Cat) name() string {
	return 'cat'
}

fn main() {
	mut a := ?Num(none)
	a = ?int(5)
	println(a)
	a = ?string(none)
	println(a)
	mut n := ?Named(none)
	n = ?Cat(Cat{})
	if x := n {
		println(x.name())
	}
	mut m := map[string]?Any{}
	m['x'] = ?int(none)
	println(m)
	b := ?Any(?int(3))
	println(b)
}

// { dg-do run }
// { dg-output "Option\\(Num\\(5\\)\\)(\r\n|\n|\r)Option\\(none\\)(\r\n|\n|\r)cat(\r\n|\n|\r)\\{'x': Option\\(Any\\(Option\\(none\\)\\)\\)\\}(\r\n|\n|\r)Option\\(Any\\(Option\\(3\\)\\)\\)" }

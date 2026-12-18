// The operand of `as` on a sum is evaluated once, also a field of what a
// call gives, as with the official compiler.
type Numbers = int | string

struct Values {
	value Numbers
}

struct Wrapper {
	element []Values
mut:
	index int
}

fn (mut w Wrapper) get() Values {
	w.index++
	return w.element[0]
}

fn main() {
	mut w := Wrapper{
		element: [Values{
			value: 1
		}]
	}
	println(w.get().value as int)
	println(w.index)
}

// { dg-do run }
// { dg-output "1(\r\n|\n|\r)1" }

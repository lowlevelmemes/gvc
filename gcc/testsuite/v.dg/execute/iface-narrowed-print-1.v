// { dg-do run }
// { dg-output-file "iface-narrowed-print-1.out" }

interface Abc {}

struct Xyz {
	a int
}

struct WithStr {}

fn (w WithStr) str() string {
	return 'custom'
}

enum Color {
	red
}

// A value that a smart cast narrows from an interface is a reference to
// what it holds, as V's documentation has it: println prints it after
// `&`, and so does an interpolation of a struct.
fn show(d Abc) {
	if d is Xyz {
		println(d)
		println('${d}')
		println('${d:s}')
	} else if d is int {
		println(d)
		println('${d}')
	} else if d is string {
		println(d)
		println('${d}')
	} else if d is WithStr {
		println(d)
		println('${d}')
	} else if d is []int {
		println(d)
		println('${d}')
	} else if d is Color {
		println(d)
		println('${d}')
	}
	match d {
		Xyz {
			println(d)
		}
		int {
			println(d)
		}
		else {}
	}
}

fn main() {
	show(Abc(Xyz{1}))
	show(Abc(5))
	show(Abc('s'))
	show(Abc(WithStr{}))
	show(Abc([1, 2]))
	show(Abc(Color.red))
	x := Xyz{2}
	show(Abc(&x))
}

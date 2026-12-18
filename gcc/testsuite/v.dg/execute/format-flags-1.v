// As with the official compiler, a format of an option formats its
// payload, or the zero value of none; one without a type of a reference
// to a number formats the number; and a rune is its number with a sign or
// with zeros to pad it, and its character otherwise.
struct P {
	x int
}

fn main() {
	r := rune(65)
	println('[${r}][${r:5}][${r:05}][${r:-5}][${r:+}][${r:+5}][${r:0}]')
	mut value := ?int(42)
	nothing := ?int(none)
	println('[${value:6}][${value:06}][${value:+}][${nothing:+}][${nothing:+6}][${value:0-+6}]')
	mut integer := 42
	println('[${&integer:5}][${&integer:-5}][${&integer:05}][${&integer:+}][${&integer:-+6}]')
	f := ?f64(2.5)
	println('[${f:+8}][${f:6}]')
	p := ?P(P{3})
	q := ?P(none)
	println('[${p:3}][${q:3}]')
	s := ?string('hi')
	println('[${s:6}][${s:-6}]')
	value = 7
	println('[${value:3}]')
}

// { dg-do run }
// { dg-output-file "format-flags-1.out" }

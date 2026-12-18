// As with the official compiler: a null reference prints as `nil` in an
// array or a map, as `&0` (a `&` for each level) in a fixed array, and as
// `&nil` in a struct field; the elements of a fixed array field are
// indented as the struct; a reference to an enum with a str() of its own
// prints after `&`; and the str() that every type has satisfies a
// `str() string` of an interface.
module main

struct E {
	x int
}

struct H {
	p  &E = unsafe { nil }
	fa [2]E
	da []E
}

enum Colour {
	red
	green
}

fn (c Colour) str() string {
	return 'colour ${int(c)}'
}

struct Figure {
	c Colour
}

interface Stringer {
	str() string
}

fn main() {
	fa := unsafe { [2]&E{} }
	println(fa)
	da := [&E(unsafe { nil })]
	println(da)
	m := {
		'a': &E(unsafe { nil })
	}
	println(m)
	ffa := unsafe { [2]&&E{} }
	println(ffa)
	h := H{
		da: [E{1}]
	}
	println(h)
	c := Colour.green
	println('${&c}')
	s := Stringer(Figure{.red})
	println(s.str())
	println(s)
}

// { dg-do run }
// { dg-output-file "print-containers-1.out" }

// Structs with shared fields compare what those fields hold, also where
// interfaces compare them by value, as with the official compiler.

interface Eq {}

struct S {
	text   shared string
	values shared []int
	n      int
}

fn main() {
	a := S{
		text:   'hi'
		values: [1, 2]
		n:      1
	}
	b := S{
		text:   'hi'
		values: [1, 2]
		n:      1
	}
	c := S{
		text:   'ho'
		values: [1, 2]
		n:      1
	}
	println(a == b)
	println(a == c)
	println(a != c)
	println(Eq(a) == Eq(b))
	println(Eq(a) == Eq(c))
}

// { dg-output-file "shared-field-eq-1.out" }

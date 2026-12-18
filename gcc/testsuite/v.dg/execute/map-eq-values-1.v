// { dg-do run }
// { dg-output-file "map-eq-values-1.out" }

fn main() {
	// Maps of other keys with values of the same type compare alike.
	a := {
		1: 10
	}
	b := {
		1: 10
	}
	c := {
		'x': 10
	}
	d := {
		'x': 11
	}
	println(a == b)
	println(c == d)
	e := {
		u8(1): 10
	}
	println(e == e.clone())
}

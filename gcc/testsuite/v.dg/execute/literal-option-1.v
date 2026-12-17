// A literal for an option or a reference is one of the type that they
// hold.
fn foo() u8 {
	return 123
}

struct P {
	x int
}

fn take(p &P) int {
	return p.x
}

fn main() {
	a := ?[3]u8{}
	println(a == none)
	c := ?[3]u8{
		init: 2
	}
	println(c?)
	d := ?[3]u8{
		init: foo()
	}
	println(d?)
	println(take(x: 4))
	e := ?P{
		x: 5
	}
	println(e?.x)
}

// { dg-do run }
// { dg-output-file "literal-option-1.out" }

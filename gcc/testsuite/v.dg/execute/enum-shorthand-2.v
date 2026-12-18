// Enum shorthands take their type, as with the official compiler, from the
// other operand of a comparison on either side, from the elements of `in`,
// from the target of a cast to an option, from the enum that a reference
// refers to, from the first enum value of the arms of an if or a match,
// also where the value is of a sum.
enum Color {
	red
	green
	blue
}

enum Shade {
	red
	dark
}

type Paint = Color | string

type TwoEnums = Color | Shade

fn pick(k int) Paint {
	return match k {
		1 { Color.green }
		else { .blue }
	}
}

fn pick2(k int) TwoEnums {
	return match k {
		1 { Shade.dark }
		else { .red }
	}
}

fn main() {
	c := Color.green
	assert .green == c
	assert (if true { .green } else { .red }) == c
	assert .blue in [Color.red, Color.blue]
	o := ?Color(.red)
	println(o)
	r := &c
	assert r == .green
	assert .green == r
	println(pick(2))
	println(pick(1))
	x := pick2(2)
	println(x)
	println(x is Shade)
}

// { dg-do run }
// { dg-output-file "enum-shorthand-2.out" }

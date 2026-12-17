// An if or a match whose branches are arrays of the element type is
// appended element by element, as with the official V compiler.
module main

fn be(v int) []u8 {
	return [u8(v)]
}

fn main() {
	mut d := []u8{}
	for size in [4, 8] {
		d << if size == 4 { be(1) } else { be(2) }
	}
	x := true
	d << if x { [u8(7), 8] } else { []u8{} }
	d << match x {
		true { be(9) }
		false { []u8{} }
	}
	println(d)
}

// { dg-do run }
// { dg-output-file "push-if-array-1.out" }

// A type that is larger than any object can be is an error: its size and the
// offsets into it would wrap around.
// { dg-do compile }

struct Two { // { dg-error "type 'Two' is too large" }
	a [9223372036854775807]u8
	b [9223372036854775807]u8
	c int
}

struct Fits {
	a [9223372036854775800]u8
}

type Sum = Fits | int // { dg-error "type 'Sum' is too large" }

fn main() {
	println((&Two{}).c)
	println(sizeof(?Fits))
	println(sizeof(Sum))
	a := &[4611686018427387904]int{} // { dg-error "type '.4611686018427387904.int' is too large" }
	println(a.len)
	b := &[4294967296][4294967296]u8{} // { dg-error "type '.4294967296..4294967296.u8' is too large" }
	println(b.len)
}

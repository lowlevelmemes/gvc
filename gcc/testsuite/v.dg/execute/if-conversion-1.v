// { dg-do run }
// { dg-output-file "if-conversion-1.out" }
// Conversions of an if or a match whose branches give another numeric type.

struct Face {
	up   f64
	down f64
}

fn pick(f Face) int {
	return int(if f.up != 0 { f.up } else { f.down })
}

fn f(c bool) {
	x := 2.75
	y := 300
	z := u8(7)
	println(int(if c { x } else { 1.5 }))
	println(u8(if c { y } else { y + 1 }))
	println(i64(if c { z } else { 3 }))
	println(u64(if c { 0xffffffffffffffff } else { 1 }))
	println(int(match c {
		true { x }
		else { 1.5 }
	}))
	println(f32(if c { x } else { 1 }))
}

fn main() {
	println(pick(Face{0.0, 7.9}))
	println(pick(Face{4.2, 7.9}))
	f(true)
	f(false)
}

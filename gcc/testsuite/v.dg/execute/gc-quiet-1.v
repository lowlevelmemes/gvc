// The collector's warnings are silent by default, as with the official
// compiler, as those of large blocks allocated again and again.
module main

fn main() {
	mut total := 0
	for i in 0 .. 64 {
		big := []u8{len: 8 << 20, init: u8(i)}
		total += big[big.len - 1]
	}
	println(total)
}

// { dg-do run }
// { dg-output-file "gc-quiet-1.out" }

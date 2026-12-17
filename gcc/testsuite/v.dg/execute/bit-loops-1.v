// Loops that count the bits of a value: the optimizers count their
// iterations with the bit builtins of the precision of the value.
module main

@[noinline]
fn set_bits(x u64) int {
	mut v := x
	mut n := 0
	for v != 0 {
		v &= v - 1
		n++
	}
	return n
}

@[noinline]
fn set_bits_32(x u32) int {
	mut v := x
	mut n := 0
	for v != 0 {
		v &= v - 1
		n++
	}
	return n
}

@[noinline]
fn trailing_zeros(x u64) int {
	mut v := x
	mut n := 0
	for v & 1 == 0 {
		v >>= 1
		n++
	}
	return n
}

@[noinline]
fn leading_zeros(x u64) int {
	mut v := x
	mut n := 0
	for v & (u64(1) << 63) == 0 {
		v <<= 1
		n++
	}
	return n
}

fn main() {
	println(set_bits(0xf0f0_0000_0000_0001))
	println(set_bits_32(0x8000_00ff))
	println(trailing_zeros(0x100))
	println(leading_zeros(0x100))
}

// { dg-do run }
// { dg-output-file "bit-loops-1.out" }

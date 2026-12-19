@[translated]
module main

// As with the official compiler, a compound shift of a translated file by the
// width of what it shifts or more gives 0, also of bools and enums in arrays,
// where `x << 40` is refused.
enum Code {
	neg = -1
}

fn main() {
	mut flags := [true, true, true]
	flags[0] <<= 40
	flags[1] >>= 40
	flags[2] >>>= 40
	println(flags)
	mut small := [i8(-1)]
	small[0] >>= 40
	println(small)
	mut codes := [Code.neg]
	codes[0] <<= 40
	println(int(codes[0]))
	mut b := u16(1)
	b <<= 40
	println(b)
}

// { dg-output-file "translated-shift-2.out" }

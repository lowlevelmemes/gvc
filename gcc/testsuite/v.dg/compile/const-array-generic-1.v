// A constant array that only generic functions use, which is made outside
// any function, compiles.
module main

const salts = [
	u32(0xefd8c55b), 0xa1c57493, 0x174c3763,
]

fn salt[T](x T) u32 {
	return salts[int(x)]
}

fn main() {
}

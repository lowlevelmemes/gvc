// { dg-output-file "byte-param-name-1.out" }
// Parameters named `byte`, grouped ones included.
fn grouped(byte, other u8) int {
	return int(byte) + int(other)
}

fn after(other, byte u8) int {
	return int(other) * int(byte)
}

fn main() {
	println(grouped(20, 22))
	println(after(4, 5))
}

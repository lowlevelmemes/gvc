// As with the official compiler, arrays and maps cast between element
// types laid out alike, the same under aliases or references and voidptrs,
// and a fixed array is cast from the first elements of an array, with
// zeros past its end.
type Bytes = []u8
type MyU8 = u8
type Quad = [4]u8
type Counts = map[string]int
type Score = int

fn main() {
	u8s := [u8(1), 2, 3]
	b := Bytes(u8s)
	println(b.hex())
	mine := []MyU8(u8s)
	println(mine[1])
	println([]u8(mine) == u8s)
	fixed := [u8(1), 2, 3, 4]!
	q := Quad(fixed)
	println(q[3])
	five := [u8(5), 6, 7, 8, 9]
	from_dyn := [4]u8(five)
	println(from_dyn)
	two := [u8(9), 8]
	short := [4]u8(two)
	println(short)
	m := map[string]Score{}
	c := Counts(m)
	println(c.len)
	x := 5
	ptrs := [&x]
	raw := []voidptr(ptrs)
	println(raw.len)
}

// { dg-output-file "array-cast-layout-1.out" }

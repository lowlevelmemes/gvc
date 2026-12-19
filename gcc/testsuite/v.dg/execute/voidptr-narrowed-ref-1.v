// voidptr(p) of a reference p that a condition narrows to what it refers
// to is the reference, as with the official compiler.
struct Small {
	value int
}

struct Wide {
	padding [3]i64
	value   int
}

type Both = Small | Wide

struct Fields {
	pointer &Both
}

fn main() {
	pointer := &Both(Small{3})
	fields := Fields{
		pointer: pointer
	}
	address := voidptr(fields.pointer)
	assert fields.pointer is Small
	println(voidptr(fields.pointer) == address)
	println(voidptr(fields.pointer) == voidptr(pointer))
	if pointer is Small {
		println(voidptr(pointer) == address)
		println(pointer.value)
	}
}

// { dg-output-file "voidptr-narrowed-ref-1.out" }

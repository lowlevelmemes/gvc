// { dg-do run }
// { dg-output-file "array-ref-cast-1.out" }

type Bytes = []u8

struct Header {
mut:
	first  u8
	second u8
}

fn (mut b Bytes) header() &[]u8 {
	return unsafe { &[]u8(b) }
}

fn retained(n u8) &[]u8 {
	mut bytes := [n]
	p := &[]u8((bytes))
	bytes << u8(42)
	return p
}

fn from_value(bytes Bytes) &[]u8 {
	return &[]u8(bytes)
}

fn main() {
	// A reference to anything but an array of the address of a dynamic
	// array refers to its elements.
	mut buf := []u8{len: 4}
	p := unsafe { &u8(&buf) }
	unsafe {
		p[0] = `A`
		p[1] = `B`
	}
	println(buf[..2].bytestr())
	h := unsafe { &Header(&buf) }
	unsafe {
		h.first = `x`
	}
	println(buf[0].ascii_str())
	w := unsafe { &u16(&buf) }
	println(unsafe { *w })
	// To an array, it keeps the address of the array.
	mut arr := [1, 2]
	ah := unsafe { &array(&arr) }
	println(unsafe { ah.len })
	// `&[]u8(a)` refers to the array a, also through an alias.
	mut bytes := Bytes([u8(11)])
	r := &[]u8(bytes)
	e := unsafe { &[]u8(&bytes) }
	rc := bytes.header()
	bytes << u8(22)
	println(*r)
	println(voidptr(r) == voidptr(e))
	println(voidptr(r) == voidptr(rc))
	// And keeps it alive.
	a := retained(11)
	b := retained(22)
	println(*a)
	println(*b)
	println(*from_value(Bytes([u8(33)])))
	// `&Alias(a)` and other arrays are copies.
	c := &Bytes(bytes)
	bytes << u8(33)
	println(c.len)
	t := &[]u8(if bytes.len > 0 { [u8(1)] } else { [u8(2), 3] })
	println(*t)
}

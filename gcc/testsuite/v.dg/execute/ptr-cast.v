// &Type(x) is a pointer cast also when a field, an index or a method
// call follows it: &Type(x).field is (&Type(x)).field.
struct Header {
	kind   u32
	length u32
}

fn (h &Header) total() u32 {
	return h.kind + h.length
}

fn main() {
	h := Header{
		kind:   2
		length: 40
	}
	p := voidptr(&h)
	println(unsafe { &Header(p).length })
	println(unsafe { &Header(p).total() })
	words := [u32(5), 6, 7]
	println(unsafe { &u32(words.data)[2] })
	if unsafe { &Header(p).length >= 40 } {
		println('ok')
	}
}

// { dg-do run }
// { dg-output-file "ptr-cast.out" }

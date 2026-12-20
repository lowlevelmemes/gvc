// The fields of a @[packed] struct are not aligned.
@[packed]
struct DescPtr {
mut:
	size    u16
	address u64
}

@[packed]
struct Header {
	kind u8
	len  u32
	tag  u16
}

fn main() {
	mut p := DescPtr{
		size:    0x67
		address: 0x1234_5678_9abc
	}
	println(sizeof(DescPtr))
	println(unsafe { u64(voidptr(&p.address)) - u64(voidptr(&p)) })
	println(sizeof(Header))
	p.address++
	println(p.address)
}

// { dg-do run }
// { dg-output-file "packed.out" }

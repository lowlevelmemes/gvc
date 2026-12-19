// { dg-options "-Werror" }
// As with the official compiler, parentheses do not change what a mut
// struct parameter is: the reference to the caller's value, which passes
// where a voidptr is expected without the deprecation of taking the
// address of a value there, and compares with nil.
struct Header {
mut:
	prev u64
}

struct Magazine {
mut:
	next &Magazine = unsafe { nil }
	id   int
}

struct Depot {
mut:
	head &Magazine  = unsafe { nil }
	tail &&Magazine = unsafe { nil }
}

fn paren_address(mut hdr Header) u64 {
	return u64((hdr))
}

fn paren_is_nil(mut hdr Header) bool {
	return (hdr) == unsafe { nil }
}

fn identity(p voidptr) voidptr {
	return p
}

fn as_voidptr(mut hdr Header) u64 {
	return u64(identity(hdr))
}

fn paren_as_voidptr(mut hdr Header) u64 {
	return u64(identity((hdr)))
}

fn (mut d Depot) insert_tail(mut mag Magazine) {
	unsafe {
		*d.tail = (mag)
		d.tail = &mag.next
	}
}

fn main() {
	mut header := Header{}
	println(paren_address(mut header) == u64(&header))
	println(paren_is_nil(mut header))
	println(as_voidptr(mut header) == u64(&header))
	println(paren_as_voidptr(mut header) == u64(&header))
	mut depot := Depot{}
	unsafe {
		depot.tail = &depot.head
	}
	mut first := &Magazine{
		id: 1
	}
	depot.insert_tail(mut first)
	println(depot.head == first)
	println(depot.head.id)
}

// { dg-output-file "mut-param-paren-1.out" }

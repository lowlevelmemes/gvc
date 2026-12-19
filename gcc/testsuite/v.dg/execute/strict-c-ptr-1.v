// The official compiler converts to charptr and byteptr without a warning, also
// 0, and takes 0 for an option of a reference, which then holds a null one.
struct Node {
	id int
}

struct Chunk {
mut:
	next ?&Node
	data charptr = charptr(0)
}

struct Data {
	p voidptr
}

fn get() voidptr {
	return unsafe { nil }
}

fn main() {
	buf := get()
	a := charptr(buf)
	b := byteptr(buf)
	c := &Node(buf)
	d := &u64(get())
	e := &u8(Data{}.p)
	f := byteptr(0)
	println(isnil(a) && isnil(b) && isnil(c) && isnil(d) && isnil(e) && isnil(f))
	mut k := Chunk{
		next: 0
	}
	if p := k.next {
		println(isnil(p))
	}
	k.next = 0
	println(k.next == none)
	println(isnil(k.data))
}

// { dg-do run }
// { dg-options "-fv-strictly-conforming -Werror" }

// { dg-output-file "strict-c-ptr-1.out" }

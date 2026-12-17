// A mut loop variable, and an interface smartcast to its concrete type,
// refer to a value elsewhere: they pass where a reference to it is
// expected.
interface Res {
	id() int
}

struct Sock {
mut:
	n int
}

fn (s Sock) id() int {
	return s.n
}

struct Slab {
	size u64
}

fn slab_for(mut slabs []Slab, size u64) ?&Slab {
	for mut s in slabs {
		if s.size >= size {
			return unsafe { s }
		}
	}
	return none
}

fn get_sock(mut res Res) &Sock {
	mut sock := &Sock(unsafe { nil })
	if mut res is Sock {
		sock = res
	}
	return sock
}

fn main() {
	mut slabs := [Slab{8}, Slab{64}]
	s := slab_for(mut slabs, 32) or { panic('none') }
	println(s.size)
	println(voidptr(s) == unsafe { voidptr(&slabs[1]) })
	mut r := Res(Sock{5})
	sk := get_sock(mut r)
	println(sk.n)
}

// { dg-do run }
// { dg-output-file "mut-alias-ref.out" }

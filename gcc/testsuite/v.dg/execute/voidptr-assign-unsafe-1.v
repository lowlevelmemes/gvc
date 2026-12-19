// A voidptr is assigned to a reference in unsafe code, as with the official
// compiler.
struct Node {
	val  int
	next &Node = unsafe { nil }
}

fn main() {
	mut a := Node{
		val: 3
	}
	mut p := &a
	println(p.val)
	unsafe {
		p = voidptr(0)
	}
	println(isnil(p))
	q := voidptr(&a)
	unsafe {
		p = q
	}
	println(p.val)
}

// { dg-output-file "voidptr-assign-unsafe-1.out" }

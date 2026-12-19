// As V's documentation has it, a voidptr passed to a `mut` parameter is the
// reference that the parameter is: it is neither copied nor read before, and
// a `mut` parameter of a voidptr refers to the pointer itself.
type Raw = voidptr

struct Item {
mut:
	v int
}

struct Holder {
mut:
	p voidptr
}

fn fill(mut i Item) {
	i.v += 4
}

fn is_null(mut i Item) bool {
	return isnil(&i)
}

fn add(mut a []int) {
	a << 1
}

fn clear(mut p Raw) {
	p = Raw(unsafe { nil })
}

fn main() {
	mut i := Item{}
	mut r := voidptr(&i)
	unsafe { fill(mut r) }
	println(i.v)
	mut h := Holder{
		p: voidptr(&i)
	}
	unsafe { fill(mut h.p) }
	println(i.v)
	mut a := [3]
	mut q := voidptr(&a)
	unsafe { add(mut q) }
	println(a)
	mut n := unsafe { nil }
	println(unsafe { is_null(mut n) })
	mut w := Raw(voidptr(&i))
	clear(mut w)
	println(isnil(voidptr(w)))
}

// { dg-output-file "voidptr-mut-arg-1.out" }

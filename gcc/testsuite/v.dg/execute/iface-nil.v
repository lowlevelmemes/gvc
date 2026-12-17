// &Iface(nil) is a null reference to an interface value, and &Iface(ref)
// one to an interface value that refers to what ref refers to.
interface Res {
	id() int
}

struct A {
	n int
}

fn (a A) id() int {
	return a.n
}

fn main() {
	r := &Res(unsafe { nil })
	println(voidptr(r) == unsafe { nil })
	a := &A{7}
	r2 := &Res(a)
	println(r2.id())
}

// { dg-do run }
// { dg-output-file "iface-nil.out" }

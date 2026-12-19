// A method whose receiver is a value is bound to a copy of the value that a
// reference refers to at that time, as with the official compiler, and each
// call has a copy of its own.
struct Foo {
mut:
	i int
}

fn (f Foo) get() int {
	return f.i
}

fn (f_ Foo) set_val(a int) int {
	mut f := unsafe { &f_ }
	old := f.i
	f.i = a
	return old
}

fn (f &Foo) by_ref() int {
	return f.i
}

struct Holder {
	f &Foo
}

fn main() {
	mut f := &Foo{
		i: 1
	}
	get := f.get
	set_val := f.set_val
	by_ref := unsafe { f.by_ref }
	h := Holder{f}
	held := h.f.get
	f.i = 2
	println('${get()} ${by_ref()} ${held()}')
	println('${set_val(3)} ${set_val(5)} ${f.i}')
}

// { dg-output-file "bound-method-ref-1.out" }

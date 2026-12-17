// As V's documentation has it, a function or a method that @[unsafe] marks
// is called only in unsafe code, as are the official builtin module's
// malloc(), free() and array.free().
module main

struct Res {
	n int
}

@[unsafe]
fn (r &Res) release() {}

@[unsafe]
fn risky() int {
	return 1
}

@[unsafe]
fn wrapper() int {
	return risky()
}

fn main() {
	n := risky() // { dg-error "function 'risky' must be called from an 'unsafe' block" }
	p := malloc(16) // { dg-error "function 'malloc' must be called from an 'unsafe' block" }
	r := Res{1}
	r.release() // { dg-error "method 'Res.release' must be called from an 'unsafe' block" }
	mut a := [1, 2]
	a.free() // { dg-error "method 'array.free' must be called from an 'unsafe' block" }
	m := unsafe { risky() + wrapper() }
	unsafe {
		free(p)
		r.release()
	}
	println(n + m)
}

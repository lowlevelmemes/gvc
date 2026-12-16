// isize is a type of its own, which converts implicitly after the rules of
// the official V compiler, and isize and usize are deprecated, for int and
// uint.  malloc takes an isize.
fn take_int(x int) {
	println(x)
}

fn take_isize(x isize) { // { dg-warning "'isize' is deprecated; use 'int' instead" }
	println(x)
}

fn main() {
	a := u64(1)
	take_isize(a)
	b := u32(2)
	take_isize(b)
	c := usize(3) // { dg-warning "'usize' is deprecated; use 'uint' instead" }
	take_isize(c)
	d := isize(4) // { dg-warning "'isize' is deprecated" }
	take_int(d) // { dg-error "cannot use 'isize' as 'int' in argument" }
	e := i64(5)
	take_isize(e) // { dg-error "cannot use 'i64' as 'isize' in argument" }
	p := unsafe { malloc(a) }
	q := unsafe { malloc(e) } // { dg-error "cannot use 'i64' as 'isize' in argument" }
	println('${voidptr(p)} ${voidptr(q)}')
}

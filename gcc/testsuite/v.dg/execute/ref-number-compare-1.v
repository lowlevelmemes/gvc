// A reference to a number compared with a number compares the address
// with it, as with the official compiler: 0 is nil; a C string literal
// compared with a byte compares its first byte.
module main

fn main() {
	v := 5
	p := &v
	unsafe {
		println(p == 5)
	}
	n := unsafe { &int(nil) }
	println(n == 0)
	println(0 == n)
	println(p != 0)
	z := 0
	unsafe {
		println(n == z)
	}
	f := 1.5
	pf := &f
	println(pf == 0)
	b := u8(84)
	println(b == c'T')
	k := c'Text'
	println(*k == c'Text')
	println(*k == c'Uext')
}

// { dg-do run }
// { dg-output-file "ref-number-compare-1.out" }

// Fields declared as charptr print as C strings and those declared as byteptr
// as their addresses, as with the official compiler.
struct P {
	n int
	a charptr
	b byteptr
	c ?int
}

fn main() {
	p := P{
		a: c'abc'
		b: unsafe { byteptr(0x1f) }
	}
	println(p)
	q := P{
		a: unsafe { charptr(0) }
		b: unsafe { byteptr(0) }
	}
	println('${q}')
	println([q])
}

// { dg-output-file "print-charptr-1.out" }

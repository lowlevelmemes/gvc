// A .c.v file keeps the rules of C for null constants alone: what else is
// unsafe needs unsafe in it too, as V's documentation has it.
module main

struct Node {
	next &Node = unsafe { nil }
	n    int
}

union Bits {
	n u64
	b [8]u8
}

@[unsafe]
fn risky() {
}

fn set(p &int) {
	*p = 5 // { dg-error "modifying variables via dereferencing can only be done in 'unsafe' blocks" }
}

fn main() {
	a := Node{
		next: nil
		n:    1
	}
	b := &Node(0)
	c := &Node(nil)
	x := 5
	vp := voidptr(&x)
	d := &int(u64(8)) // { dg-error "cannot cast a number to '&int' outside 'unsafe'" }
	e := Node(vp) // { dg-error "cannot cast 'voidptr' to struct" }
	risky() // { dg-error "function 'risky' must be called from an 'unsafe' block" }
	bits := Bits{
		n: 5
	}
	f := bits.b[0] // { dg-error "reading a union field .or its address. requires 'unsafe'" }
	asm amd64 { // { dg-error "'asm' blocks are only allowed in 'unsafe' code" }
		nop
	}
	set(&x)
	println('${a.n} ${voidptr(b)} ${voidptr(c)} ${*d} ${e.n} ${f}')
}

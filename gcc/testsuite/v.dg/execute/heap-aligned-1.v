// As with the official compiler, an object of an @[aligned] type on the
// heap keeps its alignment: a reference to a literal, a local that moves
// to the heap, and a sum that holds such a variant.
module main

@[aligned: 512]
struct Big {
	a int
}

@[aligned: 64]
struct Line {
	v int
}

type Sum = Line | int

fn keep() &Big {
	b := Big{
		a: 42
	}
	return &b
}

fn main() {
	mut ok := true
	for _ in 0 .. 20 {
		p := &Big{}
		ok = ok && u64(voidptr(p)) % 512 == 0
		q := keep()
		ok = ok && u64(voidptr(q)) % 512 == 0 && q.a == 42
		s := &Sum(Line{3})
		ok = ok && u64(voidptr(s)) % 64 == 0
	}
	println(ok)
}

// { dg-do run }
// { dg-output "true" }

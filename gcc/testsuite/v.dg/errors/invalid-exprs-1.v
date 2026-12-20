// { dg-do compile }
// Mistakes that are errors, rather than crashes of the compiler.

struct Node {
	next []Node = []Node{len: 1} // { dg-error "the default value of field 'next' needs itself" }
}

union Uu {
	a int
	s string
}

interface Any {}

fn nothing() {}

fn opt() ?int {
	return 5
}

fn jump() {
	unsafe {
		goto nowhere // { dg-error "unknown label 'nowhere'" }
	}
}

fn last() string {
	println($res()) // { dg-error "'.res' can only be used in 'defer' blocks" }
	return 'x'
}

fn show(a Any) {
}

fn main() {
	a := [nothing()] // { dg-error "the elements of an array must have a value" }
	println(a)
	for i in 'a' .. 'b' { // { dg-error "the bounds of a range must be integers, not 'string'" }
		println(i)
	}
	for i in 0 .. opt() { // { dg-error "the bounds of a range must be integers, not '.int'" }
		println(i)
	}
	println(Node{})
	u := Uu{ // { dg-error "union 'Uu' can have only one field initialised" }
		a: 5
		s: 'x'
	}
	println(sizeof(u))
	show(nothing()) // { dg-error "cannot use 'void' as 'Any'" }
	n := nil // { dg-error "'nil' is only allowed in 'unsafe' code" }
	println(n)
}

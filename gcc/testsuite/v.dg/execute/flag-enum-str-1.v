// Flag enum values print as with the official V compiler: their type and
// the names of their flags in braces.
module main

@[flag]
enum Perm {
	read
	write
	exec
}

enum Plain {
	a
	b
}

struct S {
	p Perm
	q Plain
}

fn main() {
	println(Perm.read)
	println(Perm.read | .exec)
	println(Perm.zero())
	x := Perm.write
	println('${x} ${x.str()}')
	println(S{ p: .read | .write })
	println([Perm.read, Perm.exec])
	println(Plain.b)
}

// { dg-do run }
// { dg-output-file "flag-enum-str-1.out" }

// { dg-do compile }
// A field of an interface is the one that its name stands for in the struct, not
// one of the right type that another field hides.

interface HasX {
	x string
}

struct Inner {
	x string
}

struct Outer {
	Inner
	x int
}

struct First {
	x int
}

struct Both {
	First
	Inner
}

fn main() {
	println(HasX(Outer{Inner{'a'}, 5}).x) // { dg-error "'Outer' does not implement interface 'HasX': missing field `x`" }
	println(HasX(Both{First{5}, Inner{'a'}}).x) // { dg-error "'Both' does not implement interface 'HasX': missing field `x`" }
}

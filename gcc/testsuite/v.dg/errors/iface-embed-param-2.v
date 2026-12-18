// A method may take an interface that implements the one that the
// interface method takes, but not another one.
module main

interface Eq {
	eq(other Eq) bool
}

interface Other {
	z() int
}

struct Int {
	value int
}

fn (i Int) eq(other Other) bool {
	return other.z() == i.value
}

fn main() {
	e := Eq(Int{1}) // { dg-error "'Int' does not implement interface 'Eq': method .eq. has different parameter types" }
	println(e.eq(e))
}

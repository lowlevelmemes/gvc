// As with the official compiler, calling a method of an interface value
// that holds nothing panics.
interface Named {
	name() string
}

struct Holder {
	n Named
}

fn main() {
	h := unsafe { Holder{} }
	println('before')
	println(h.n.name())
}

// { dg-do run }
// { dg-shouldfail "nil interface" }
// { dg-output "before(\r\n|\n|\r)V panic: interface method Named.name not implemented" }

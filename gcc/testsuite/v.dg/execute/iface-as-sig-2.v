// { dg-do run }
// { dg-shouldfail "panic" }

interface Any {}

interface Namer {
	name() string
}

struct S {}

fn (s S) name() int {
	return 7
}

fn main() {
	a := Any(S{})
	n := a as Namer
	println(n.name())
}

// { dg-output "V panic: cannot cast .S. to interface .Namer." }

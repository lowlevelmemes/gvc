// A reference to a value, or a mut parameter or receiver, passes where a
// reference to an interface that it implements is expected, as a reference
// to an interface value that refers to it.
interface FS {
	name() string
}

struct A {
	n string
}

fn (a A) name() string {
	return a.n
}

fn take(f &FS) string {
	return f.name()
}

struct Node {
mut:
	fs &FS = unsafe { nil }
}

fn (mut a A) go() string {
	mut node := &Node{}
	node.fs = a
	return take(a) + node.fs.name()
}

fn main() {
	mut a := A{'x'}
	println(a.go())
	b := &A{'y'}
	println(take(b))
	c := A{'z'}
	println(take(&c))
}

// { dg-do run }
// { dg-output-file "iface-ref.out" }

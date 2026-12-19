// As with the official compiler, a value or a reference passed to a
// reference to a reference of its type is passed through references to
// it, so that what the callee writes through them reaches the value.
struct Box {
	n int
}

const const_box = &Box{
	n: 7
}

fn quad(x &&&&int) {
	unsafe {
		****x = 5
	}
}

fn triple(x &&&int) {
	unsafe {
		***x = 9
	}
}

fn deref2(b &&Box) int {
	return (**b).n
}

fn main() {
	mut y := 4
	quad(y)
	println(y)
	p := &y
	triple(p)
	println(y)
	println(deref2(const_box))
	b := &Box{3}
	println(deref2(b))
}

// { dg-output-file "multi-ref-arg-1.out" }

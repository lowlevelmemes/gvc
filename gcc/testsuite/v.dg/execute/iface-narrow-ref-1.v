// What a smart cast narrows from an interface to another one is returned as a
// reference to it, as with other types.
interface Any {}

interface Named {
	name string
}

struct Item {
	name string
	n    int
}

struct Holder {
	any Any
}

fn (h &Holder) get[T]() !&T {
	if h.any is T {
		return h.any
	}
	return error('not held')
}

fn main() {
	h := &Holder{
		any: &Item{'x', 4}
	}
	a := h.get[Named]() or { panic(err) }
	println(a.name)
	b := h.get[Item]() or { panic(err) }
	println(b.n)
	h.get[int]() or { println(err) }
}

// { dg-output-file "iface-narrow-ref-1.out" }

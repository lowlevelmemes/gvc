// As with the official compiler, `&Sum(p)` of a voidptr P refers to the
// sum that P points at, in unsafe code, as a conversion of the pointer.
struct EventA {
	a u32
}

struct EventB {
	b u32
}

type Event = EventA | EventB

fn main() {
	e := Event(EventA{
		a: 1234
	})
	some_ptr := voidptr(&e)
	event := unsafe { &Event(some_ptr) }
	println(event.type_name())
	if event is EventA {
		println(event.a)
	}
	d1 := unsafe { &EventA(event) }
	println(d1.a)
}

// { dg-output-file "sum-voidptr-ref-1.out" }

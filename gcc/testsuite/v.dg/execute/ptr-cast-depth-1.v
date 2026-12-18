// `&&T(x)` casts a pointer or an integer to a reference of that depth, and
// `&Variant(p)` of a reference to a sum refers to the value of the variant
// that the sum holds, as with the official compiler.
module main

struct EventA {
mut:
	value int
}

struct EventB {
mut:
	name string
}

type Event = EventA | EventB

fn bump(event &Event) int {
	unsafe {
		mut a := &EventA(event)
		a.value++
		a.value++
		return a.value
	}
}

fn main() {
	unsafe {
		pb := &u8(1)
		ppb := &&u8(2)
		pppb := &&&u8(3)
		ppppb := &&&&u8(4)
		println('${voidptr(pb).str()} ${voidptr(ppb).str()} ${voidptr(pppb).str()} ${voidptr(ppppb).str()}')
		println(typeof(pppb).name)
		x := 5
		px := &x
		ppx := &&int(px)
		println(voidptr(ppx) == voidptr(px))
	}
	mut event := Event(EventA{
		value: 4
	})
	println(bump(&event))
	println((event as EventA).value)
}

// { dg-do run }
// { dg-output-file "ptr-cast-depth-1.out" }
